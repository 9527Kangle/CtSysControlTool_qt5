#pragma once

#include <QObject>
#include <QMutex>
#include <QWaitCondition>
#include <QThread>
#include <QProcess>
#include <functional>
#include "carelkit.h"
#include "xdma.h"

#define DMA_SIZE        (4 * MB)
#define __XDMA_3RD      1

class XDMAClient : public QObject
{
    Q_OBJECT
public:
    // enum Status : int
    // {
    //     ST_IDLE,
    //     ST_RUNNING,
    // };

    /// @brief 参考电压枚举
    enum RefVoltage : int
    {
        RV_1_25 = 1,
        RV_1_5,
        RV_1_75,
        RV_2_0,
    };
    /// @brief 采样频率枚举
    enum SampleFreq : int
    {
        SF_25 = 1,
        SF_50,
        SF_75,
        SF_100,
    };
    /// @brief 触发模式枚举
    enum TriggerMode : int
    {
        TM_IMMED = 1,
        TM_EXT,
    };
    /// @brief 参考时钟枚举
    enum RefClock : int
    {
        RC_INTER = 1,
        RC_EXT,
    };

    XDMAClient();
    virtual ~XDMAClient();
    bool open();
    void close();
    bool start(
        RefVoltage rv,
        SampleFreq sf,
        TriggerMode tm,
        RefClock rc,
        quint64 channelNum = 6
    );
    bool stop();
    // bool set();
    QVector<QString> getSplitsRecord() {
        return splitsRecord;
    };
    bool channel6split(const QString& sourcePath, std::function<void(int)> cb = [] (int) {} );

private:
    QProcess *myProcess{nullptr};
    QMutex mtx;
    QWaitCondition wc;
    QThread *thr;
    // Status curSt{ST_IDLE};
    xdma_handle x_handle{nullptr};     ///< xdma 句柄
    xdma_name_info_t x_name_info;
    carelkit::Mempool *mempool;
    carelkit::MCWF *mcwf;
    // QAtomicInteger<bool> xdma_running{false};
    QAtomicInteger<bool> xdma_stopflag{false};
    QVector<QString> splitsRecord;

    void doWork();

    bool splitStopFlag{false};
    

signals:
    // void signalAcquisitionSizeFull(quint64 totalMb);
    void signalXferComplete(bool succ, const QString& fullFile);
};
