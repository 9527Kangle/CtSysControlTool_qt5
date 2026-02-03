#pragma once

#include <QObject>
#include <QMutex>

class LogBridge : public QObject
{
    Q_OBJECT
public:
    static LogBridge *INST();
    static void install();
signals:
    void newLog(const QString& log);

private:
    LogBridge();
    static void messageOutput(QtMsgType type, const QMessageLogContext &context, const QString &msg);
};