#include "./xdma.h"
#include <stdio.h>
#include <stdlib.h>
#include <QThread>
#include <QDebug>
#include "carelkit.h"

typedef struct 
{
    int id;
} xdma_handle_stub_t;

int xdma_get_device_id(xdma_handle handle,xdma_name_info_t* xdma_dev_info)
{
    xdma_dev_info->device_id = 0;
    xdma_dev_info->ver_id = 0;
    return 0;
}

xdma_handle xdma_dev_init(uint32_t device_id)
{ 
    xdma_handle _stub = ::malloc(sizeof(xdma_handle_stub_t));
    return _stub;
}

int xdma_device_destroy(xdma_handle handle)
{
    if (handle)
        ::free(handle);

    return 0;
}

int xdma_dev_read(xdma_handle handle, int channel_id, char *buf, size_t size)
{
    Q_UNUSED(handle);
    Q_UNUSED(channel_id);
    // QByteArray ba = carelkit::MCWF::generateRandomBytes(size);
    // memcpy(buf, ba.data(), size);
    QThread::msleep(50); // 延时模拟
    return size;
}

int xdma_dev_reg_write(xdma_handle handle, uint32_t reg_addr, uint32_t write_value)
{
    qDebug() << QString("[XDMA.STUB]%1# wr reg[%2] val %3")
                    .arg(__func__)
                    .arg(reg_addr)
                    .arg(write_value);

    return 0;
}


