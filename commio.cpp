#include "commio.h"
// #include <qassert.h>
#include <QThread>
#include <QDebug>
#include <QMutexLocker>
#include <QTimer>
#include <QSerialPortInfo>
#include <QSettings>
#include <QElapsedTimer>
#include <qapplication.h>
#include <qdebug.h>
#include <qmessagebox.h>
#include <qthread.h>
#include <regex>
#include <QHostAddress>
#include <QProcess>
#include <QEventLoop>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QVBoxLayout>
#include <QLabel>
#include "./commio_handler_tls.hpp"
#include "dc.h"
// #include "./commio_handler_dac.hpp"

ScpiClient::ScpiClient() : QObject{nullptr}
{//qDebug() << "Worker thread id:" << QThread::currentThreadId();
    _thread = new QThread;
    moveToThread(_thread);
    connect(_thread, &QThread::started, this, &ScpiClient::initInThread);
    _thread->start();

    // initInThread();

    // // 结束清理
    // connect(worker, &Worker::finished,
    //         thread, &QThread::quit);
    // connect(worker, &Worker::finished,
    //         worker, &QObject::deleteLater);
    // connect(thread, &QThread::finished,
    //         thread, &QObject::deleteLater);

}

ScpiClient::~ScpiClient()
{
    tcpSocket->close();
}

void ScpiClient::reconnect(const QString& addr)
{
    QMutexLocker locker(&rmutex);
    // tcpSocket->disconnect();
    newAddr = addr;
    addrChangedFlag = true;
    _reconnectRetryTimer.invalidate();
}

void ScpiClient::reconnect()
{
    QMutexLocker locker(&rmutex);
    // tcpSocket->disconnect();
    // if (tcpSocket->state() == QAbstractSocket::ConnectedState)
    addrChangedFlag = true;
    _reconnectRetryTimer.invalidate();
}

void ScpiClient::setNetworkConfig(const QString& netIf, const QString& localIp)
{
    QMutexLocker locker(&rmutex);
    _netInterface = netIf;
    _localIp = localIp;
}

void ScpiClient::initInThread(void)
{
    qDebug() << "Worker thread id:" << QThread::currentThreadId();
    tcpSocket = new QTcpSocket(this);
    // tcpSocket->bind(0, QTcpSocket::ReuseAddressHint);
    connect(tcpSocket, &QTcpSocket::connected, this, &ScpiClient::onConnected);
    connect(tcpSocket, &QTcpSocket::disconnected, this, &ScpiClient::onDisconnected);
    connect(tcpSocket,
        QOverload<QAbstractSocket::SocketError>::of(&QTcpSocket::error), 
        this, &ScpiClient::onErrorOccurred);

    QTimer *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &ScpiClient::checkConnection);
    timer->start(1000);

    timerForDisconn = new QTimer(this);
    connect(timerForDisconn, &QTimer::timeout, this, [&]()
    {
        if (tcpSocket->state() == QAbstractSocket::ConnectingState)
        {
            qWarning() << "强制断开！";
            tcpSocket->abort();
        }
    });
    // timerForDisconn->start(1000);
    _netRecoveryTimer.start();
}

void ScpiClient::checkConnection()
{
    QMutexLocker locker(&rmutex);
    switch (tcpSocket->state())
    {
        
        case QAbstractSocket::ConnectingState:
        case QAbstractSocket::ConnectedState:
            if (addrChangedFlag)
            {
                if (timerForDisconn->isActive())
                {
                    qDebug() << "断开中";
                }
                else {
                    tcpSocket->disconnectFromHost();
                    timerForDisconn->setSingleShot(true);
                    timerForDisconn->start(6000);
                }
            }
            break;
        case QAbstractSocket::UnconnectedState:
            if (addrChangedFlag)
            {
                if (_reconnectRetryTimer.isValid() &&
                    _reconnectRetryTimer.elapsed() < _reconnectRetryIntervalMs)
                {
                    break;
                }
                addrChangedFlag = false;
                static const std::regex IP_PORT_REGEX(R"(^(\d{1,3}\.\d{1,3}\.\d{1,3}\.\d{1,3}):(\d{1,5})$)");
                std::smatch match;
                std::string _stdNewAddr = newAddr.toStdString();
                if (!std::regex_match(_stdNewAddr, match, IP_PORT_REGEX))
                {
                    qWarning() << "清空无效的地址: " << newAddr;
                    newAddr = "";
                    break;
                }

                QString ipStr = QString::fromStdString(match[1].str());
                QString portStr = QString::fromStdString(match[2].str());
                ushort port = portStr.toUShort();

                // 自动恢复网卡（5秒冷却）
                if (!_netInterface.isEmpty() && !_localIp.isEmpty())
                {
                    if (!_netRecoveryTimer.isValid() || _netRecoveryTimer.elapsed() >= 5000)
                    {
#if !defined(__x86_64__) && !defined(_M_X64)
                        QString ifconfigCmd = QString("ifconfig %1 %2 netmask %3 up")
                            .arg(_netInterface).arg(_localIp).arg("255.255.255.0");
                        qWarning() << "自动恢复网卡:" << ifconfigCmd;
                        QProcess::execute(ifconfigCmd);
#else
                        qWarning() << "跳过ifconfig(x86模拟)";
#endif
                        _netRecoveryTimer.restart();
                    }
                }

                qDebug() << "准备连接 " << ipStr << ":" << port;
                tcpSocket->connectToHost(QHostAddress(ipStr), port);
                _reconnectRetryTimer.restart();
            }
            break;
        default:
            break;
    }
}

void ScpiClient::onConnected()
{
    QMutexLocker locker(&rmutex);
    qDebug() << "连接成功";
    emit signalConnStatus(true);
}

void ScpiClient::onDisconnected()
{
    emit signalConnStatus(false);
    QMutexLocker locker(&rmutex);
    if (newAddr.isEmpty())
        return ;
    qDebug() << "连接断开, 准备重连";
    addrChangedFlag = true;
}

void ScpiClient::onErrorOccurred(QAbstractSocket::SocketError err)
{
    QMutexLocker locker(&rmutex);
    Q_UNUSED(err);
    qWarning() << "ERROR: " << tcpSocket->errorString();
    if (newAddr.isEmpty())
        return ;
    if (tcpSocket->state() != QAbstractSocket::UnconnectedState && 
        tcpSocket->state() != QAbstractSocket::ClosingState)
        return ;
    qDebug() << "连接失败, 准备重连";
    addrChangedFlag = true;
}

void ScpiClient::slotSendCommand(const QString& cmd, int delayMs, int msec, int readyReadMsec)
{
//     qDebug() << "W--- slotSendCommand: " << msec << " " << readyReadMsec;
    
    // 自动开头添加CMD, 并且将*?去掉这里是方便处理
#define __RETURN_WITH_OK(s, _ok) do { \
    QString _s = s; \
    if (_ok && !_s.isEmpty()) { \
        _s = QString("%1 %2").arg(cmd.split(' ')[0].remove('?').replace('*', "")).arg(_s); \
    } \
    emit signalSendCmdResp(_ok, _s); \
    if (_ok) { \
        /*QThread::msleep(50); 延时确保对端处理完成*/ \
    } \
    return; } while (0)

    QMutexLocker locker(&rmutex);
    if (tcpSocket->state() != QAbstractSocket::ConnectedState)
    {
        qWarning() << "未连接, 无法发送!";
        __RETURN_WITH_OK("", false);
    }

    // SCPI 命令通常需要以换行符（\n）或回车换行符（\r\n）结束
    QByteArray data = (cmd + "\n").toUtf8();

#if 0 // OPC
    QByteArray dataOPC = QString("*OPC?\n").toUtf8();
    if (-1 == tcpSocket->write(dataOPC))
    {
        qCritical() << tcpSocket->errorString();
        __RETURN_WITH_OK("", false);
    }
    if (!tcpSocket->waitForBytesWritten(msec))
    {
        qCritical() << "OPC发送失败";
        __RETURN_WITH_OK("", false);
    }
    if (!tcpSocket->waitForReadyRead(delayMs))
    {
        qCritical() << "OPC等待ready read失败" << delayMs;
        __RETURN_WITH_OK("", false);
    }
    QString result = QString::fromUtf8(tcpSocket->readAll()).trimmed();
    if (result != "1")
    {
        qCritical() << "OPC验证结果失败";
        __RETURN_WITH_OK("", false);
    } 
#else
    if (delayMs > 0)
        QThread::msleep(delayMs);
#endif
    // 写入数据
    qint64 bytesWr = tcpSocket->write(data);
    if (-1 == bytesWr)
    {
        qCritical() << tcpSocket->errorString();
        __RETURN_WITH_OK("", false);
    }

    if (!tcpSocket->waitForBytesWritten(msec))
    {
        qCritical() << "发送失败";
        __RETURN_WITH_OK("", false);
    }

    qWarning() << ">>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>" << cmd;
    QThread::msleep(100); // 防止粘包
    // 如果命令是查询 (*IDN?), 则等待响应
    if (cmd.endsWith('?'))
    {
        qWarning() << "等待响应";
        // QThread::msleep(500);
        if (!tcpSocket->waitForReadyRead(readyReadMsec))
        {
            qCritical() << "等待ready read失败";
            __RETURN_WITH_OK("", false);
        }
        QByteArray response = tcpSocket->readAll();
        // 清理响应字符串中的 SCPI 终止符 (\n 或 \r\n)
        QString result = QString::fromUtf8(response).trimmed(); 
//        qDebug() << "Received Response:" << result;
        qWarning() << "<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<" << result;
        __RETURN_WITH_OK(result, true);
    }

    __RETURN_WITH_OK("", true);
#undef __RETURN_WITH_OK
}

SerialCusClient::SerialCusClient(QObject *parent) : 
    QObject{parent}, port{new QSerialPort(this)}
{
    // _thread = new QThread;
    // moveToThread(_thread);
    // connect(_thread, &QThread::started, this, &SerialCusClient::initInThread);
    // _thread->start();
    // initInThread(); // no thread
}

SerialCusClient::~SerialCusClient()
{

}

void SerialCusClient::initInThread(void)
{
    connect(port, &QSerialPort::readyRead, this, &SerialCusClient::slotReadyRead);
    connect(port, &QSerialPort::errorOccurred, this, &SerialCusClient::slotError);
}

bool SerialCusClient::reopen(const QString& dev, quint32 baut)
{
    if (port->isOpen())
    {
        port->close();
        delete port;
        port = new QSerialPort(this);
    }

    port->setPortName(dev);
    port->setBaudRate(baut);
    // 8N1
    port->setDataBits(QSerialPort::DataBits::Data8);
    port->setParity(QSerialPort::Parity::NoParity);
    port->setStopBits(QSerialPort::StopBits::OneStop);
    port->setFlowControl(QSerialPort::FlowControl::NoFlowControl);

    bool ret = port->open(QIODevice::ReadWrite);
    if (!ret)
    {
        qCritical() << QString("串口 %1 打开失败! (%2)").arg(dev).arg(port->errorString());
    }
    else
    {
        qDebug() << QString("串口[%2] %1 打开成功").arg(dev).arg(baut);
        initInThread();
    }

    return ret;
}

void SerialCusClient::close()
{
    if (port->isOpen())
    {
        port->close();
        delete port;
        port = new QSerialPort(this);
    }
}

// bool SerialCusClient::reopen()
// {
//     if (!port->isOpen())
//     {
//         qCritical() << "无效的串口:" << port->portName();
//         return false;
//     }

//     port->close();

//     bool ret = port->open(QIODeviceBase::OpenMode::enum_type::ReadWrite);
//     if (!ret)
//     {
//         qCritical() << QString("串口 %1 打开失败! (%2)").arg(port->portName()).arg(port->errorString());
//     }

//     return ret;
// }

void SerialCusClient::slotReadyRead()
{
    QByteArray data = port->readAll();
    // qDebug() << "Serial RCV:" << data;

    /**拼包,分拆 */ 
    dataBuffer.append(data);

    // 循环寻找成对的 < 和 >
    while (true) 
    {
        int startIndex = dataBuffer.indexOf('<');
        int endIndex = dataBuffer.indexOf('>');

        // 情况 A: 没找到起始符，直接清空无用数据并退出
        if (startIndex == -1) {
            dataBuffer.clear(); 
            break;
        }

        // 情况 B: 找到了起始符，但没找到结束符（数据还没传完）
        if (endIndex == -1) {
            // 如果起始符不在开头，丢弃起始符之前的废数据
            if (startIndex > 0) {
                dataBuffer.remove(0, startIndex);
            }
            break; 
        }

        // 情况 C: 找到了匹配的一对，但 > 在 < 之前（异常数据）
        if (endIndex < startIndex) {
            dataBuffer.remove(0, endIndex + 1);
            continue; // 继续下一轮循环
        }

        // 情况 D: 成功提取出一个完整的指令 <xxx>
        // 取出 [startIndex + 1, endIndex - 1] 之间的内容
        QByteArray command = dataBuffer.mid(startIndex + 1, endIndex - startIndex - 1);
        
        // 发送提取出来的指令
        emit signalCommandQueue(QString(command));

        // 从缓冲区中移除已经处理过的数据（包括尖括号）
        dataBuffer.remove(0, endIndex + 1);
    }
}

void SerialCusClient::slotError(const QSerialPort::SerialPortError& err)
{
    if (err == QSerialPort::NoError)
        return ;
    if (err == QSerialPort::ResourceError)
    {
        qCritical() << "串口丢失!";
        port->close();
    }

    qCritical() << port->errorString();
}

bool SerialCusClient::sendCommand(const QString& cmd)
{
    if (!port->isOpen())
    {
        qCritical() << QString("串口 %1 未打开!").arg(port->portName());
        return false;
    }
    
    return port->write(cmd.toUtf8()) > 0;
}

/// @brief 列出所有port
/// @return QMap<portname, 描述>格式
QMap<QString,QString> SerialCusClient::listAllPorts()
{
    QMap<QString,QString> ret;
    const auto ports = QSerialPortInfo::availablePorts();
    // qDebug() << "ListPorts Start-----------------------";
    for (const auto& port : ports)
    {
        qDebug() << port.portName() << ":" << port.description();
        ret[port.portName()] = port.description();
    }
    // qDebug() << "ListPorts End-------------------------";

    return ret;
}   

CommIO *CommIO::_inst = nullptr;

CommIO::CommIO(
        const QString& ipTunableLaserSource,
        const QString& ipDataAcquisitionCard,
        const QString& serialOpticalPathEncoder,
        const QString& serialElectronicControlAttenuator
    )
    : QObject{nullptr}
{
    scpiCliTLS = new ScpiClient;
    // scpiCliDAC = new ScpiClient;
    engineTLS = new ScpiEngine(this);
    // engineDAC = new ScpiEngine(this);

    engineTLS->registerCommand(":IDN", new TLS_IDNHandler); // "*"替换为":"方便接收处理
    // engineTLS->registerCommand(":WAVELENGTH", new TLS_WaveLengthHandler);
    engineTLS->registerCommand(":WAV:SWE:STAR", new TLS_WavSweStarHandler);
    engineTLS->registerCommand(":WAV:SWE:STOP", new TLS_WavSweStopHandler);
    engineTLS->registerCommand(":WAV:SWE:SPE", new TLS_WavSweSpeHandler);
    engineTLS->registerCommand(":POW", new TLS_PowHandler);
    engineTLS->registerCommand(":POW:STAT", new TLS_PowStatHandler);
    engineTLS->registerCommand(":WAV:SWE", new TLS_WAVSEWHandler);
    // qDebug() << engineTLS->processLine("IDN 123");
    // qDebug() << engineTLS->processLine("WAVelength 5 PM");
    // scpiDac = new ScpiClient();

    // engineDAC->registerCommand(":IDN", new DAC_IDNHandler);

    // scpiCliTLS->reconnect("127.0.0.1:9001");
    // scpiCliDAC->reconnect("127.0.0.1:9002");

    connect(scpiCliTLS, &ScpiClient::signalSendCmdResp, this, [&](bool ok, const QString& resp){
        qDebug() << "TLS发送结果: " << ok;
        if (!ok || resp.isEmpty())
            return ;
        qDebug() << "TLS发送响应: " << resp;
        engineTLS->processLine(QString(resp).remove('\"'));
    });

    // connect(scpiCliDAC, &ScpiClient::signalSendCmdResp, this, [&](bool ok, const QString& resp){
    //     qDebug() << "DAC发送结果: " << ok << " " << resp;
    //     if (!ok)
    //         return ;
    //     engineDAC->processLine(QString(resp).remove('\"'));
    // });
    // 跟踪SCPI连接状态
    connect(scpiCliTLS, &ScpiClient::signalConnStatus, this, [this](bool succ){
        _scpiConnected = succ;
    });

    reconnectSendCommandNetTLS();
    // connect(this, &CommIO::signalSendCommandNetTLS, scpiCliTLS, &ScpiClient::slotSendCommand);
    // connect(this, &CommIO::signalSendCommandNetDAC, scpiCliDAC, &ScpiClient::slotSendCommand);

    // debug
    // SerialCusClient::listAllPorts();

    serCusCliOPE = new SerialCusClient(this);
    serCusCliECA = new SerialCusClient(this);
    // serCusCliOPE->reopen("COM4", 115200);
    // serCusCliECA->reopen("COM5", 115200);

    connect(serCusCliOPE, &SerialCusClient::signalCommandQueue, this, [&](const QString& cmd){
        qDebug() << "OPE Serial RCV Command: " << cmd;
        static const QMap<QString,std::function<void(QStringList)>> patterns = {
            { "OSW_VER(\.+)_SN(\.+)_C(\.+)", 
                [&](QStringList _list){
                    qDebug() << QString("OPE Ver: %1 Sn: %2 C: %3").arg(_list[1])
                                                                   .arg(_list[2])
                                                                   .arg(_list[3]);
                    queryMask |= Q_OPE_INFO;
                } 
            },
            { "OSW_SW_(01|02)_(01|02)_(01|02)_(01|02)_(01|02)_(01|02)_OK", 
                [&](QStringList _list){
                    queryMask |= S_OPE_ALL;
                } 
            },
            { "OSW_SW_(01|02)_(01|02)_(01|02)_(01|02)_(01|02)_(01|02)", 
                [&](QStringList _list){
                    for (int i = 1; i <= 6; ++i)
                        qDebug() << QString("OPE通道%1: %2").arg(i).arg(_list[i] == "01" ? "直通" : "接入");
                    queryMask |= Q_OPE_ALL;
                } 
            },
            { "SAVE_ALL_OK", 
                [&](QStringList _list){
                    queryMask |= S_OPE_SAVEALL;
                } 
            },
        };
        
        for (auto& p : patterns.keys())
        {
            std::smatch matches;
            std::string _cmd = cmd.toStdString();
            qDebug() << p;
            if (std::regex_match(_cmd, matches, std::regex(p.toStdString())))
            {
                QStringList _ll;
                for (auto& m : matches)
                    _ll << QString::fromStdString(m.str());
                patterns[p](_ll);
                break;
            }
        }
    });

    connect(serCusCliECA, &SerialCusClient::signalCommandQueue, this, [&](const QString& cmd){
        qDebug() << "ECA Serial RCV Command: " << cmd;
        static const QMap<QString,std::function<void(QStringList)>> patterns = {
            { "\.*VOA\.*_VER(\.+)_SN(\.+)_C(\.+)", //"MEMS-VOA-SM_VER(\.+)_SN(\.+)_C(\.+)",
                [&](QStringList _list){
                    qDebug() << QString("ECA Ver: %1 Sn: %2 C: %3").arg(_list[1])
                                                                   .arg(_list[2])
                                                                   .arg(_list[3]);
                    queryMask |= Q_ECA_INFO;
                } 
            },
            { "VOA_01_ATT_(\.+)_OK", 
                [&](QStringList _list){
                    if (queryMaskArgs.contains(CommIO::S_ECA_VOA01))
                    {
                        if (_list.size() > 0 && _list[0].toFloat() == queryMaskArgs[CommIO::S_ECA_VOA01].toFloat())
                        {
                            queryMask |= S_ECA_VOA01;
                        }
                    }
                    else
                        queryMask |= S_ECA_VOA01;
                } 
            },
            // { "OSW_SW_(01|02)_(01|02)_(01|02)_(01|02)_(01|02)_(01|02)", 
            //     [&](QStringList _list){
            //         for (int i = 1; i <= 6; ++i)
            //             qDebug() << QString("OPE通道%1: %2").arg(i).arg(_list[i] == "01" ? "直通" : "接入");
            //         queryMask |= Q_OPE_ALL;
            //     } 
            // },
            { "SAVE_ALL_OK", 
                [&](QStringList _list){
                    queryMask |= S_OPE_SAVEALL;
                } 
            },
        };
        
        for (auto& p : patterns.keys())
        {
            std::smatch matches;
            std::string _cmd = cmd.toStdString();
            qDebug() << p;
            if (std::regex_match(_cmd, matches, std::regex(p.toStdString())))
            {
                QStringList _ll;
                for (auto& m : matches)
                    _ll << QString::fromStdString(m.str());
                patterns[p](_ll);
                break;
            }
        }
    });

    // DAC数据采集卡
    DACCli = new XDMAClient();

    QTimer *timer = new QTimer(this);
    timer->setSingleShot(false);
    timer->setTimerType(Qt::TimerType::PreciseTimer);
    connect(timer, &QTimer::timeout, this, &CommIO::fsm);
    timer->start(100); // 100ms

    // // 到达单轮次采集长度
    // connect(DACCli, &XDMAClient::signalAcquisitionSizeFull, this, [&](quint64 totalMb)
    // {
    //     if (!startFlag || (step != DATAHANDLE_XFER && step != DATAHANDLE_SPLITTING))
    //         return ;

    //     // fullFlag = true;
    // });

    // 单轮采集完成
    connect(DACCli, &XDMAClient::signalXferComplete, this, [&](bool succ, const QString& fullFile)
    {
        if (!startFlag || (step != DATAHANDLE_XFER && step != DATAHANDLE_SPLITTING))
            return ;

        if (!succ)
            abortFlag = true;
        restartFlag = true;
        curFilesFullName << fullFile;
        
        // // debug 解析
        // // dataParser
        // QVector<QString> splits = DACCli->getSplitsRecord();
        // qDebug() << "-------------------------------------)))" << splits.size();
        // for (auto& split : splits) {
        //     qDebug() << split;
        // }
        // if (splits.size() == 6)
        // {
        //     dataParser(splits);
        // }
    });

    // 拆分解析线程
    thrSplitting = new ThreadSplitting(this);
    connect(thrSplitting, &ThreadSplitting::signalSplittingFinished, this, [&](bool succ){
        // splittingResult = succ;
        emit signalSplittingFinishedShare(succ);
    });
    emit signalSplittingRateShare(0); // 归零
    connect(thrSplitting, &ThreadSplitting::signalSplittingRate, this, [&](int rate){
        // qDebug() << "转发拆分进度:" << rate;
        emit signalSplittingRateShare(rate);
    });
    
    {
        loadingDlg = new QDialog(qApp->activeWindow());
        // 设置为窗口模态（锁定父窗口，但不阻塞代码逻辑）
        loadingDlg->setWindowModality(Qt::WindowModal);
        
        // 样式设置：无边框、无关闭按钮
        // loadingDlg->setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::CustomizeWindowHint);
        loadingDlg->setWindowFlags(Qt::Window | Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
        loadingDlg->setStyleSheet("background-color: white; border: 1px solid gray;");

        // 添加布局和文字
        QVBoxLayout *layout = new QVBoxLayout(loadingDlg);
        QLabel *label = new QLabel("正在处理解析任务，请稍后...", loadingDlg);
        layout->addWidget(label);
    }

    connect(thrSplitting, &ThreadSplitting::signalParserStatus, this, [&](bool true_start_false_end){
        showLoadingDlgParser(true_start_false_end);
    });
    thrSplitting->start();
}

void CommIO::showLoadingDlgParser(bool show) 
{ 
    loadingDlg->setVisible(show); 
    if (show)
    {
        loadingDlg->raise();
        loadingDlg->activateWindow();
        // 居中定位
        loadingDlg->adjustSize();
        loadingDlg->move(qApp->activeWindow()->geometry().center() - loadingDlg->rect().center());
    }
    // qApp->activeWindow()->setEnabled(!show);
}

// void CommIO::showMsgBoxParser(bool show)
// {

// }

void CommIO::reconnectSendCommandNetTLS()
{
    qDebug() << "断开信号槽";
    disconnect(this, &CommIO::signalSendCommandNetTLS, 
        scpiCliTLS, &ScpiClient::slotSendCommand);
    qDebug() << "清空信号";
#if 1
    // 从子线程的队列中移除所有发往 scpiCliTLS 的 MetaCall 事件
    QCoreApplication::removePostedEvents(scpiCliTLS, QEvent::MetaCall);
    // 强制处理当前线程事件队列中所有已排队的信号
    // 由于连接已断开，这些信号在处理时会找不到目标，从而被安全地丢弃
    // 关键：在 scpiCliTLS 所在的子线程中处理掉所有挂起事件
    QMetaObject::invokeMethod(scpiCliTLS, [=]() {
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    }, Qt::BlockingQueuedConnection); // 阻塞等待子线程清理完成
    // QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
#else
    // 从子线程的队列中移除所有发往 scpiCliTLS 的 MetaCall 事件
    QCoreApplication::removePostedEvents(scpiCliTLS, QEvent::MetaCall);
#endif
    qDebug() << "连接信号槽";
    connect(this, &CommIO::signalSendCommandNetTLS, 
        scpiCliTLS, &ScpiClient::slotSendCommand);
    qDebug() << "OK";
}

CommIO *CommIO::setup(
    const QString& ipTunableLaserSource,
    const QString& ipDataAcquisitionCard,
    const QString& serialOpticalPathEncoder,
    const QString& serialElectronicControlAttenuator)
{
    Q_ASSERT(!_inst);
    _inst = new CommIO(ipTunableLaserSource, ipDataAcquisitionCard, serialOpticalPathEncoder, serialElectronicControlAttenuator);
    return _inst;
}

/// @brief 查询所有串口设备
/// @return 
bool CommIO::sendCommandQuerySerial()
{
    QString cmds;
    cmds += "<>";     // 测量距离
    cmds += "<>";     // 空间精度
    cmds += "<>";     // 折射率
    cmds += "<>";     // 光源光功率
    // cmds += "<>";     // 测量模式

    if (!serCusCliOPE->sendCommand(cmds))
        return false;

    cmds = "";
    cmds += "<>";     // 测量距离
    cmds += "<>";     // 空间精度
    cmds += "<>";     // 折射率
    cmds += "<>";     // 光源光功率

    return serCusCliECA->sendCommand(cmds);
}

void CommIO::start(bool c, bool debug)
{
    if (!startFlag)
    {
        startFlag = true;
        curCycleCount = 0;
        curGroupCount = 0;
        curFilesFullName.clear();

        // 确定目录
        QString savePath = DC::INST()["savePath"].toVar().toString();
        _dir = QString("%1/%2")
                .arg(savePath)
                .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd-HH-mm-ss-zzz"));
        qDebug() << "确定目录: " << _dir;

        _cycleRecords.clear();
        _currentRecord = CycleRecord{};

        emit signalStart(c);
        // qDebug() << "---------------------signalStart TX";
    }
}

void CommIO::stop()
{
    startFlag = false;
    reconnectSendCommandNetTLS();
}

bool CommIO::checkComm()
{
    if (startFlag)
        return false;
    checkCommFlag = true;
    return true;
}

void CommIO::reconnect(
        const QString& tlsNetIf, const QString& tlsIpLocal,
        const QString& tlsIp, uint tlsPort, 
        const QString& opeCom, uint opeBaud,
        const QString& ecaCom, uint ecaBaud)
{
    // 将网卡配置传递给 ScpiClient，由其在每次重连前自动执行 ifconfig
    scpiCliTLS->setNetworkConfig(tlsNetIf, tlsIpLocal);
    scpiCliTLS->reconnect(QString("%1:%2").arg(tlsIp).arg(tlsPort));
    // scpiCliDAC->reconnect(QString("%1:%2").arg(dacIp).arg(dacPort));
    serCusCliOPE->close();
    serCusCliECA->close();
    serCusCliOPE->reopen(opeCom, opeBaud);
    serCusCliECA->reopen(ecaCom, ecaBaud);
}

void CommIO::exportCycleRecords()
{
    if (_cycleRecords.isEmpty() || _dir.isEmpty()) return;

    QString fileName = QString("测量记录_%1.txt")
        .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd_HH-mm-ss"));
    QString filePath = QDir(_dir).filePath(fileName);

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qWarning() << "无法创建测量记录文件:" << filePath;
        return;
    }

    QTextStream out(&file);
    out.setCodec("UTF-8");

    // 标题
    out << QString("=").repeated(80) << "\n";
    out << QString("  测量记录\n");
    out << QString("  导出时间: %1\n").arg(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));
    out << QString("  共 %1 条记录\n").arg(_cycleRecords.size());
    out << QString("=").repeated(80) << "\n\n";

    for (int i = 0; i < _cycleRecords.size(); ++i)
    {
        const auto& r = _cycleRecords[i];
        out << QString("--- 记录 #%1 ---\n").arg(i + 1);
        out << QString("  大轮次:     %1\n").arg(r.cycle);
        out << QString("  小轮次(组): %1\n").arg(r.group);
        out << QString("  开始时间:   %1\n").arg(r.startTime);
        out << QString("  结束时间:   %1\n").arg(r.endTime);
        out << QString("  OPE设置:    %1\n").arg(r.opeCmd);
        out << QString("  ECA设置:    %1\n").arg(r.ecaCmd);
        out << QString("  TLS命令:    %1\n").arg(r.tlsCmd);
        out << QString("  数据文件:   %1\n").arg(r.dataFile);
        out << QString("  状态:       %1\n").arg(r.status);
        out << "\n";
    }

    out << QString("=").repeated(80) << "\n";
    out << "END\n";

    file.close();
    qInfo() << "测量记录已导出:" << filePath << "共" << _cycleRecords.size() << "条";
}

void CommIO::clearQueryBits(quint64 bits)
{
    queryMask &= ~bits;
    queryMaskArgs.remove(bits);
    // qDebug() << "--------------1";
}


void CommIO::clearQueryBits(quint64 bits, const QVariant& arg)
{
    queryMask &= ~bits;
    queryMaskArgs.remove(bits);
    queryMaskArgs.insert(bits, arg);
    // qDebug() << "--------------1";
}

bool CommIO::checkQueryBits(quint64 bits)
{
    return (queryMask & bits) == bits;
}
// 0121
bool CommIO::checkQueryBits(quint64 bits, QVariant& arg)
{
    bool _ret = checkQueryBits(bits);
    if (_ret && queryMaskArgs.count(bits) > 0)
    {
        arg = queryMaskArgs[bits];
    }
    return _ret;
}
