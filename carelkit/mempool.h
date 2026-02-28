#pragma once
#include "./_macros.h"
#include <QObject>
#include <QAtomicInteger>

__CARELKIT_NAMESPCE_BEGIN

class Mempool;

class MempoolItem 
{
    friend class Mempool;
public:
    MempoolItem(quint64 itemBaseBytes);
    quint64 getSize();
    void resize(quint64 size);
    void release();
    void *getDataPtr();
private:
    QByteArray ba;
    QAtomicInteger<bool> isBusy{false};
    void setBusy();
    void clearBusy();
    bool checkBusy();
};

class Mempool : public QObject
{
public:
    Mempool(quint64 itemNum, quint64 itemBaseBytes);
    MempoolItem *getWithSetbusyAvailbleItem();
    bool checkHasAvailbleItem();
    quint64 getAvailbleItemCount();
    quint64 getTotalItemCount();
    MempoolItem *getItemByDataPtr(void *dataPtr);

    virtual ~Mempool();

private:
    QVector<MempoolItem*> pool;
};

__CARELKIT_NAMESPCE_END
