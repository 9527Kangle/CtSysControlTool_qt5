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
#include <QtConcurrent/QtConcurrent>
#include <QFutureSynchronizer>
#include <QtEndian>
#include <qmath.h>
#include "dc.h"

namespace {

int16_t readSampleLE(const int16_t *raw, int index)
{
    return qFromLittleEndian<int16_t>(raw[index]);
}

/// min-max 包络降采样：每桶 2 点，保留振荡上下沿，缩放后不易失真
void fillChannelPlotSeries(const int16_t *rawData, int dataCount,
                           double startNm, double stopNm, int maxPoints,
                           QVector<double> &keys, QVector<double> &values)
{
    keys.clear();
    values.clear();
    if (dataCount <= 0)
        return;

    const double nmSpan = stopNm - startNm;
    const double indexToNm = (dataCount > 1) ? (nmSpan / (dataCount - 1)) : 0.0;
    auto indexToWavelength = [&](int idx) {
        return startNm + idx * indexToNm;
    };

    if (dataCount <= maxPoints) {
        keys.resize(dataCount);
        values.resize(dataCount);
        for (int i = 0; i < dataCount; ++i) {
            values[i] = static_cast<double>(readSampleLE(rawData, i));
            keys[i] = indexToWavelength(i);
        }
        return;
    }

    const int pairBudget = maxPoints / 2;
    const int numBuckets = qMax(1, pairBudget);
    keys.reserve(numBuckets * 2);
    values.reserve(numBuckets * 2);
    const int bucketSize = qMax(1, (dataCount + numBuckets - 1) / numBuckets);

    for (int b = 0; b < numBuckets; ++b) {
        const int i0 = b * bucketSize;
        if (i0 >= dataCount)
            break;
        int i1 = qMin(i0 + bucketSize, dataCount);

        int iMin = i0;
        int iMax = i0;
        int16_t vMin = readSampleLE(rawData, i0);
        int16_t vMax = vMin;
        for (int i = i0 + 1; i < i1; ++i) {
            const int16_t v = readSampleLE(rawData, i);
            if (v < vMin) {
                vMin = v;
                iMin = i;
            }
            if (v > vMax) {
                vMax = v;
                iMax = i;
            }
        }

        if (iMin <= iMax) {
            keys.append(indexToWavelength(iMin));
            values.append(static_cast<double>(vMin));
            if (iMax != iMin) {
                keys.append(indexToWavelength(iMax));
                values.append(static_cast<double>(vMax));
            }
        } else {
            keys.append(indexToWavelength(iMax));
            values.append(static_cast<double>(vMax));
            keys.append(indexToWavelength(iMin));
            values.append(static_cast<double>(vMin));
        }
    }
}

bool parseChannelFile(const QString &fileName, double startNm, double stopNm, int maxPoints,
                      QVector<double> &keys, QVector<double> &values, int &sourcePointCount)
{
    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly)) {
        qCritical() << "无法打开文件:" << fileName;
        return false;
    }

    const qint64 fileSize = file.size();
    sourcePointCount = static_cast<int>(fileSize / sizeof(int16_t));
    if (sourcePointCount <= 0) {
        keys.clear();
        values.clear();
        file.close();
        return true;
    }

    uchar *mappedData = file.map(0, fileSize);
    if (mappedData) {
        const int16_t *rawData = reinterpret_cast<const int16_t *>(mappedData);
        fillChannelPlotSeries(rawData, sourcePointCount, startNm, stopNm, maxPoints, keys, values);
        file.unmap(mappedData);
    } else {
        const QByteArray buffer = file.readAll();
        const int16_t *rawData = reinterpret_cast<const int16_t *>(buffer.constData());
        fillChannelPlotSeries(rawData, sourcePointCount, startNm, stopNm, maxPoints, keys, values);
    }
    file.close();
    return true;
}

int nmToSampleIndex(double nm, double startNm, double stopNm, int dataCount)
{
    if (dataCount <= 1)
        return 0;
    const double span = stopNm - startNm;
    if (span <= 0)
        return 0;
    double t = (nm - startNm) / span;
    t = qBound(0.0, t, 1.0);
    return qBound(0, static_cast<int>(t * (dataCount - 1)), dataCount - 1);
}

} // namespace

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
    return thrSplitting->runningFlag;
}

bool CommIO::reparseChannelPlotRange(const DataParserResultDirectPtr &result, int channel,
                                     double viewStartNm, double viewStopNm,
                                     QVector<double> &keys, QVector<double> &values)
{
    keys.clear();
    values.clear();
    if (!result || channel < 0 || channel >= 6 || result->splitPaths.size() != 6)
        return false;

    const QString &fileName = result->splitPaths[channel];
    if (fileName.isEmpty())
        return false;

    const double fullSpan = result->stopNm - result->startNm;
    double v0 = qMin(viewStartNm, viewStopNm);
    double v1 = qMax(viewStartNm, viewStopNm);
    if (fullSpan > 0 && (v1 - v0) >= fullSpan * 0.92) {
        keys = result->keys.value(channel);
        values = result->values.value(channel);
        return !keys.isEmpty();
    }

    v0 = qMax(v0, result->startNm);
    v1 = qMin(v1, result->stopNm);
    if (v1 <= v0)
        return false;

    const double margin = (v1 - v0) * 0.02;
    v0 = qMax(result->startNm, v0 - margin);
    v1 = qMin(result->stopNm, v1 + margin);

    int sourceCount = result->sourcePointCounts.value(channel, 0);
    if (sourceCount <= 0) {
        QFile probe(fileName);
        if (!probe.open(QIODevice::ReadOnly))
            return false;
        sourceCount = static_cast<int>(probe.size() / sizeof(int16_t));
        probe.close();
        if (sourceCount <= 0)
            return false;
    }

    int i0 = nmToSampleIndex(v0, result->startNm, result->stopNm, sourceCount);
    int i1 = nmToSampleIndex(v1, result->startNm, result->stopNm, sourceCount) + 1;
    if (i1 > sourceCount)
        i1 = sourceCount;
    if (i1 <= i0)
        i1 = qMin(i0 + 1, sourceCount);

    const int sliceCount = i1 - i0;
    const double sliceStartNm = result->startNm
        + (sourceCount > 1 ? (static_cast<double>(i0) / (sourceCount - 1)) * fullSpan : 0.0);
    const double sliceStopNm = result->startNm
        + (sourceCount > 1 ? (static_cast<double>(i1 - 1) / (sourceCount - 1)) * fullSpan : 0.0);

    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly)) {
        qCritical() << "无法打开文件:" << fileName;
        return false;
    }

    const qint64 byteOffset = static_cast<qint64>(i0) * sizeof(int16_t);
    const qint64 byteLength = static_cast<qint64>(sliceCount) * sizeof(int16_t);
    const int maxPoints = kPlotMaxDisplayPoints;

    uchar *mappedData = file.map(byteOffset, byteLength);
    if (mappedData) {
        const int16_t *rawData = reinterpret_cast<const int16_t *>(mappedData);
        fillChannelPlotSeries(rawData, sliceCount, sliceStartNm, sliceStopNm, maxPoints, keys, values);
        file.unmap(mappedData);
    } else {
        if (!file.seek(byteOffset))
            return false;
        const QByteArray buffer = file.read(byteLength);
        if (buffer.size() < byteLength)
            return false;
        const int16_t *rawData = reinterpret_cast<const int16_t *>(buffer.constData());
        fillChannelPlotSeries(rawData, sliceCount, sliceStartNm, sliceStopNm, maxPoints, keys, values);
    }
    file.close();
    return !keys.isEmpty();
}

/// @brief 数据解析（mmap + 并行 + 降采样，经共享指针发往 UI）
void CommIO::dataParser(QVector<QString> splits)
{
    if (splits.size() != 6)
    {
        qCritical() << "参数错误!";
        return ;
    }

    const double startNm = DC::INST()["TLS_start_nm"].toVar().toDouble();
    const double stopNm = DC::INST()["TLS_stop_nm"].toVar().toDouble();
    const int maxPoints = kPlotMaxDisplayPoints;

    auto result = QSharedPointer<DataParserResultDirect>::create();
    result->startNm = startNm;
    result->stopNm = stopNm;
    result->splitPaths = splits;
    result->values.resize(6);
    result->keys.resize(6);
    result->sourcePointCounts.resize(6);

    QFutureSynchronizer<void> synchronizer;
    for (int ch = 0; ch < 6; ++ch)
    {
        synchronizer.addFuture(QtConcurrent::run([=, &splits, &result]() {
            int sourceCount = 0;
            if (!parseChannelFile(splits[ch], startNm, stopNm, maxPoints,
                                  result->keys[ch], result->values[ch], sourceCount))
                return;
            result->sourcePointCounts[ch] = sourceCount;
        }));
    }
    synchronizer.waitForFinished();

    if (result->sourcePointCounts.value(0, 0) > maxPoints) {
        qInfo() << "数据解析降采样:"
                << result->sourcePointCounts.value(0) << "->" << result->values.value(0).size()
                << "点/通道 (max" << maxPoints << ", min-max 包络; 缩放后按可见区间重采样)";
    }

    emit signalDataParser(result);
}

double CommIO::voltageToDBm(double voltage, double responsivity, double ampGain)
{
    if (voltage <= 1e-9) {
        return -100.0;
    }

    double powerW = voltage / (ampGain * responsivity);
    double powerDBm = 10.0 * qLn(powerW / 0.001) / qLn(10.0);

    return powerDBm;
}
