#include "commio_xdma.h"
#include <QSettings>
#include <QDateTime>
#include <QDir>
#include <QDebug>

XDMAClient::XDMAClient() : QObject{nullptr}
{
    // 内存池
    mempool = new carelkit::Mempool(1, DMA_SIZE);

    // 多通道写(此处6通道合并为1通道, 不分片)
    mcwf = new carelkit::MCWF([](quint64 ch, quint64 idx)->QString{
        QSettings settings;
        QString savePath = settings.value("savePath").toString();
        QString filePath = QString("%1_%2CH.dat")
            .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd-HH-mm-ss-zzz"))
            .arg(6);
        return QDir(savePath).filePath(filePath);
    }, 1);

    thr = new QThread();
    connect(thr, &QThread::started, this, &XDMAClient::doWork);
    moveToThread(thr);
    thr->start();
}

bool XDMAClient::open()
{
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
    if (xdma_dev_reg_write(x_handle, 0, 0) < 0)
        return false;

    return true;
}

void XDMAClient::close()
{
    if (x_handle)
    {
        xdma_device_destroy(x_handle);
        x_handle = nullptr;
    }
}

bool XDMAClient::start(
        RefVoltage rv,
        SampleFreq sf,
        TriggerMode tm,
        RefClock rc,
        quint64 channelNum)
{
    QMutexLocker _(&mtx);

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

    // Param Refresh
    if (xdma_dev_reg_write(x_handle, 0x18, 1) < 0)
        return false;
    QThread::msleep(100);
    if (xdma_dev_reg_write(x_handle, 0x18, 0) < 0)
        return false;

    //Wait FPGA Param Config Delay
    QThread::msleep(900);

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

    return true;
}

bool XDMAClient::stop()
{
    xdma_stopflag.storeRelease(true);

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

    
    return true;
}

void XDMAClient::doWork()
{
    while (1)
    {
        QMutexLocker _(&mtx);

        // 等待开始
        qInfo() << "等待开始采集..";
        wc.wait(&mtx);

        // 获取采集尺寸设置
        QSettings settings;
        quint64 _totalSize = settings.value("DAC_AcquisitionSize").toUInt();
        _totalSize *= MB;

        qInfo() << "开始采集！目标尺寸 " << _totalSize << " MB";

        while (!xdma_stopflag.loadAcquire())
        {
            // 内存池申请
            carelkit::MempoolItem *mpi = mempool->getWithSetbusyAvailbleItem();
            if (!mpi)
            {
                qWarning() << "内存池满!";
                continue;
            }

            void *bufferSrc = mpi->getDataPtr();
            char *buffer = (char*)mpi->getDataPtr();
            int _bufferTotal = DMA_SIZE; // 读取长度
            int _errCnt = 20; // 最大错误次数

            // xdma 驱动读
            while (_bufferTotal > 0)
            {
                int _readSize = xdma_dev_read(x_handle, 0, buffer, _bufferTotal);
                if (_readSize <= 0)
                {
                    if (--_errCnt <= 0)
                    {
                        qWarning() << "xdma 读取错误超过最大限制！";
                        break;
                    }
                    QThread::msleep(10);
                    continue;
                }
                _bufferTotal -= _readSize;
                buffer += _readSize;
            }
            // xdma_dev_read(x_handle, 0, static_cast<char *>(buffer), DMA_SIZE);

            if (mcwf->getTotalSize(0) >= _totalSize)
            {
                mcwf->testTruncFinal(0, _totalSize);
                qInfo() << "采集尺寸到达 " << (_totalSize / MB) << " MB";
                emit signalAcquisitionSizeFull(_totalSize);
                QThread::msleep(10);
            }
            else
            {
                mcwf->write(bufferSrc, DMA_SIZE);
            }

            // 内存池释放
            mpi->release();
        }

        QThread::msleep(10);
        // STOP.
        xdma_dev_reg_write(x_handle, 0x00, 0);

        // TODO ...

        qInfo() << "当前状态不是ST_RUNNING!";
        xdma_stopflag.storeRelease(false);
    }
}
