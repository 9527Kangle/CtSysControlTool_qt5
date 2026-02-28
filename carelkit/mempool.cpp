#include "./mempool.h"
#include <QDebug>

__CARELKIT_NAMESPCE_BEGIN

MempoolItem::MempoolItem(quint64 itemBaseBytes)
{
    ba.reserve(itemBaseBytes);
}

quint64 MempoolItem::getSize()
{
    return ba.size();
}

void MempoolItem::resize(quint64 size)
{
    ba.resize(size);
}

void MempoolItem::setBusy()
{
    isBusy.storeRelease(true);
}

void MempoolItem::clearBusy()
{
    isBusy.storeRelease(false);
}

bool MempoolItem::checkBusy()
{
    return isBusy.loadAcquire();
}

void MempoolItem::release()
{
    clearBusy();
}

void *MempoolItem::getDataPtr()
{
    char *_data = ba.data();
    return static_cast<void*>(_data);
}

MempoolItem *Mempool::getItemByDataPtr(void *dataPtr)
{
    for (auto& ba : pool)
    {
        if (ba->getDataPtr() == dataPtr)
        {
            return ba;
        }
    }

    return nullptr;
}

Mempool::Mempool(quint64 itemNum, quint64 itemBaseBytes)
{
    for (int i = 0; i < itemNum; ++i)
    {
        MempoolItem *ba = new MempoolItem(itemBaseBytes);
        pool.push_back(ba);
    }
}

Mempool::~Mempool()
{
    for (auto& item : pool)
    {
        delete item;
    }
}

MempoolItem *Mempool::getWithSetbusyAvailbleItem()
{
    for (auto& item : pool)
    {
        if (!item->checkBusy())
        {
            item->setBusy();
            return item;
        }
    }

    qWarning() << "没有可用的内存池对象!";

    return nullptr;
}

bool Mempool::checkHasAvailbleItem()
{
    for (auto& item : pool)
    {
        if (!item->checkBusy())
        {
            return true;
        }
    }

    return false;
}

quint64 Mempool::getAvailbleItemCount()
{
    quint64 cnt = 0;
    for (auto& item : pool)
    {
        if (!item->checkBusy())
        {
            ++cnt;
        }
    }

    return cnt;
}

quint64 Mempool::getTotalItemCount()
{
    return pool.size();
}

__CARELKIT_NAMESPCE_END
