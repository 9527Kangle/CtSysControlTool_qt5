#include "commio.h"
// #include <qassert.h>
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
#include "./commio_handler_tls.hpp"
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
}

void ScpiClient::reconnect()
{
    QMutexLocker locker(&rmutex);
    // tcpSocket->disconnect();
    // if (tcpSocket->state() == QAbstractSocket::ConnectedState)
    addrChangedFlag = true;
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
}

void ScpiClient::checkConnection()
{
    QMutexLocker locker(&rmutex);
    switch (tcpSocket->state())
    {
        case QAbstractSocket::UnconnectedState:
            if (addrChangedFlag)
            {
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
                
                qDebug() << "准备连接 " << ipStr << ":" << port;
                tcpSocket->connectToHost(QHostAddress(ipStr), port);
            }
            break;
        case QAbstractSocket::ConnectingState:
        case QAbstractSocket::ConnectedState:
            if (addrChangedFlag)
            {
                qDebug() << "断开中";
                tcpSocket->disconnectFromHost();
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
}

void ScpiClient::onDisconnected()
{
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
    if (_ok) { \
        _s = QString("%1 %2").arg(cmd.split(' ')[0].remove('?').replace('*', "")).arg(_s); \
    } \
    emit signalSendCmdResp(_ok, _s); \
    if (_ok) { \
        QThread::msleep(50); /*延时确保对端处理完成*/ \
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

    if (delayMs > 0)
        QThread::msleep(delayMs);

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

    // 如果命令是查询 (*IDN?), 则等待响应
    if (cmd.endsWith('?'))
    {
        QThread::msleep(500);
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
    qDebug() << "Serial RCV:" << data;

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
    // qDebug() << engineTLS->processLine("IDN 123");
    // qDebug() << engineTLS->processLine("WAVelength 5 PM");
    // scpiDac = new ScpiClient();

    // engineDAC->registerCommand(":IDN", new DAC_IDNHandler);

    // scpiCliTLS->reconnect("127.0.0.1:9001");
    // scpiCliDAC->reconnect("127.0.0.1:9002");

    connect(scpiCliTLS, &ScpiClient::signalSendCmdResp, this, [&](bool ok, const QString& resp){
        qDebug() << "TLS发送结果: " << ok << " " << resp;
        if (!ok)
            return ;
        engineTLS->processLine(QString(resp).remove('\"'));
    });

    // connect(scpiCliDAC, &ScpiClient::signalSendCmdResp, this, [&](bool ok, const QString& resp){
    //     qDebug() << "DAC发送结果: " << ok << " " << resp;
    //     if (!ok)
    //         return ;
    //     engineDAC->processLine(QString(resp).remove('\"'));
    // });

    connect(this, &CommIO::signalSendCommandNetTLS, scpiCliTLS, &ScpiClient::slotSendCommand);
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
            // { "OSW_SW_(01|02)_(01|02)_(01|02)_(01|02)_(01|02)_(01|02)_OK", 
            //     [&](QStringList _list){
            //         queryMask |= S_OPE_ALL;
            //     } 
            // },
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

    // 到达单轮次采集长度
    connect(DACCli, &XDMAClient::signalAcquisitionSizeFull, this, [&](quint64 totalMb)
    {
        if (!startFlag || (step != DATAHANDLE_XFER && step != DATAHANDLE_SPLITTING))
            return ;

        fullFlag = true;
    });

    // 单轮拆分完成
    connect(DACCli, &XDMAClient::signalSplittingComplete, this, [&]()
    {
        if (!startFlag || (step != DATAHANDLE_XFER && step != DATAHANDLE_SPLITTING))
            return ;

        restartFlag = true;
    });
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

void CommIO::start()
{
    if (!startFlag)
    {
        startFlag = true;
        curCycleCount = 0;
    }
}

void CommIO::stop()
{
    startFlag = false;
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
    // 格式: ifconfig eth0 192.168.1.100 netmask 255.255.255.0 up
    QString cmd = QString("ifconfig %1 %2 netmask %3 up")
                .arg(tlsNetIf).arg(tlsIpLocal).arg("255.255.255.0");
    qWarning() << "###命令:" << cmd;
    QProcess::execute(cmd);

    scpiCliTLS->reconnect(QString("%1:%2").arg(tlsIp).arg(tlsPort));
    // scpiCliDAC->reconnect(QString("%1:%2").arg(dacIp).arg(dacPort));
    serCusCliOPE->close();
    serCusCliECA->close();
    serCusCliOPE->reopen(opeCom, opeBaud);
    serCusCliECA->reopen(ecaCom, ecaBaud);
}

void CommIO::clearQueryBits(quint64 bits)
{
    queryMask &= ~bits;
}


void CommIO::clearQueryBits(quint64 bits, const QVariant& arg)
{
    queryMask &= ~bits;
    queryMaskArgs.remove(bits);
    queryMaskArgs.insert(bits, arg);
}

bool CommIO::checkQueryBits(quint64 bits)
{
    return (queryMask & bits) == bits;
}

/// @brief 主状态机
void CommIO::fsm()
{
    QSettings settings;

    static QElapsedTimer elapsedTimer;
    static qint64 _timer_record = 0;
    
    auto _reset_time_recorder = [&]()
    {
        _timer_record = elapsedTimer.elapsed();
    };

    auto _get_time_recorder = [&]()->qint64
    {
        return elapsedTimer.elapsed() - _timer_record;
    };

    auto _check_timeout_time_recorder = [&](qint64 diffMs = 5000)->bool
    {
        return (elapsedTimer.elapsed() - _timer_record) >= diffMs;
    };
    
    FSM_STEP _last_step = step;
    switch (step)
    {
        case UNINIT:
            step = CHECKCOMM;
            break;
        case IDLE:
            if (startFlag || checkCommFlag)
            {
                qDebug() << "下发查询IDN, 验证通讯";
                // 切换到6317模式
                emit signalSendCommandNetTLS(":SYST:COMM:COD 0");
                // emit signalSendCommandNetDAC(":SYST:COMM:COD 0");
                // 下发查询IDN, 验证通讯
                clearQueryBits(Q_TLS_IDN | Q_DAC_OK | Q_OPE_INFO | Q_ECA_INFO);
                emit signalSendCommandNetTLS("*IDN?");
                if (DACCli->open())
                {
                    queryMask |= Q_DAC_OK;
                }
                // emit signalSendCommandNetDAC("*IDN?");
                serCusCliOPE->sendCommand("<INFO_?>");
                serCusCliECA->sendCommand("<INFO_?>");
                step = CHECKCOMM;
                _reset_time_recorder();
            }
            break;
        case CHECKCOMM:
            if (!checkCommFlag)
            {
                if (!startFlag)
                {
                    step = IDLE;
                    break;
                }
            }
            if (_check_timeout_time_recorder(6000))
            {
                qCritical() << "下发查询IDN, 验证通讯 超时";
                startFlag = false;
                step = IDLE;
                qDebug() << "TLS: " << (!checkQueryBits(Q_TLS_IDN) ? "x" : "ok");
                // qDebug() << "DAC: " << (!checkQueryBits(Q_DAC_IDN) ? "x" : "ok");
                qDebug() << "OPE: " << (!checkQueryBits(Q_OPE_INFO) ? "x" : "ok");
                qDebug() << "ECA: " << (!checkQueryBits(Q_ECA_INFO) ? "x" : "ok");
                if (checkCommFlag)
                {
                    checkCommFlag = false;
                    emit signalCheckCommRate(
                        queryMask & (Q_TLS_IDN | Q_DAC_OK | Q_OPE_INFO | Q_ECA_INFO), true);
                }
                break;
            }
            if (checkCommFlag)
            {
                emit signalCheckCommRate(
                            queryMask & (Q_TLS_IDN | Q_DAC_OK | Q_OPE_INFO | Q_ECA_INFO), false);
            }
            if (checkQueryBits(Q_TLS_IDN | Q_DAC_OK | Q_OPE_INFO | Q_ECA_INFO))
            {
                if (checkCommFlag)
                {
                    checkCommFlag = false;
                    step = IDLE;
                    emit signalCheckCommRate(
                            queryMask & (Q_TLS_IDN | Q_DAC_OK | Q_OPE_INFO | Q_ECA_INFO), true);
                    break;
                }
                
                qDebug() << "下发设置参数to ser";
                // 光程编码器状态01/02 待确认(01直通02接入)
                clearQueryBits(S_OPE_ALL);
                serCusCliOPE->sendCommand("<OSW_SW_01_01_01_01_01_01>");
                // serCusCliOPE->sendCommand("<OSW_SW_02_02_02_02_02_02>");

                // TODO 衰减器
                // 暂时啥都不做

                step = SET_SER;
                _reset_time_recorder();
            }
            break;
        case SET_SER:
            if (!startFlag)
            {
                step = IDLE;
                break;
            }
            if (_check_timeout_time_recorder(3000))
            {
                qCritical() << "下发设置参数to ser 超时";
                startFlag = false;
                step = IDLE;
                break;
            }
            if (checkQueryBits(
                S_OPE_ALL
                /**TODO | */))
            {
                qDebug() << "下发设置参数to net";
                // 下发设置参数:起始频率(波长)nm, 结束频率(波长)nm, 扫描速度nm/s
                // clearQueryBits(Q_TLS_START | Q_TLS_STOP | Q_TLS_SPEED);
                double _start = settings.value("TLS_start_nm").toDouble();
                double _stop = settings.value("TLS_stop_nm").toDouble();
                double _spe = settings.value("TLS_speed_nm_s").toDouble();
                double _lightSourceOpticalPower = settings.value("lightSourceOpticalPower").toDouble();
                clearQueryBits(Q_TLS_START, _start);
                clearQueryBits(Q_TLS_STOP, _stop);
                clearQueryBits(Q_TLS_SPEED, _spe);
                clearQueryBits(Q_TLS_POW, _lightSourceOpticalPower);
                qDebug() << "---- " << _start << " " << _stop;
                emit signalSendCommandNetTLS(QString(":WAV:SWE:STAR %1")
                    .arg(_start));
                emit signalSendCommandNetTLS(QString(":WAV:SWE:STOP %1")
                    .arg(_stop));
                emit signalSendCommandNetTLS(QString(":WAV:SWE:SPE %1")
                    .arg(_spe));
                emit signalSendCommandNetTLS(QString(":POW %1")
                    .arg(_lightSourceOpticalPower));

                // 下发查询
                emit signalSendCommandNetTLS(QString(":WAV:SWE:STAR?"));
                emit signalSendCommandNetTLS(QString(":WAV:SWE:STOP?"));
                emit signalSendCommandNetTLS(QString(":WAV:SWE:SPE?"));
                emit signalSendCommandNetTLS(QString(":POW?"));
                
#if 0 // DAC 这里不做设置， 在启动时设置    
                // // 下发设置参数:采样率MSps, 参考电压Volts, 参考时钟
                // clearQueryBits(S_DAC_SAMPLINGRATE | S_DAC_REFVOL | S_DAC_TERMFREQ);
                // emit signalSendCommandNetDAC(QString(":WAVelength:SWEep:STARt %1 NM")
                //     .arg(settings.value("TLS_start_nm").toUInt()));
                // emit signalSendCommandNetDAC(QString(":WAVelength:SWEep:STOP %1 NM")
                //     .arg(settings.value("TLS_stop_nm").toUInt()));
                // emit signalSendCommandNetDAC(QString(":WAVelength:SWEep:SPEed %1 NM/S")
                //     .arg(settings.value("TLS_speed_nm_s").toUInt()));
#endif

                step = SET_NET;
                _reset_time_recorder();
            }
            break;

        case SET_NET:
            if (!startFlag)
            {
                step = IDLE;
                break;
            }
            // 12S
            if (_check_timeout_time_recorder(20000))
            {
                qCritical() << "下发设置参数to net 超时";
                qCritical() << "Q_TLS_START: " << checkQueryBits(Q_TLS_START);
                qCritical() << "Q_TLS_STOP: " << checkQueryBits(Q_TLS_STOP);
                qCritical() << "Q_TLS_SPEED: " << checkQueryBits(Q_TLS_SPEED);
                qCritical() << "Q_TLS_POW: " << checkQueryBits(Q_TLS_POW);
                startFlag = false;
                step = IDLE;
                break;
            }

            if (checkQueryBits(Q_TLS_START | Q_TLS_STOP | Q_TLS_SPEED | Q_TLS_POW
                /** | S_DAC_SAMPLINGRATE | S_DAC_REFVOL | S_DAC_TERMFREQ */))
            {
                qDebug() << "让采集卡进入采集模式";
                QSettings settings;
                int DAC_REFVOL = settings.value("DAC_REFVOL").toInt();
                int DAC_SampleFreq = settings.value("DAC_SampleFreq").toInt();
                int DAC_REFCLK = settings.value("DAC_REFCLK").toInt();
                int DAC_TriggerMode = settings.value("DAC_TriggerMode").toInt();

                if (!DACCli->start(static_cast<XDMAClient::RefVoltage>(DAC_REFVOL),
                              static_cast<XDMAClient::SampleFreq>(DAC_SampleFreq),
                              static_cast<XDMAClient::TriggerMode>(DAC_TriggerMode),
                              static_cast<XDMAClient::RefClock>(DAC_REFCLK)))
                {
                    qCritical() << "让采集卡进入采集模式 失败";
                    startFlag = false;
                    step = IDLE;
                    break;
                }
                // Ensure DAC Ready.
                QThread::msleep(1000);

                qDebug() << "下发命令让光源进行扫描触发";
                clearQueryBits(Q_TLS_PWR_START, 1);
                emit signalSendCommandNetTLS(QString(":POW:STAT 1"));
                emit signalSendCommandNetTLS(QString(":POW:STAT?"));

                step = START;
                _reset_time_recorder();
            }
            break;

        case START:
            if (!startFlag)
            {
                step = IDLE;
                break;
            }
            // 5S
            if (_check_timeout_time_recorder(5000))
            {
                qCritical() << "下发命令让光源进行扫描触发 超时";
                startFlag = false;
                step = IDLE;
                break;
            }

            if (checkQueryBits(Q_TLS_PWR_START
                /**TODO | xxx */))
            {
//                qDebug() << "让采集卡进入采集模式";
//                QSettings settings;
//                int DAC_REFVOL = settings.value("DAC_REFVOL").toInt();
//                int DAC_SampleFreq = settings.value("DAC_SampleFreq").toInt();
//                int DAC_REFCLK = settings.value("DAC_REFCLK").toInt();
//                int DAC_TriggerMode = settings.value("DAC_TriggerMode").toInt();

//                if (!DACCli->start(static_cast<XDMAClient::RefVoltage>(DAC_REFVOL),
//                              static_cast<XDMAClient::SampleFreq>(DAC_SampleFreq),
//                              static_cast<XDMAClient::TriggerMode>(DAC_TriggerMode),
//                              static_cast<XDMAClient::RefClock>(DAC_REFCLK)))
//                {
//                    qCritical() << "让采集卡进入采集模式 失败";
//                    startFlag = false;
//                    step = IDLE;
//                    break;
//                }
                
                // 进入数据处理
                step = DATAHANDLE_XFER;
                restartFlag = false;
                fullFlag = false;
                _reset_time_recorder();
            }
            break;

        case DATAHANDLE_XFER:
        case DATAHANDLE_SPLITTING:
            if (DATAHANDLE_XFER == step)
            {
                // 采集满
                if (fullFlag)
                {
                    step = DATAHANDLE_SPLITTING;
                    qInfo() << "开始拆分..";
                }
            }

            if (!startFlag || restartFlag)
            {
                // 停止扫描
                emit signalSendCommandNetTLS(QString(":WAVelength:SWEep 0"));
                // 停止采集
                DACCli->stop();
                if (!startFlag)
                    step = IDLE;
                else
                {
                    ++curCycleCount;
                    qInfo() << "完成轮次：" << curCycleCount;
                    QSettings settings;
                    int _cntSet = settings.value("numberOfCyclesOfMeasurement").toInt();
                    // 循环，判断次数
                    if (curCycleCount >= _cntSet)
                    {
                        qInfo() << "已到达设置循环轮次，结束！";
                        startFlag = false;
                        step = IDLE;
                    }
                    else
                    {
                        qInfo() << "进入组间歇!";
                        step = REST_INTERVAL;
                    }
                }
                _reset_time_recorder();
                break;
            }

            break;

        case REST_INTERVAL:
        {
            QSettings settings;
            double _min = settings.value("cyclicMeasurementInterval_min").toDouble();
            qint64 _ms_s64 = _min * 60.f * 1000.f;
            if (!startFlag || _check_timeout_time_recorder(_ms_s64))
            {
                if (startFlag) {
                    qDebug() << "组间歇到达: " << _min << " min";
                }
                step = IDLE;
                _reset_time_recorder();
                break;
            }
        } break;

        default:
            break;
    }

    if (_last_step != step)
    {
        if (step == IDLE && !startFlag)
        {
            emit signalFsm2Idle(_last_step);
        }

        emit signalFsmStep(step, _last_step, curCycleCount + 1);
    }
}

QString CommIO::StepToString(FSM_STEP step)
{
    static const QMap<FSM_STEP, QString> FsmStepStringMap = {
        {UNINIT, "未初始化"},
        {IDLE, "待机"},
        {CHECKCOMM, "通信检查"},
        {SET_SER, "OPE&ECA设置"},
        {SET_NET, "TLS&DAC设置"},
        {START, "启动采集&扫描触发"},
        {DATAHANDLE_XFER, "数据处理:传输"},
        {DATAHANDLE_SPLITTING, "数据处理:拆分"},
        {REST_INTERVAL, "组间歇"},
    };

    Q_ASSERT(FsmStepStringMap.contains(step));
    return FsmStepStringMap[step];
}
