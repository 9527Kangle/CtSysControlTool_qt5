#include "./mutiChWrFile.h"
#include <QDebug>
#include <QThread>
#include <QFileInfo>
#include <QDir>
#include <QIODevice>
__CARELKIT_NAMESPCE_BEGIN


struct MemPoolBlock
{
    QByteArray *data;
    QAtomicInteger<bool> busy{false};
    // int debug_cnt{0};

    MemPoolBlock(quint64 reserveSize = 0) : data{new QByteArray}
    {
        if (reserveSize)
            data->reserve(reserveSize);
        data->resize(0);
        clearBusy();
    }

    virtual ~MemPoolBlock()
    {
        delete data;
    }

    bool checkBusy()
    {
        return busy.loadAcquire();
    }

    void setBusy()
    {
        busy.storeRelease(true);
    }

    void clearBusy()
    {
        busy.storeRelease(false);
    }

    MemPoolBlock(const MemPoolBlock&) = delete;
    MemPoolBlock(MemPoolBlock&&) = delete;
};

QVector<MemPoolBlock*> MCWF::memPoolAvailble;

MCWF::MCWF(
    std::function<QString(quint64 ch, quint64 idx)> nameMaker,
    std::function<void(void *data)> freeData,
    quint64 channelNum, quint64 cellBytes) : QObject{},
        curNameMaker{nameMaker},
        curFreeData{freeData},
        curCellBytes{cellBytes}, curChannelNum{channelNum},
        dataQueueWc{new QWaitCondition}
{   
    if (!memPoolAvailble.size())
    {
        for (quint64 i = 0; i < MEMPOOLBLOCK_NUMBER; ++i)
        {
            memPoolAvailble.push_back(new MemPoolBlock(MEMPOOLBLOCK_MIN_SIZE));
            totalFileSizeList.push_back(0);
            totalFileSizeLastList.push_back(0);
        }
    }

    for (int i = 0; i < channelNum; ++i)
    {
#if __USE_WAIO
        files.push_back(tk_aio_init(256, NULL, 0));
#else
        files.push_back(nullptr);
#endif
    }

    thrWork = new QThread;
    moveToThread(thrWork);
    connect(thrWork, &QThread::started, this, &MCWF::doWork);
    thrWork->start();
}

MCWF::~MCWF()
{
    stopFlag.storeRelease(true);
    thrWork->quit();
    thrWork->wait();
    for (auto& b : memPoolAvailble)
    {
        delete b;
    }
}


/// @brief 获取可用的内存块并同时设置Busy
/// @return !nullptr - 内存块, nullptr - 无可用
MemPoolBlock* MCWF::getBlockAvailbleWithSetBusy()
{
    for (const auto& b : memPoolAvailble)
    {
        if (!b->checkBusy())
        {
            b->setBusy();
            return b;
        }
    }
    return nullptr;
}

/// @brief 获取可用的内存块数量
/// @return 内存块数量
quint64 MCWF::getBlockAvailbleCount()
{
    quint64 _cnt = 0;
    for (const auto& b : memPoolAvailble)
    {
        if (!b->checkBusy())
        {
            ++_cnt;
        }
    }
    return _cnt;
}

/// @brief 检查是否所有的内存块都可用
/// @return true - 是, false - 否
bool MCWF::checkBlockIsAllEmpty()
{
    for (const auto& b : memPoolAvailble)
    {
        if (b->checkBusy())
        {
            return false;
        }
    }
    return true;
}

// bool MCWF::write(const QByteArray& data, qint64 chReloc)
// {
//     QMutexLocker _(&dataQueueMtx);

//     if (!data.size())
//         return false;

//     MemPoolBlock *block = getBlockAvailbleWithSetBusy();
//     if (!block)
//     {
//         qWarning() << "failed to getBlockAvailbleWithSetBusy.";
//         return false;
//     }

//     if (-1 != chReloc)
//     {
//         curChannel = chReloc;
//     }

//     ///! 这里遵循写时复制原则, 因此不会发生实际的数据copy!
//     *block->data = data;

//     // totalFileSize += data.size();
//     dataQueue.enqueue(block);
//     dataQueueWc->wakeAll();

//     return true;
// }

bool MCWF::write(const void *data, quint64 size, qint64 chReloc)
{
    

    if (!size)
        return true;

    if (!data)
        return false;

#if 0

    MemPoolBlock *block = getBlockAvailbleWithSetBusy();
    if (!block)
    {
        return false;
    }

    if (-1 != chReloc)
    {
        curChannel = chReloc;
    }

#if 0
    QByteArray _x = QByteArray::fromRawData(static_cast<const char *>(data), size);
    *block->data = _x;
    block->data->detach(); //!这里触发深拷贝
#else
    // 释放旧的data
    if (block->data)
    {
        delete block->data;
        block->data = nullptr;
    }
    block->data = new QByteArray(static_cast<const char *>(data), size); //!这样也会直接深拷贝!
#endif
    // totalFileSize += size;
    dataQueue.enqueue(block);
#endif

    if (-1 != chReloc)
    {
        QMutexLocker _(&dataQueueMtx);
        curChannel = chReloc;
    }

    DataWithSize dws;
    dws.curPtr = dws.data = (void *)data;
    dws.size = size;

    {
        QMutexLocker _(&dataQueueMtx);
        dataQueue.enqueue(dws);
    }

    dataQueueWc->wakeOne();

    return true;
}

void MCWF::reset()
{
    resetFlag.storeRelease(true);
}

bool MCWF::resetCheck()
{
    return !resetFlag.loadAcquire();
}

quint64 MCWF::getTotalSize(quint64 channelIndex)
{
    QMutexLocker _(&dataQueueMtx);
    return totalFileSizeList[channelIndex];
}

void MCWF::testTruncFinal(quint64 channelIndex, quint64 size)
{
#if __USE_WAIO
    tk_aio_t *af = files[channelIndex];
    if ((af->cur_depth + af->sup_depth) * af->page_size > size)
    { 
        QFile::resize(QString((const char *)af->file_name), size);
    }
#else
    QFile *f = files[channelIndex];
    if (f->size() > (qint64)size)
        f->resize(size);
#endif
}

QString MCWF::testGetFileFullPathFinal(quint64 channelIndex)
{
#if __USE_WAIO
    tk_aio_t *af = files[channelIndex];
    return (const char *)af->file_name;
#else
    QFile *f = files[channelIndex];
    return f->fileName();
#endif
}

void MCWF::doWork()
{
    int err;
    ///@closure: 关闭所有文件
    auto _fileCloseAll = [&]()
    {
#if __USE_WAIO
        for (auto& af : files)
        {
            if (af->fd != -1)
                Close_File(af);
        }
#else
        for (auto& f : files)
        {
            if (f)
            {
                f->close();
                delete f;
                f = nullptr;
            }
        }
#endif
    };

    qInfo() << "doWork RUNNing..";

    while (!stopFlag.loadAcquire())
    {
        QMutexLocker _(&dataQueueMtx);

        if (resetFlag.loadAcquire())
        {
            qDebug() << "多通道写.重置!";
            _fileCloseAll();
            curChannel = 0;
            curIndex = 0;
            curCellFileName = "";
            for (int i = 0; i < curChannelNum; ++i)
            {
                totalFileSizeList[i] = 0;
                totalFileSizeLastList[i] = 0;
            }
            
            resetFlag.storeRelease(false);
        }

        // 等待数据
        if (dataQueue.isEmpty())
        {
            if (!dataQueueWc->wait(&dataQueueMtx, 100))
            {
                continue;
            }
        }

        if (dataQueue.isEmpty())
            continue;

        /**取队列 
         * 每次block取出后自动更换channel
        */
        // MemPoolBlock *block = dataQueue.dequeue();
        // QByteArray *data = block->data;
        DataWithSize dws = dataQueue.dequeue();
        // quint64 _dataSize = data->size();
        quint64 _dataSize = dws.size;
        if (!dws.data)
        {
            continue;
        }

        // 写完data
        while (dws.size > 0)
        {
#if __USE_WAIO 
            tk_aio_t *af = files[curChannel];
            if (af->fd == -1)
            {
                // 创建文件
                QString _nameWithPath = curNameMaker(curChannel, curIndex);
                QFileInfo info(_nameWithPath);
                QString dirPath = info.path();
                QDir dir;
                if (!dir.mkpath(dirPath))
                {
                    qCritical() << QString("创建目录%1失败!").arg(dirPath);
                    QThread::msleep(100);
                    continue;
                }
                err = tk_aio_file_create(af, (char *)_nameWithPath.toStdString().c_str(), 0);
                Q_ASSERT(err == 0);
            }

            quint64 _diff = curCellBytes - tk_aio_get_size(af);

            // 0 表示无限大
            // 或者当前文件还写得下完整data
            if (!curCellBytes || _diff > dws.size)
            {
                tk_aio_write_file_data(af, dws.size, dws.curPtr);
                break;
            }

            tk_aio_write_file_data(af, _diff, dws.curPtr);
            dws.curPtr += _diff;
            dws.size -= _diff;
            Close_File(af);
#else 

            QFile *f = files[curChannel];
            if (!f)
            {
                // 创建文件
                QString _nameWithPath = curNameMaker(curChannel, curIndex);
                QFileInfo info(_nameWithPath);
                QString dirPath = info.path();
                QDir dir;
                if (!dir.mkpath(dirPath))
                {
                    qCritical() << QString("创建目录%1失败!").arg(dirPath);
                    QThread::msleep(100);
                    continue;
                }

                f = new QFile(_nameWithPath);
                files[curChannel] = f;
                if (!f->open(QIODevice::WriteOnly | QIODevice::Truncate /*| QIODevice::Unbuffered*/))
                {
                    qCritical() << "open failed";
                    delete f;
                    files[curChannel] = nullptr;
                    QThread::msleep(100);
                    continue;
                }
            }

            quint64 _diff = curCellBytes - f->size();

            // 0 表示无限大
            // 或者当前文件还写得下完整data
            if (!curCellBytes || _diff > dws.size)
            {
                f->write((const char *)dws.curPtr, dws.size);
                break;
            }

            f->write((const char *)dws.data, _diff);
            // data->mid(_diff);
            dws.size -= _diff;
            f->flush();
            f->close();
            delete f;
            // 标记为空，这样下次会自动创建新文件
            files[curChannel] = nullptr; 
#endif
            curIndex++;
        }

        // block->clearBusy();
        curFreeData(dws.data);

        totalFileSizeList[curChannel] += _dataSize;
        if ((totalFileSizeList[curChannel] - \
            totalFileSizeLastList[curChannel]) >= (10 * MB))
        {
            totalFileSizeLastList[curChannel] = totalFileSizeList[curChannel];

            // qDebug() << QString("[多通道写]通道 %1 已写入 %2 MB")
            //     .arg(curChannel)
            //     .arg(totalFileSizeList[curChannel] / MB);
        }
        

        // 自动更换channel
        if (++curChannel >= curChannelNum)
        {
            curChannel = 0;
        }
    }

    qWarning() << "QThread stopped!";
    _fileCloseAll();
    // thrWork->bindableObjectName
}

/**
 * @brief 生成指定长度的随机字节数据（二进制）
 * @param length 要生成的字节长度
 * @return 随机字节数组
 */
QByteArray MCWF::generateRandomBytes(int length)
{
    if (length <= 0) {
        return QByteArray(); // 长度非法时返回空数组
    }

    QByteArray randomData;
    randomData.resize(length);

    // 使用系统安全的随机数种子初始化生成器（Qt 6.0+）
    QRandomGenerator* generator = QRandomGenerator::system();
    if (!generator) {
        // 降级使用全局生成器（兼容性兜底）
        generator = QRandomGenerator::global();
    }

    // 填充随机字节
    generator->fillRange(reinterpret_cast<quint32*>(randomData.data()), 
                         (length + sizeof(quint32) - 1) / sizeof(quint32));

    // 截断到精确长度（防止填充时超出）
    randomData.truncate(length);

    return randomData;
}

__CARELKIT_NAMESPCE_END
