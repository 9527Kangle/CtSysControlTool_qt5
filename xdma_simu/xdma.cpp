#include "./xdma.h"
#include <stdio.h>
#include <stdlib.h>
#include <QThread>
#include <QDebug>
#include <qmath.h>
#include <vector>
#include <cmath>
#include <cstring>
#include <algorithm>
#include "carelkit.h"
#include "dc.h"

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

static bool _xdma_dev_read_reset = false;

void xdma_dev_read_simu_reset()
{
    _xdma_dev_read_reset = true;
}

/**
 * @brief 模拟 PCIe 905 AD 读取函数（交织模式）
 * 数据格式：16bit (2字节) 每样本，6个通道数据循环出现
 */
int xdma_dev_read(xdma_handle handle, int channel_id, char *buf, size_t size)
{
    Q_UNUSED(handle);
    Q_UNUSED(channel_id);
    // QByteArray ba = carelkit::MCWF::generateRandomBytes(size);
    // memcpy(buf, ba.data(), size);
    // QThread::msleep(50); // 延时模拟
#if 0
    // 全局位置偏移，用于模拟连续扫描时波长的变化
    static size_t g_total_sample_index = 0;

    // 忽略 channel_id 或仅判断是否为 0
    if (buf == nullptr || size == 0) return 0;

    int16_t *ptr = reinterpret_cast<int16_t*>(buf);
    size_t num_samples = size / 2; // 总样本数（所有通道相加）

    // 模拟 6 个通道在扫描时的不同中心峰值
    double centers[6] = {1000.0, 2000.0, 3000.0, 4000.0, 5000.0, 6000.0};
    double sigma = 400.0;
    double max_val = 30000.0;

    for (size_t i = 0; i < num_samples; ++i) {
        // 计算当前样本属于哪个通道 (0-5)
        int ch = (g_total_sample_index + i) % 6;
        
        // 模拟当前通道在该时间点的电压值（对应 6317 扫描位置）
        // 这里的 time_step 模拟波长随时间的线性变化
        size_t time_step = (g_total_sample_index + i) / 6; 
        
        double diff = static_cast<double>(time_step) - centers[ch];
        double val = max_val * std::exp(-(diff * diff) / (2 * sigma * sigma));
        
        // 加入底噪
        val += (rand() % 1500);

        ptr[i] = static_cast<int16_t>(std::clamp(val, -32768.0, 32767.0));
    }

    g_total_sample_index += num_samples;
    return static_cast<int>(size);
#endif
#if 0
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
#endif

#if 1
    static int16_t _seq = 0;
    static int _ch = 0;
    
    int16_t *buf_u16 = (int16_t *)buf;

    for (size_t i = 0; i < size / sizeof(int16_t); ++i)
    {
        buf_u16[0] = std::sin((float)(_seq) * 0.001f) * 8000;
        // buf_u16[0] = 0;
        buf_u16 ++;
        if (++_ch >= 6)
        {
            _ch = 0;
            ++_seq;
        }
    }
#endif

#if 0
    bzero(buf, size);
#endif

#if 0
    // 为 6 个通道定义不同的中心波长（模拟 AWG 器件）
    // 假设 6317 正在 1260-1360nm 扫描，我们把峰值设在中间
    static const double centers[6] = {1280.0, 1290.0, 1300.0, 1310.0, 1320.0, 1330.0};
    static const double bandwidth = 2.0; // 模拟 2nm 带宽

    double startWvl = DC::INST()["TLS_start_nm"].toVar().toFloat();
    double stopWvl = DC::INST()["TLS_stop_nm"].toVar().toFloat();
    // double stepWvl = DC::INST()["TLS_speed_nm_s"].toVar().toFloat();
    double stepWvl = sizeof(float);

    // 计算总点数
    // int points = qRound((stopWvl - startWvl) / stepWvl) + 1;
    int points = DC::INST()["acq_size"].toVar().toFloat() / 6.0 / sizeof(float);

    static int ch = 0;
    static int i = 0;
    static int points_next = 0;
    float *buf_f = (float*)(buf);

    if (_xdma_dev_read_reset)
    {
        _xdma_dev_read_reset = false;
        ch = 0;
        i = 0;
        points_next = 0;
    }

    points_next += (size / 6.0 / sizeof(float));
    if (points_next > points)
    {
        memset(buf, 0, size);
        points_next = points;
    }

    for (; i < points_next; ++i)
    {
        double currentWvl = startWvl + i * stepWvl;

        // 模拟高斯响应曲线 (电压信号)
        // 公式: V = exp( - (w - center)^2 / (2 * sigma^2) )
        static const double sigma = bandwidth / 2.355; 
        for (int ch = 0; ch < 6; ++ch)
        {
            double diff = currentWvl - centers[ch];
            double _exp = -(diff * diff) / (2 * sigma * sigma);
            double voltage = qExp(_exp);

            // 添加少量随机噪声 (0.0 - 0.05V)
            // voltage += (double)(qrand() % 100) / 2000.0;

            // buf_f[0] = voltage;
            buf_f[0] = i;
            buf_f ++;

            #if 1
            if (ch == 0)
            {
                if (i < 100) {
                    qDebug() << "currentWvl: " << currentWvl << "\n";
                    qDebug() << "sigma: " << sigma << "\n";
                    qDebug() << "diff: " << diff << "\n";
                    qDebug() << "_exp: " << _exp << "\n";
                    qDebug() << "voltage: " << voltage << "\n";
                }
            }
            #endif
        }
        

       
    }
#endif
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


