#include "commio_xdma.h"
#include <QSettings>
#include <QDir>
#include <QDebug>
#include <QMessageBox>
#include <cstddef>
#include <qcoreapplication.h>
#include <qglobal.h>
#include "_macros.h"
#include "dc.h"
#include "commio.h"

XDMAClient::XDMAClient() : QObject{nullptr}
{
#if (!__XDMA_3RD)
    // 内存池
    mempool = new carelkit::Mempool(300, DMA_SIZE);

    // 多通道写(此处6通道合并为1通道, 不分片)
    mcwf = new carelkit::MCWF([](quint64 ch, quint64 idx)->QString{
        // QString savePath = DC::INST()["savePath"].toVar().toString();
        // // QSettings settings;
        // // QString savePath = settings.value("savePath").toString();
        // QString filePath = QString("%1_%2CH.dat")
        //     .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd-HH-mm-ss-zzz"))
        //     .arg(6);
        // return QDir(savePath).filePath(filePath);
        QString _name = CommIO::INST()->getFileName();
        return _name;
    },
    [&](void *data){
        if (auto mpi = mempool->getItemByDataPtr(data))
        {
            mpi->release();
        }
    }
    , 1);
    thr = new QThread();
    connect(thr, &QThread::started, this, &XDMAClient::doWork);
    moveToThread(thr);
    thr->start();
#endif
}

XDMAClient::~XDMAClient()
{
#if (!__XDMA_3RD)
    xdma_device_destroy(x_handle);
#endif
}

bool XDMAClient::open()
{
#if (!__XDMA_3RD)
    if (x_handle)
        return true;

    /**Initial xdma */
    x_handle = xdma_dev_init(0);
    if (!x_handle)
    {
        qCritical() << "xdma opened failed.";
        return false;
    }

    /**Get xdma info. */
    // xdma_get_device_id(x_handle, &x_name_info);

    /**Initial. ?? */
    // if (xdma_dev_reg_write(x_handle, 0, 0) < 0)
    //     return false;
#endif
    return true;
}

void XDMAClient::close()
{
#if (!__XDMA_3RD)
    if (x_handle)
    {
        xdma_device_destroy(x_handle);
        x_handle = nullptr;
    }
#endif
}

bool XDMAClient::start(
        RefVoltage rv,
        SampleFreq sf,
        TriggerMode tm,
        RefClock rc,
        quint64 channelNum)
{
    QMutexLocker _(&mtx);

    qDebug() << QString("参考电压：%1 采样频率: %2 触发模式:%3 时钟：%4")
                    .arg(rv)
                    .arg(sf)
                    .arg(tm)
                    .arg(rc);
#if (!__XDMA_3RD)
    if (!x_handle)
        return false;

    // channel，通道数
    if (xdma_dev_reg_write(x_handle,0x04, channelNum) < 0)
        return false;

    // vol，参考电压volts
    // 1 - 1.25
    // 2 - 1.5
    // 3 - 1.75
    // 4 - 2.0
    if (xdma_dev_reg_write(x_handle,0x08, rv) < 0)
        return false;

    // freq，采样频率MSPs
    // 1 - 25
    // 2 - 50
    // 3 - 75
    // 4 - 100
    if (xdma_dev_reg_write(x_handle,0x0c, sf) < 0)
        return false;

    // trickmode
    // 1 - 立即
    // 2 - 外部触发
    if (xdma_dev_reg_write(x_handle,0x10, tm) < 0)
        return false;

    // clock
    // 1 - 内部
    // 2 - 外部
    if (xdma_dev_reg_write(x_handle,0x14, rc) < 0)
        return false;
#if 0
    // Param Refresh
    if (xdma_dev_reg_write(x_handle, 0x18, 1) < 0)
        return false;
    QThread::msleep(100);
    if (xdma_dev_reg_write(x_handle, 0x18, 0) < 0)
        return false;

    //Wait FPGA Param Config Delay
    QThread::msleep(900);
#endif
    // Start.
    if (xdma_dev_reg_write(x_handle, 0x00, 1) < 0)
        return false;
    
    xdma_stopflag.storeRelease(false);

    // // 多通道写构造(此处6通道合并为1通道, 不分片)
    // mcwf = new carelkit::MCWF([](quint64 ch, quint64 idx)->QString{
    //     QString qFileName = QDateTime::currentDateTime().toString("yyyy-MM-dd-HH-mm-ss-zzz");
    //     QString FilePath = qFileName+QString("_%1CH.dat").arg(6);
    //     return FilePath;
    // }, 1);

    // 发送开始信号
    wc.wakeAll();
#if defined(__x86_64__) || defined(_M_X64)
    extern void xdma_dev_read_simu_reset();
    xdma_dev_read_simu_reset();
#endif
#else
    if (myProcess)
        return true;

    // 创建目录
    QFileInfo info(CommIO::INST()->getFileName());
    QString dirPath = info.path();
    QDir dir;
    if (!dir.mkpath(dirPath))
    {
        qCritical() << QString("创建目录%1失败!").arg(dirPath);
        return false;
    }

    // 1. 创建进程对象
    myProcess = new QProcess(this);

    // 2. 准备程序路径和参数列表
    // ./PCIe_Kylin_Pro -b -a 80 -c 3 -r 4 -s 3 -t 2 -e 1 --storagePath="/home/li/data/1234567891.data"
    QString program = QCoreApplication::applicationDirPath() + "/PCIe_Kylin_Pro";
    QStringList arguments;
    arguments << "-b"
              << "-a" << QString::number(DC::INST()["acq_size"].toVar().toUInt() / MB)
              << "-c" << "3"
              << "-r" << QString::number(DC::INST()["DAC_REFVOL"].toVar().toUInt())
              << "-s" << QString::number(DC::INST()["DAC_SampleFreq"].toVar().toUInt())
              << "-t" << QString::number(DC::INST()["DAC_TriggerMode"].toVar().toUInt())
              << "-e" << QString::number(DC::INST()["DAC_REFCLK"].toVar().toUInt())
              << "--storagePath=" + CommIO::INST()->getFileName();


    // 3. 启动程序
    myProcess->start(program, arguments);

    // 4. 获取输出
    connect(myProcess, &QProcess::readyReadStandardOutput, [=](){
        qDebug() << ">>PCIe_Kylin_Pro:" << myProcess->readAllStandardOutput();
    });

    connect(myProcess, &QProcess::readyReadStandardError, [=](){
        qInfo() << ">>PCIe_Kylin_Pro:" << myProcess->readAllStandardError();
    });

    // 5. 连接完成信号
    connect(myProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), [=](int exitCode, QProcess::ExitStatus exitStatus){
        qDebug() << ">>PCIe_Kylin_Pro:" << "finished" << exitCode << exitStatus;
        emit signalXferComplete(true, CommIO::INST()->getFileName());
        delete myProcess;
        myProcess = nullptr;
    });
#endif
    return true;
}

bool XDMAClient::stop()
{
#if (!__XDMA_3RD)
    xdma_stopflag.storeRelease(true);
    // splitStopFlag = true;

    ///@todo 等待相关线程处理结束
    quint64 _timeout = 500;
    while (xdma_stopflag.loadAcquire() && _timeout > 0)
    {
        QThread::msleep(10);   
        _timeout--; 
    }

    if (xdma_stopflag.loadAcquire())
    {
        return false;
    }

    // delete mcwf;
    // mcwf = nullptr;
    mcwf->reset();

    
#else
    // 杀死进程
    if (myProcess)
    {
        myProcess->kill();
        delete myProcess;
        myProcess = nullptr;
    }
#endif

    return true;
}

static int __xdma_dev_read_simu(xdma_handle handle, int channel_id, char *buf, size_t size)
{
    static uint16_t _seq = 0;
    static int _ch = 0;
    
    uint16_t *buf_u16 = (uint16_t *)buf;

    for (size_t i = 0; i < size / sizeof(uint16_t); ++i)
    {
        buf_u16[0] = _seq + _ch;
        buf_u16 ++;
        if (++_ch >= 6)
        {
            _ch = 0;
            ++_seq;
        }
    }

    return size;
}

void XDMAClient::doWork()
{
#if (!__XDMA_3RD)
    while (1)
    {
        QMutexLocker _(&mtx);
        QString _fileFullName;
        bool _reset = false;
        bool _succ = true;

        // 等待开始
        qInfo() << "等待开始采集..";
        wc.wait(&mtx);

        // 多通道写重置
        qInfo() << "多通道写重置..";
        mcwf->reset();
        while (!mcwf->resetCheck())
            QThread::msleep(100);

        qInfo() << "DONE";

        // 获取采集尺寸设置
#if 0
        QSettings settings;
        quint64 _totalSize = settings.value("DAC_AcquisitionSize").toUInt();
        // 获取拆分使能
        // bool autoSplitting = settings.value("autoSplitting").toBool();
#else
        quint64 _totalSize = DC::INST()["acq_size"].toVar().toUInt();

        // 获取拆分使能
        // bool autoSplitting = DC::INST()["autoSplitting"].toVar().toBool();
#endif
        qInfo() << "开始采集！目标尺寸 " << (_totalSize/MB) << " MB";

        while (!xdma_stopflag.loadAcquire())
        {
            if (!_reset)
            {
                qDebug() << "内存池剩余: " << mempool->getAvailbleItemCount();
                // 内存池申请
                carelkit::MempoolItem *mpi = mempool->getWithSetbusyAvailbleItem();
                if (!mpi)
                {
                    qWarning() << "内存池满!";
                    QThread::msleep(100);
                    continue;
                }

                void *bufferSrc = mpi->getDataPtr();
#if 0
                char *buffer = (char*)mpi->getDataPtr();
                int _bufferTotal = DMA_SIZE; // 读取长度
                int _errCnt = 3; // 最大错误次数
                // xdma 驱动读
                while (_bufferTotal > 0 && !xdma_stopflag.loadAcquire())
                {
                    #if 0 // 数据验证测试
                    int _readSize = __xdma_dev_read_simu(x_handle, 0, buffer, _bufferTotal);
                    #else
                    int _readSize = xdma_dev_read(x_handle, 0, buffer, _bufferTotal);
                    #endif
                    // qDebug() << _readSize;
                    if (_readSize <= 0)
                    {
                        qDebug() << "retry.xdma_dev_read";
                        if (--_errCnt <= 0)
                        {
                            qWarning() << "xdma 读取错误超过最大限制！";
    //                        QMessageBox::warning(this, tr("warning"), tr("xdma read error too much times"), QMessageBox::Ok);
                            xdma_stopflag.storeRelease(true);
                            // autoSplitting = false;
                            _succ = false;
                            break;
                        }
                        QThread::msleep(10);
                        continue;
                    }
                    _bufferTotal -= _readSize;
                    buffer += _readSize;
                }
#else
                if (xdma_dev_read(x_handle, 0, static_cast<char *>(bufferSrc), DMA_SIZE) <= 0)
                {
                    memset(bufferSrc, 0, DMA_SIZE);
                }
#endif
                quint64 _curSize = mcwf->getTotalSize(0);
                static quint64 _befSize = 0;
                quint64 _curSize2 = _curSize / MB;
                _curSize2 /= 10;
                if (_curSize2 != _befSize)
                {
                    _befSize = _curSize2;
                    qInfo() << "采集尺寸到达 " << (_curSize / MB) << " MB";
                }

                if (_curSize >= _totalSize)
                {
                    mcwf->testTruncFinal(0, _totalSize);
                    
                    // emit signalAcquisitionSizeFull(_totalSize);
                    // 等待reset结束，自动停止
                    if (!_reset)
                    {
                        _reset = true;
                        _fileFullName = mcwf->testGetFileFullPathFinal();
                        mcwf->reset();
                    }
                    // if (mcwf->resetCheck())
                    // {
                    //     xdma_stopflag.storeRelease(true);
                    // }
                    // else
                    // {
                    //     QThread::msleep(100);
                    // }
                }
                else
                {
                    // qDebug() << "wr";
                    mcwf->write(bufferSrc, DMA_SIZE);
                }

                // 内存池释放
                // mpi->release();
            }
            else
            {
                // reset等待
                if (mcwf->resetCheck())
                {
                    xdma_stopflag.storeRelease(true);
                }
                else
                {
                    QThread::msleep(100);
                }
            }
        }

        QThread::msleep(10);
        // STOP.
        xdma_dev_reg_write(x_handle, 0x00, 0);

        // 拆分(16bits)
        // if (autoSplitting)
        // {
        //     qInfo() << "数据拆分开始: " << _fileFullName;
        //     splitStopFlag = false;
        //     if (!channel6split(_fileFullName))
        //     {
        //         qWarning() << "拆分出错！";
        //     }
        //     qInfo() << "数据拆分完成";
        // }

        emit signalXferComplete(_succ, _fileFullName);

        // TODO ...
        qInfo() << "当前状态不是ST_RUNNING!";
        xdma_stopflag.storeRelease(false);
    }

#endif
}

bool XDMAClient::channel6split(const QString& sourcePath, std::function<void(int)> cb)
{
    QFile srcFile(sourcePath);
    if (!srcFile.open(QIODevice::ReadOnly)) {
        qDebug() << "无法打开源文件";
        return false; 
    }

    const int channelCount = 6;
    const int bytesPerSample = 2; // 16 bits or float32 ??
    const int frameSize = channelCount * bytesPerSample; // 12 bytes 
    
    // 性能参数调整：缓冲区大小
    // 每次从硬盘读取 1MB 的原始数据块（必须是 frameSize 的整数倍）
    const int readBufferSize = 1024 * 1200; 
    // 每个通道在内存中积攒 512KB 后再写入硬盘
    const int writeBufferThreshold = 512 * 1024; 

    // 1. 初始化输出文件和对应的内存缓冲区
    QVector<QFile*> destFiles;
    QVector<QByteArray> writeBuffers(channelCount);
    cb(0);
    splitsRecord.clear();
    for (int i = 0; i < channelCount; ++i) 
    {
        QString fileName = QString("%1.split%2").arg(sourcePath).arg(i + 1);
        // 记录分片文件名
        splitsRecord.push_back(fileName);

        QFile *file = new QFile(fileName);
        if (!file->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            qDebug() << "创建文件失败";
            return false; 
        }
        qDebug() << "创建分片文件: " << file->fileName();
        destFiles.append(file);
        // 预分配缓冲区空间，减少频繁分配内存的开销
        writeBuffers[i].reserve(writeBufferThreshold + 1024);
    }
    cb(5);
    // 2. 主循环：分块读取
    while (!srcFile.atEnd() && !splitStopFlag) {
        
        QByteArray rawBlock = srcFile.read(readBufferSize);
        if (rawBlock.isEmpty()) break;

        int totalFrames = rawBlock.size() / frameSize;
        const char* rawPtr = rawBlock.constData();

        // 3. 内存内分发：将读取的大块数据分发到各个通道缓冲区
        for (int f = 0; f < totalFrames; ++f) {
            const char* framePtr = rawPtr + (f * frameSize);
            for (int i = 0; i < channelCount; ++i) {
                // 将 2 字节数据直接放入对应的通道缓冲区
                writeBuffers[i].append(framePtr + (i * bytesPerSample), bytesPerSample);
            }
        }

        // 4. 检查缓冲区：如果某个通道积攒够了，执行一次性写入
        for (int i = 0; i < channelCount; ++i) {
            if (writeBuffers[i].size() >= writeBufferThreshold) {
                destFiles[i]->write(writeBuffers[i]);
                writeBuffers[i].clear(); // 清空缓冲区，等待下次积攒
            }
        }

        quint64 progress = srcFile.pos() * 90 / srcFile.size();
        cb(progress + 5);
    }

    if (splitStopFlag)
    {
        qWarning() << "中断拆分!";
    }

    // 5. 最后处理：将缓冲区残留的数据写入
    for (int i = 0; i < channelCount; ++i) {
        if (!splitStopFlag && !writeBuffers[i].isEmpty()) {
            destFiles[i]->write(writeBuffers[i]);
        }
        destFiles[i]->close();
        delete destFiles[i];
    }
    srcFile.close();
    cb(100);
    qDebug() << "大数据拆分结束！";
    splitStopFlag = false;
    return true;
}
