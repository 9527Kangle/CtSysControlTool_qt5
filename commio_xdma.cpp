#include "commio_xdma.h"
#include <QSettings>
#include <QDir>
#include <QFileInfo>
#include <QDebug>
#include <QMessageBox>
#include <cstddef>
#include <qcoreapplication.h>
#include <qglobal.h>
#include "_macros.h"
#include "dc.h"
#include "commio.h"

#if defined(Q_OS_UNIX)
#include <signal.h>
#include <unistd.h>
#endif

XDMAClient::XDMAClient() : QObject{nullptr}
{
#if (__XDMA_3RD)
    xferWatchTimer = new QTimer(this);
    xferWatchTimer->setInterval(kFileWatchIntervalMs);
    connect(xferWatchTimer, &QTimer::timeout, this, &XDMAClient::onXferWatchTick);
#endif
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

    storagePath = CommIO::INST()->getFileName();
    expectedBytes = DC::INST()["acq_size"].toVar().toULongLong();
    xferFinished.storeRelaxed(0);
    lastFileSize = -1;
    stableCount = 0;

    QFileInfo info(storagePath);
    QString dirPath = info.path();
    QDir dir;
    if (!dir.mkpath(dirPath))
    {
        qCritical() << QString("创建目录%1失败!").arg(dirPath);
        return false;
    }

    myProcess = new QProcess(this);

    // ./PCIe_Kylin_Pro -b -a 80 -c 3 -r 4 -s 3 -t 2 -e 1 --storagePath="..."
    QString program = QCoreApplication::applicationDirPath() + "/PCIe_Kylin_Pro";
    QStringList arguments;
    arguments << "-b"
              << "-a" << QString::number(expectedBytes / MB)
              << "-c" << "3"
              << "-r" << QString::number(DC::INST()["DAC_REFVOL"].toVar().toUInt())
              << "-s" << QString::number(DC::INST()["DAC_SampleFreq"].toVar().toUInt())
              << "-t" << QString::number(DC::INST()["DAC_TriggerMode"].toVar().toUInt())
              << "-e" << QString::number(DC::INST()["DAC_REFCLK"].toVar().toUInt())
              << "--storagePath=" + storagePath;

    connect(myProcess, &QProcess::readyReadStandardOutput, this, &XDMAClient::onProcessStdout);
    connect(myProcess, &QProcess::readyReadStandardError, this, &XDMAClient::onProcessStderr);
    connect(myProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, &XDMAClient::onProcessFinished);
    connect(myProcess, &QProcess::errorOccurred, this, &XDMAClient::onProcessError);

    myProcess->start(program, arguments);
    if (!myProcess->waitForStarted(5000))
    {
        qCritical() << "PCIe_Kylin_Pro 启动失败:" << myProcess->errorString();
        cleanupProcess();
        finishXfer(false, QStringLiteral("PCIe_Kylin_Pro 启动失败"));
        return false;
    }

    startXferWatch(storagePath, expectedBytes);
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
    stopXferWatch();
    forceStopProcess();
#endif

    return true;
}

#if (__XDMA_3RD)

void XDMAClient::startXferWatch(const QString &path, quint64 expectedSize)
{
    storagePath = path;
    expectedBytes = expectedSize;
    lastFileSize = -1;
    stableCount = 0;
    xferElapsed.start();
    xferWatchTimer->start();
}

void XDMAClient::stopXferWatch()
{
    if (xferWatchTimer)
        xferWatchTimer->stop();
}

void XDMAClient::onXferWatchTick()
{
    if (xferFinished.loadAcquire())
        return;

    const qint64 size = QFileInfo(storagePath).size();

    if (expectedBytes > 0 && size >= static_cast<qint64>(expectedBytes))
    {
        if (size == lastFileSize)
            ++stableCount;
        else
            stableCount = 1;
        lastFileSize = size;

        if (stableCount >= kFileStableChecks)
        {
            qInfo() << "采集文件已达目标大小且稳定，结束外部进程:" << storagePath;
            finishXfer(true, QStringLiteral("文件大小达标"));
            return;
        }
    }
    else
    {
        lastFileSize = size;
        stableCount = 0;
    }

    if (xferElapsed.elapsed() >= kXferTimeoutMs)
    {
        const bool complete = isOutputFileComplete();
        qWarning() << "采集传输超时" << kXferTimeoutMs << "ms，文件"
                   << size << "/" << expectedBytes << "字节";
        finishXfer(complete, complete ? QStringLiteral("超时但文件完整")
                                      : QStringLiteral("传输超时"));
    }
}

void XDMAClient::handleXferTimeout()
{
    if (xferFinished.loadAcquire())
        return;
    if (xferElapsed.isValid() && xferElapsed.elapsed() < kXferTimeoutMs)
        return;

    onXferWatchTick();
}

bool XDMAClient::isOutputFileComplete() const
{
    if (storagePath.isEmpty() || expectedBytes == 0)
        return false;
    return QFileInfo(storagePath).size() >= static_cast<qint64>(expectedBytes);
}

void XDMAClient::finishXfer(bool succ, const QString &reason)
{
    if (!xferFinished.testAndSetRelaxed(0, 1))
        return;

    stopXferWatch();
    forceStopProcess();

    if (!reason.isEmpty())
    {
        if (succ)
            qInfo() << "采集完成:" << reason;
        else
            qCritical() << "采集失败:" << reason;
    }

    emit signalXferComplete(succ, storagePath);
}

void XDMAClient::cleanupProcess()
{
    QProcess *proc = myProcess;
    if (!proc)
        return;
    myProcess = nullptr;
    proc->blockSignals(true);
    proc->disconnect(this);
    proc->deleteLater();
}

void XDMAClient::killProcessTree(qint64 pid)
{
    if (pid <= 0)
        return;

#if defined(Q_OS_UNIX)
    ::kill(static_cast<pid_t>(pid), SIGTERM);
    for (int i = 0; i < 6; ++i)
    {
        if (::kill(static_cast<pid_t>(pid), 0) != 0)
            break;
        QThread::msleep(500);
    }
    ::kill(static_cast<pid_t>(pid), SIGKILL);

    QProcess killer;
    killer.start(QStringLiteral("pkill"),
                 {QStringLiteral("-TERM"), QStringLiteral("-P"), QString::number(pid)});
    killer.waitForFinished(2000);
    killer.start(QStringLiteral("pkill"),
                 {QStringLiteral("-KILL"), QStringLiteral("-P"), QString::number(pid)});
    killer.waitForFinished(2000);
#elif defined(Q_OS_WIN)
    QProcess::execute(QStringLiteral("taskkill"),
                      {QStringLiteral("/T"), QStringLiteral("/F"),
                       QStringLiteral("/PID"), QString::number(pid)});
#endif
}

void XDMAClient::forceStopProcess()
{
    QProcess *proc = myProcess;
    if (!proc)
        return;

    myProcess = nullptr;
    proc->blockSignals(true);
    proc->disconnect(this);

    const qint64 pid = proc->processId();
    if (proc->state() != QProcess::NotRunning)
    {
        proc->terminate();
        if (!proc->waitForFinished(3000))
            proc->kill();
        proc->waitForFinished(1000);
        killProcessTree(pid);
    }
    proc->deleteLater();
}

void XDMAClient::onProcessStdout()
{
    if (!myProcess)
        return;
    const QByteArray out = myProcess->readAllStandardOutput();
    if (!out.isEmpty())
        qDebug() << ">>PCIe_Kylin_Pro:" << out;
}

void XDMAClient::onProcessStderr()
{
    if (!myProcess)
        return;
    const QByteArray err = myProcess->readAllStandardError();
    if (!err.isEmpty())
        qInfo() << ">>PCIe_Kylin_Pro:" << err;
}

void XDMAClient::onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    qDebug() << ">>PCIe_Kylin_Pro: finished" << exitCode << exitStatus;

    if (xferFinished.loadAcquire())
        return;

    const bool complete = isOutputFileComplete();
    const bool ok = complete
        || (exitStatus == QProcess::NormalExit && exitCode == 0);
    finishXfer(ok, ok ? QString() : QStringLiteral("进程异常退出 code=%1").arg(exitCode));
}

void XDMAClient::onProcessError(QProcess::ProcessError error)
{
    if (error == QProcess::FailedToStart)
        return;

    if (xferFinished.loadAcquire())
        return;

    // 主动 kill 后触发的 Crashed 属于预期，文件完整则视为成功
    if (error == QProcess::Crashed && isOutputFileComplete())
    {
        finishXfer(true, QStringLiteral("文件大小达标"));
        return;
    }

    qCritical() << "PCIe_Kylin_Pro 进程错误:" << error
                << (myProcess ? myProcess->errorString() : QString());

    finishXfer(isOutputFileComplete(), QStringLiteral("进程运行错误"));
}

#endif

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
