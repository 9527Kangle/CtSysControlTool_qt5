#include "commio.h"
// #include <qassert.h>
#include <QThread>
#include <QDebug>
#include <QMutexLocker>
#include <QTimer>
#include <QSerialPortInfo>
#include <QSettings>
#include <QElapsedTimer>
#include <qdebug.h>
#include <qmutex.h>
#include <qthread.h>
#include <qvector.h>
#include <regex>
#include <QHostAddress>
#include <QProcess>
#include <QEventLoop>
#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include "./commio_handler_tls.hpp"
#include "dc.h"



ThreadSplitting::ThreadSplitting(CommIO *commio) 
    : QThread(nullptr), _commio(commio)
{

}

ThreadSplitting::~ThreadSplitting()
{

}

bool ThreadSplitting::commandStart(QStringList curFilesFullName, bool _ifSplit, bool _ifParser)
{
    QMutexLocker locker(&mtx);

    if (runningFlag)
    {
        qCritical() << "ThreadSplitting is already running";
        return false;
    }

    _curFilesFullName = curFilesFullName;
    ifSplit = _ifSplit; 
    ifParser = _ifParser;
    runningFlag = true;
    wc.wakeOne();

    return true;
}

void ThreadSplitting::run()
{
    for (;;)
    {
        wc.wait(&mtx);
        splittingResult = false;

        QVector<QVector<QString>> splitssplits;
        for (int i = 0; i < _curFilesFullName.size(); ++i)
        // for (auto cf : _curFilesFullName)
        {
            QVector<QString> splits;
            // QThread::msleep(100);
            auto cf = _curFilesFullName[i];
            for (int j = 0; j < 6; ++j)
            {
                splits << QString("%1.split%2").arg(cf).arg(j + 1);
            }
            splitssplits << splits;

            if (ifSplit)
            {
                qDebug() << "--正在拆分:" << cf;
                if (!_commio->DACCli->channel6split(cf, [&](int rate) { 
                    int _rate = (i * 100 + rate) / _curFilesFullName.size();
                    // qDebug() << "----------- rate: " << _rate;
                    emit signalSplittingRate(_rate);
                })) 
                {
                    qDebug() << "拆分失败";
                    splittingResult = false;
                    emit signalSplittingFinished(false);
                    return;
                }
            }
        }
        emit signalSplittingRate(100);
        splittingResult = true;
        emit signalSplittingFinished(true);

        if (ifParser)
        {
            emit signalParserStatus(true);
            for (auto &splits : splitssplits)
                _commio->dataParser(splits);
            
            emit signalParserStatus(false);
        }

        runningFlag = false;
    }
}
