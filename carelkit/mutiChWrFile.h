#pragma once
#include "./_macros.h"
#include <QObject>
#include <QQueue>
#include <QRecursiveMutex>
#include <QAtomicInteger>
#include <functional>
#include <QFile>
#include <QWaitCondition>
#include <QRandomGenerator>
#include "./waio.h"
__CARELKIT_NAMESPCE_BEGIN

#define __USE_WAIO                  1
#define MEMPOOLBLOCK_NUMBER         50//200
#define MEMPOOLBLOCK_MIN_SIZE       (32 * MB)

struct MemPoolBlock;

class MCWF : public QObject
{
    Q_OBJECT
public:
    MCWF(
        std::function<QString(quint64 ch, quint64 idx)> nameMaker,
        std::function<void(void *data)> freeData,
        quint64 channelNum = 6, quint64 cellBytes = 0
    );
    MCWF(const MCWF&) = delete;
    MCWF(MCWF&&) = delete;
    virtual ~MCWF();
    // bool write(const QByteArray& data, qint64 chReloc = -1);
    bool write(const void *data, quint64 size, qint64 chReloc = -1);
    void reset();
    bool resetCheck();
    quint64 getTotalSize(quint64 channelIndex);
    static QByteArray generateRandomBytes(int length);
    void testTruncFinal(quint64 channelIndex, quint64 size);
    QString testGetFileFullPathFinal(quint64 channelIndex = 0);

private:
    struct DataWithSize
    {
        void *data;
        void *curPtr;
        quint64 size{0};
    };

    static QVector<MemPoolBlock*> memPoolAvailble;
    static MemPoolBlock* getBlockAvailbleWithSetBusy();
    static quint64 getBlockAvailbleCount();
    static bool checkBlockIsAllEmpty();
    // bool write()

    QVector<quint64> totalFileSizeList{0};
    QVector<quint64> totalFileSizeLastList{0};
    // quint64 totalFileSize{0};
    // quint64 totalFileSizeWrited{0};
    // QRecursiveMutex rmtx;
    QMutex dataQueueMtx;
    // QQueue<MemPoolBlock*> dataQueue;
    QQueue<DataWithSize> dataQueue;
    QWaitCondition *dataQueueWc;
    QThread *thrWork{nullptr};
    void doWork();
    QAtomicInteger<bool> stopFlag{false};
    QAtomicInteger<bool> resetFlag{false};
    quint64 curChannel{0};
    quint64 curIndex{0};
    QString curCellFileName;
    std::function<QString(quint64,quint64)> curNameMaker;
    std::function<void(void *data)> curFreeData;
    quint64 curCellBytes; // 0 - ∞, >0 - ..
    quint64 curChannelNum;
#if __USE_WAIO
    QVector<tk_aio_t*> files;
#else
    QVector<QFile *> files;
#endif
};









__CARELKIT_NAMESPCE_END