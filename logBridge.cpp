#include "logBridge.h"
#include <QApplication>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>

LogBridge *LogBridge::INST()
{
    static QMutex mutex;
    QMutexLocker locker(&mutex);
    static LogBridge instance;
    return &instance;
}

LogBridge::LogBridge() : QObject(nullptr)
{

}

// 自定义消息处理回调函数
void LogBridge::messageOutput(QtMsgType type, const QMessageLogContext &context, const QString &msg)
{
    // 获取文件名 (去除长路径，只保留 main.cpp)
    QString file = context.file ? QString(context.file) : "";
    if (!file.isEmpty()) {
        // 方法A: 使用 QFileInfo (简单但稍微慢一点点)
        // file = QFileInfo(file).fileName(); 
        
        // 方法B: 字符串截取 (性能更好，推荐在日志中使用)
        int lastSlash = file.lastIndexOf('/');
        if (lastSlash == -1) lastSlash = file.lastIndexOf('\\');
        if (lastSlash != -1) file = file.mid(lastSlash + 1);
    }
    // 获取行号
    int line = context.line;
    // 格式化日志
    QString contextInfo;
    if (!file.isEmpty()) {
        contextInfo = QString("%1:%2").arg(file).arg(line);
    }

    // 格式化日志内容 (添加时间、颜色等)
    QString txt;
    QString timestamp = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss ") + contextInfo;
    // QString timestamp = QDateTime::currentDateTime().toString("HH:mm:ss");
    
    // 根据类型设置颜色 (HTML格式)
    switch (type) {
    // case QtDebugMsg:
    //     txt = QString("<span style='color: green;'>[%1] [Debug] %2</span>").arg(timestamp, msg);
    //     break;
    case QtInfoMsg:
        txt = QString("<span style='color: blue;'>[%1] [Info] %2</span>").arg(timestamp, msg);
        break;
    case QtWarningMsg:
        txt = QString("<span style='color: orange;'>[%1] [Warning] %2</span>").arg(timestamp, msg);
        break;
    case QtCriticalMsg:
        txt = QString("<span style='color: red;'>[%1] [Critical] %2</span>").arg(timestamp, msg);
        break;
    case QtFatalMsg:
        txt = QString("<span style='color: darkred; font-weight: bold;'>[%1] [Fatal] %2</span>").arg(timestamp, msg);
        break;
    default:
        txt = QString("<span style='color: gray;'>[%1] [Debug] %2</span>").arg(timestamp, msg);
        break;
    }

    // 通过单例发射信号
    // 注意：这里是线程安全的，因为Qt的信号槽跨线程时会自动放入事件队列
    emit LogBridge::INST()->newLog(txt);
    
    // 保留控制台输出，可以取消下面注释（但在Windows发布版通常不需要）
    fprintf(stderr, "%s\n", msg.toLocal8Bit().constData());

    // 同时也写文件 (使用单例的文件写入器以避免频繁打开关闭IO)
    // static QFile outFile(QString("%1.log").arg(QDateTime::currentDateTime().toString("yyyy.MM.dd_HH.mm.ss")));
    // if (!outFile.isOpen()) outFile.open(QIODevice::WriteOnly | QIODevice::Truncate);
    // QTextStream ts(&outFile);
    // ts << msg << endl;
}

// 安装消息处理器 (在 QApplication 之前或之后均可，建议尽早)
void LogBridge::install()
{
    qInstallMessageHandler(messageOutput);
}
