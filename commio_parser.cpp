#include "commio.h"
#include <QThread>
#include <QDebug>
#include <QMutexLocker>
#include <QTimer>
#include <QSerialPortInfo>
#include <QSettings>
#include <QElapsedTimer>
#include <qmutex.h>
#include <regex>
#include <QHostAddress>
#include <QProcess>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QDataStream>
#include <QtConcurrent/QtConcurrent>
#include <QFutureSynchronizer>
#include <QtEndian> // 用于 qFromLittleEndian
#include <qmath.h>
#include "dc.h"

bool CommIO::commandStartSplitParse(QStringList curFilesFullName, bool ifSplit, bool ifParser)
{
    bool err = thrSplitting->commandStart(curFilesFullName, ifSplit, ifParser);
    if(err)
    {
        emit signalSplittingRateShare(0);
    }
    return err;
}

bool CommIO::checkBusySplitParse()
{
    // QMutexLocker locker(&thrSplitting->mtx);
    return thrSplitting->runningFlag;
}

/// @brief 数据解析
/// @param splits 每个通道的RAW数据文件名
void CommIO::dataParser(QVector<QString> splits)
{
    if (splits.size() != 6)
    {
        qCritical() << "参数错误!";
        return ;
    }

    DataParserResultDirect resultDirect;
    // 提前为 6 个通道分配好外层 QVector 的空间
    resultDirect.values.resize(6);
    resultDirect.keys.resize(6);

    // 使用 QFutureSynchronizer 管理并行任务
    QFutureSynchronizer<void> synchronizer;
#if 0
    // 循环解析 6 个通道文件
    for (int ch = 0; ch < 6; ++ch) 
    {
        QString fileName = splits[ch];
        QFile file(fileName);
        if (!file.open(QIODevice::ReadOnly)) {
            qCritical() << "无法打开文件:" << fileName;
            return;
        }

        resultDirect.values.push_back(QVector<double>());
        resultDirect.keys.push_back(QVector<double>());

        // 使用 DataStream 读取二进制流
        QDataStream in(&file);
        // 根据采集卡存储格式设置字节序（通常是小端 LittleEndian）
        in.setByteOrder(QDataStream::LittleEndian); 
        // 如果存储的是 float，设置为 SinglePrecision；如果是 double，设置为 DoublePrecision
        // in.setFloatingPointPrecision(QDataStream::SinglePrecision);
        int i = 0;
        while (!in.atEnd())
        {
            int16_t rawValue; // 16bits 数据宽度
            in >> rawValue;
            resultDirect.values[ch].append(static_cast<double>(rawValue));
            resultDirect.keys[ch].append(static_cast<double>(i++));
        }

        file.close();
    }
    // qDebug() << "++++++++++++++++++++++++++++++++++++++++++";

#else
    for (int ch = 0; ch < 6; ++ch) 
    {
        // 将每个通道的解析抛入线程池并行执行
        synchronizer.addFuture(QtConcurrent::run([=, &resultDirect]() {
            QString fileName = splits[ch];
            QFile file(fileName);
            if (!file.open(QIODevice::ReadOnly)) {
                qCritical() << "无法打开文件:" << fileName;
                return;
            }

            qint64 fileSize = file.size();
            // 计算 16-bit 数据的个数
            int dataCount = fileSize / sizeof(int16_t);

            // 预分配内存，彻底避免 append 导致的扩容耗时
            resultDirect.values[ch].resize(dataCount);
            resultDirect.keys[ch].resize(dataCount);

            // 获取底层数据指针，直接操作内存，速度最快
            double* pValues = resultDirect.values[ch].data();
            double* pKeys   = resultDirect.keys[ch].data();

            // 文件内存映射 (Memory Mapping)
            uchar* mappedData = file.map(0, fileSize);
            if (mappedData) {
                const int16_t* rawData = reinterpret_cast<const int16_t*>(mappedData);
                for (int i = 0; i < dataCount; ++i) {
                    // qFromLittleEndian 确保大小端兼容，在 x86/x64 上会被编译器优化为无开销的强制转换
                    pValues[i] = static_cast<double>(qFromLittleEndian<int16_t>(rawData[i]));
                    pKeys[i]   = static_cast<double>(i);
                }
                file.unmap(mappedData);
            } else {
                // Fallback 方案：如果系统不支持 map 或内存不足，则使用 bulk 一次性读取
                QByteArray buffer = file.readAll();
                const int16_t* rawData = reinterpret_cast<const int16_t*>(buffer.constData());
                for (int i = 0; i < dataCount; ++i) {
                    pValues[i] = static_cast<double>(qFromLittleEndian<int16_t>(rawData[i]));
                    pKeys[i]   = static_cast<double>(i);
                }
            }
            file.close();
        }));
    }

    // 阻塞等待所有 6 个通道的文件解析完毕
    synchronizer.waitForFinished();
#endif

    // 显示
    emit signalDataParser(resultDirect);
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
