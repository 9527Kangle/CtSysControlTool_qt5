#include "commio.h"
#include <QThread>
#include <QDebug>
#include <QMutexLocker>
#include <QTimer>
#include <QSerialPortInfo>
#include <QSettings>
#include <QElapsedTimer>
#include <regex>
#include <QHostAddress>
#include <QProcess>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QDataStream>
#include <qmath.h>
#include "dc.h"

/// @brief 数据解析
/// @param splits 每个通道的RAW数据文件名
void CommIO::dataParser(QVector<QString> splits)
{
    static QThread *_thr = nullptr;
    if (_thr)
    {
        qCritical() << "解析器忙!";
        return ;
    }

    _thr = new QThread(this);


    if (splits.size() != 6)
    {
        qCritical() << "参数错误!";
        return ;
    }

    double start = DC::INST()["TLS_start_nm"].toVar().toFloat();
    double stop = DC::INST()["TLS_stop_nm"].toVar().toFloat();
    // double step = DC::INST()["TLS_speed_nm_s"].toVar().toFloat();
    

    static double startOld = 0;
    static double stopOld  = 0;
    static double stepOld  = 0;

    DataParserResult result;

    // 点数计算
    result.points = DC::INST()["acq_size"].toVar().toFloat() / 6.0 / sizeof(int16_t);
    // result.points = (stop - start) / step + 1;
    // qDebug() << "点数计算:" << result.points;

    // double step = qAbs(stop - start) / result.points;
    // qDebug() << "STEP计算:" << step;

    // result.wavelengths.clear();

    // // 计算波长轴
    // for(int i = 0; i < result.points; ++i) 
    // {
    //     result.wavelengths.append(start + i * step);
    // }

    auto& allChannelVoltages = result.allChannelVoltages;
    allChannelVoltages.clear();
    // allChannelVoltages.reserve(6);
    // qDebug() << allChannelVoltages.size();
    // QVector<QVector<double>> allChannelVoltages(6, QVector<double>(result.points));
    // 循环解析 6 个通道文件
    for (int ch = 0; ch < 6; ++ch) 
    {
        QString fileName = splits[ch];
        // QString fileName = QString("%1/channel_%2.bin").arg(baseDir).arg(ch + 1);
        QFile file(fileName);
        // qDebug() << 1;
        if (!file.open(QIODevice::ReadOnly)) {
            qCritical() << "无法打开文件:" << fileName;
            return;
        }
        // qDebug() << 2;

        // 使用 DataStream 读取二进制流
        QDataStream in(&file);
        // 根据采集卡存储格式设置字节序（通常是小端 LittleEndian）
        in.setByteOrder(QDataStream::LittleEndian); 
        // 如果存储的是 float，设置为 SinglePrecision；如果是 double，设置为 DoublePrecision
        // in.setFloatingPointPrecision(QDataStream::SinglePrecision);


        allChannelVoltages.push_back(QVector<double>());
        allChannelVoltages[ch].reserve(result.points);
        // qDebug() << 3;

        for (int i = 0; i < result.points && !in.atEnd(); ++i) {
            // qDebug() << 4 << "- " << i;
            int16_t rawValue; // 假设采集卡存的是 32位 float
            in >> rawValue;
            allChannelVoltages[ch].append(static_cast<double>(rawValue));
        }
        file.close();
    }

    // 显示
    emit signalDataParser(result);
}

/**
 * @brief 将采集卡原始电压转换为光功率 dBm
 * @param voltage  采集卡读到的电压值 (V)
 * @param responsivity 探测器响应度 (通常在 0.8 ~ 0.9 A/W 左右)
 * @param ampGain 放大器增益 (V/A，例如 10^4 或 10^5)
 * @return double 转换后的 dBm 值
 */
double CommIO::voltageToDBm(double voltage, double responsivity, double ampGain)
{
    // 1. 防止输入电压为 0 或负数（噪声可能导致极小负值），否则 log10 会报错
    if (voltage <= 1e-9) {
        return -100.0; // 返回一个极小值代表无光
    }

    // 2. 电压 -> 电流 -> 瓦特 (W)
    // 电流 I = V / Gain
    // 功率 W = I / Responsivity
    double powerW = voltage / (ampGain * responsivity);

    // 3. 瓦特 (W) -> 分贝毫瓦 (dBm)
    // 公式: dBm = 10 * log10( P(W) / 0.001 )
    double powerDBm = 10.0 * qLn(powerW / 0.001) / qLn(10.0);

    return powerDBm;
}
