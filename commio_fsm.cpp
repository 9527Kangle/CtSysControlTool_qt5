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
#include <QFileInfo>
#include <QMessageBox>
#include "dc.h"
#include "commio_xdma.h"

/// @brief 主状态机
void CommIO::fsm()
{
    static QElapsedTimer elapsedTimer;
    static qint64 _timer_record = 0;
    static qint64 _countdown = 0;
    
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

    // === 通信失败等待重连逻辑 ===
    if (startFlag && step != IDLE && step != UNINIT && !_scpiConnected)
    {
        if (!_waitingReconnect)
        {
            _waitingReconnect = true;
            _reconnectWaitTimer.restart();
            qWarning() << "SCPI通信中断，等待重连...";
        }
        
        double toleranceSec = DC::INST()["reconnect_tolerance_sec"].toVar().toDouble();
        if (toleranceSec <= 0) toleranceSec = 15.0;
        
        if (_reconnectWaitTimer.elapsed() >= static_cast<qint64>(toleranceSec * 1000))
        {
            qCritical() << QString("重连等待超过%1秒，终止测试").arg(toleranceSec);
            _waitingReconnect = false;
            _currentRecord.status = "通信中断超时";
            _currentRecord.endTime = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
            _cycleRecords.append(_currentRecord);
            exportCycleRecords();
            startFlag = false;
            step = IDLE;
            abortMsg = QString("SCPI通信中断超过%1秒").arg(toleranceSec);
            // 不 return，让下面的状态变化检测逻辑执行
        }
        else
        {
            return; // 等待中，跳过正常FSM处理
        }
    }
    else if (_waitingReconnect && _scpiConnected)
    {
        qInfo() << "SCPI通信恢复，重新开始当前组测试";
        _waitingReconnect = false;
        _currentRecord.status = "通信中断，已重试";

        // 如果正在采集或拆分中，停止采集卡
        if (step == DATAHANDLE_XFER || step == DATAHANDLE_SPLITTING)
        {
            DACCli->stop();
        }

        // 清理当前组的中间状态
        queryMask = 0;
        queryMaskArgs.clear();
        restartFlag = false;
        abortFlag = false;

        // 清空SCPI信号队列，避免残留命令干扰
        reconnectSendCommandNetTLS();

        // 回退到IDLE，保持 startFlag=true、curCycleCount 和 curGroupCount 不变
        // 下一个FSM周期会自动从 IDLE → CHECKCOMM 重新开始当前组的测试流程
        step = IDLE;
    }

    switch (step)
    {
        case UNINIT:
            step = CHECKCOMM;
            break;
        case IDLE:
            if (startFlag || checkCommFlag)
            {
                qDebug() << "下发查询, 验证通讯";
                // 下发查询IDN, 验证通讯
                clearQueryBits(Q_TLS_IDN | Q_DAC_OK | Q_OPE_INFO | Q_ECA_INFO);
                emit signalSendCommandNetTLS("*IDN?");
                if (DACCli->open())
                {
                    queryMask |= Q_DAC_OK;
                }
                serCusCliOPE->sendCommand("<INFO_?>");
                serCusCliECA->sendCommand("<INFO_?>");
                step = CHECKCOMM;
                abortMsg = "";
            }
            break;
        case CHECKCOMM:
            if (!checkCommFlag)
            {
                if (!startFlag)
                {
                    step = IDLE;
                    abortMsg = "中断流程";
                    break;
                }
            }
            if (_check_timeout_time_recorder(3000))
            {
                qCritical() << "下发查询IDN, 验证通讯 超时";
                const bool tlsTimeout = !checkQueryBits(Q_TLS_IDN);
                const bool isTestCheck = startFlag && !checkCommFlag;
                if (isTestCheck && tlsTimeout)
                {
                    auto _reconnectTlsWithNetConfig = [&]()
                    {
                        QString tlsNetIf = DC::INST()["comm_netIf_TLS"].toVar().toString();
                        QString tlsIpLocal = DC::INST()["comm_net_ipLocal_TLS"].toVar().toString();
                        QString tlsIp = DC::INST()["comm_net_ip_TLS"].toVar().toString();
                        uint tlsPort = DC::INST()["comm_net_port_TLS"].toVar().toUInt();
                        QString opeCom = DC::INST()["comm_com_OPE"].toVar().toString();
                        uint opeBaud = DC::INST()["comm_com_baut_OPE"].toVar().toUInt();
                        QString ecaCom = DC::INST()["comm_com_ECA"].toVar().toString();
                        uint ecaBaud = DC::INST()["comm_com_baut_ECA"].toVar().toUInt();

                        qWarning() << "启动阶段TLS超时，用户选择重连并重新配置网卡";
                        // 进入原有的“通信中断等待重连”机制，避免立即再次判超时
                        _scpiConnected = false;
                        _waitingReconnect = true;
                        _reconnectWaitTimer.restart();
                        reconnect(tlsNetIf, tlsIpLocal, tlsIp, tlsPort,
                                  opeCom, opeBaud, ecaCom, ecaBaud);
                        clearQueryBits(Q_TLS_IDN | Q_DAC_OK | Q_OPE_INFO | Q_ECA_INFO);
                        _reset_time_recorder();
                    };

                    if (_startupTlsCheckPending)
                    {
                        auto btn = QMessageBox::question(
                            nullptr,
                            "TLS通信超时",
                            "检测到测试开始阶段TLS通信超时。\n是否重新配置并重连TLS？",
                            QMessageBox::Yes | QMessageBox::No,
                            QMessageBox::Yes);

                        if (btn == QMessageBox::Yes)
                        {
                            // 启动阶段弹窗仅提示一次，后续走自动重连
                            _startupTlsCheckPending = false;
                            qWarning() << "启动阶段TLS超时，用户选择重连并重新配置网卡";
                            _reconnectTlsWithNetConfig();
                        }
                        else
                        {
                            qWarning() << "启动阶段TLS超时，用户取消重连，结束流程";
                            _startupTlsCheckPending = false;
                            startFlag = false;
                            step = IDLE;
                            abortMsg = "启动阶段TLS超时，用户取消重连";
                        }
                        break;
                    }

                    // 测试过程中的TLS超时：立即自动重连（无弹窗）
                    qWarning() << "测试过程TLS超时，立即自动重连";
                    _reconnectTlsWithNetConfig();
                    break;
                }

                startFlag = false;
                step = IDLE;
                abortMsg = "下发查询IDN, 验证通讯 超时";
                qDebug() << "TLS: " << (!checkQueryBits(Q_TLS_IDN) ? "x" : "ok");
                qDebug() << "DAC: " << (!checkQueryBits(Q_DAC_OK) ? "x" : "ok");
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
                
                qDebug() << "检查光源电源并设置";
                _startupTlsCheckPending = false;

                // 切换到6317模式
                // emit signalSendCommandNetTLS(":SYST:COMM:COD 0");
                // 下发光源设置项
                double _start = DC::INST()["TLS_start_nm"].toVar().toFloat();
                double _stop = DC::INST()["TLS_stop_nm"].toVar().toFloat();
                double _spe = DC::INST()["TLS_speed_nm_s"].toVar().toFloat();
                double _lightSourceOpticalPower = DC::INST()["lightSourceOpticalPower"].toVar().toFloat();
                if (!curCycleCount && !curGroupCount)
                {

                // 设置功率
                emit signalSendCommandNetTLS(QString(":POW %1")
                    .arg(_lightSourceOpticalPower));

                #if 1
                emit signalSendCommandNetTLS(QString(":WAV:SWE:STAR %1")
                    .arg(_start));
                emit signalSendCommandNetTLS(QString(":WAV:SWE:STOP %1")
                    .arg(_stop));
                emit signalSendCommandNetTLS(QString(":WAV:SWE:SPE %1")
                    .arg(_spe));
                // 模式：步进单次扫描
                emit signalSendCommandNetTLS(QString(":WAV:SWE:MOD 1"));
                // 模式：触发位置(起始)
                emit signalSendCommandNetTLS(QString(":TRIG:OUPT 2"));
                #else
                // 起始频率、终止频率、扫描速度、扫描模式(0 - 步进单向、1 - 步进单向)
                emit signalSendCommandNetTLS(QString(
                    ":WAV:SWE:STAR %1;STOP %2;SPE %3;MOD 0")
                    .arg(_start)
                    .arg(_stop)
                    .arg(_spe));
                #endif
                }
                // 查询电源状态
                clearQueryBits(Q_TLS_PWR_START);
                emit signalSendCommandNetTLS(QString(":POW:STAT?"));

                step = CHECKTLS_POWER;
            }
            break;
        case CHECKTLS_POWER:
        {
            if (!startFlag)
            {
                step = IDLE;
                abortMsg = "中断流程";
                break;
            }
            if (_check_timeout_time_recorder(12000))
            {
                qCritical() << "检查光源电源 超时";
                startFlag = false;
                abortMsg = "检查光源电源 超时";
                step = IDLE;
                break;
            }
            QVariant _var;
            if (checkQueryBits(Q_TLS_PWR_START, _var))
            {
                int _pwr = _var.toInt();
                DC::INST()["TLS_status"] = _pwr ? true : false;
                if (!_pwr)
                {
                    qInfo() << "光源电源未开启，开启预热";
                    emit signalSendCommandNetTLS(QString(":POW:STAT 1"));
                    step = SETUP_TLS;
                }
                else
                {
                    qInfo() << "光源电源已开启";
                    qDebug() << "下发设置参数至 光程编码器&衰减器";

                    // 光程编码器状态01/02 (01直通02接入)
                    clearQueryBits(S_OPE_ALL);
                    serCusCliOPE->sendCommand(getOPESet(curGroupCount));
                    // serCusCliOPE->sendCommand("<OSW_SW_01_01_01_01_01_01>");
                    // serCusCliOPE->sendCommand("<OSW_SW_02_02_02_02_02_02>");

                    // 衰减器
                    clearQueryBits(S_ECA_VOA01);
                    serCusCliECA->sendCommand(getECASet(curGroupCount));

                    _countdown = 0;
                    step = SET_SER;
                }
            }
                
        } break;
        case SETUP_TLS:
        {
            if (!startFlag)
            {
                step = IDLE;
                abortMsg = "中断流程";
                break;
            }
            qint64 _curCd = (20000U - _get_time_recorder()) / 1000U;
            if (_curCd != _countdown)
            {
                _countdown = _curCd;
                qDebug() << QString("预热倒计时 %1 S").arg(_curCd);
            }
            
            if (_check_timeout_time_recorder(20000))
            {
                qDebug() << "光源预热完成，再次检查光源电源";
                clearQueryBits(Q_TLS_PWR_START);
                emit signalSendCommandNetTLS(QString(":POW:STAT?"));
                step = CHECKTLS_POWER;
                break;
            }
        } break;
        case SET_SER:
            if (!startFlag)
            {
                step = IDLE;
                abortMsg = "中断流程";
                break;
            }
            if (_check_timeout_time_recorder(2000))
            {
                qCritical() << "下发设置参数至 光程编码器&衰减器 失败";
                startFlag = false;
                abortMsg = "下发设置参数至 光程编码器&衰减器 失败";
                step = IDLE;
                break;
            }
            if (checkQueryBits(
                S_OPE_ALL | S_ECA_VOA01))
            {
                // 初始化当前组测量记录
                _currentRecord = CycleRecord{};
                _currentRecord.cycle = curCycleCount + 1;
                _currentRecord.group = curGroupCount + 1;
                _currentRecord.startTime = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
                _currentRecord.opeCmd = getOPESet(curGroupCount);
                _currentRecord.ecaCmd = getECASet(curGroupCount);
                {
                    double _start = DC::INST()["TLS_start_nm"].toVar().toFloat();
                    double _stop = DC::INST()["TLS_stop_nm"].toVar().toFloat();
                    double _spe = DC::INST()["TLS_speed_nm_s"].toVar().toFloat();
                    _currentRecord.tlsCmd = QString("STAR:%1nm STOP:%2nm SPE:%3nm/s")
                        .arg(_start).arg(_stop).arg(_spe);
                }

                qDebug() << "让采集卡进入采集模式";

                int DAC_REFVOL = DC::INST()["DAC_REFVOL"].toVar().toInt();
                int DAC_SampleFreq = DC::INST()["DAC_SampleFreq"].toVar().toInt();
                int DAC_REFCLK = DC::INST()["DAC_REFCLK"].toVar().toInt();
                int DAC_TriggerMode = DC::INST()["DAC_TriggerMode"].toVar().toInt();

                if (DC::INST()["breakRun"].toVar().toBool())
                {
                    qWarning() << "断点处理";
                    QMessageBox::information(nullptr, 
                        "断点处理", "请使用第三方软件启动AD采集后点击OK!", 
                        QMessageBox::StandardButton::Ok);
                    qDebug() << "光源启动扫描";
                    emit signalSendCommandNetTLS(QString(":WAV:SWE 1"));

                    QMessageBox::information(nullptr, 
                        "断点处理", "第三方软件AD采集完成后点击OK!", 
                        QMessageBox::StandardButton::Ok);

                    emit signalSendCommandNetTLS(QString(":WAV:SWE 0"), 10);

                    // 记录当前未完成的组
                    if (!_currentRecord.startTime.isEmpty() && _currentRecord.endTime.isEmpty())
                    {
                        _currentRecord.endTime = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
                        _currentRecord.status = "测试中断";
                        _cycleRecords.append(_currentRecord);
                    }
                    exportCycleRecords();
                    startFlag = false;
                    abortMsg = "断点处理 结束";
                    step = IDLE;
                    break;
                }
                else
                {
                    if (!DACCli->start(static_cast<XDMAClient::RefVoltage>(DAC_REFVOL),
                                static_cast<XDMAClient::SampleFreq>(DAC_SampleFreq),
                                static_cast<XDMAClient::TriggerMode>(DAC_TriggerMode),
                                static_cast<XDMAClient::RefClock>(DAC_REFCLK)))
                    {
                        qCritical() << "让采集卡进入采集模式 失败";
                        // 记录当前未完成的组
                        if (!_currentRecord.startTime.isEmpty() && _currentRecord.endTime.isEmpty())
                        {
                            _currentRecord.endTime = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
                            _currentRecord.status = "测试中断";
                            _cycleRecords.append(_currentRecord);
                        }
                        exportCycleRecords();
                        startFlag = false;
                        abortMsg = "让采集卡进入采集模式 失败";
                        step = IDLE;
                        break;
                    }
                }

                // QThread::sleep(100);

                // Startup TLS.
                qDebug() << "光源启动扫描";
                emit signalSendCommandNetTLS(QString(":WAV:SWE 1"), 8000);
                // clearQueryBits(Q_TLS_PWR_START);
                // emit signalSendCommandNetTLS(QString(":WAV:SWE?"), 3000);
                
                // step = START_SCAN;
                // 进入数据处理
                qDebug() << "进入数据处理";
                step = DATAHANDLE_XFER;
                restartFlag = false;
                // fullFlag = false;
                abortFlag = false;
                break;
            }
            break;

        case DATAHANDLE_XFER:
            if (abortFlag)
            {
                qCritical() << "传输失败！中断";
                startFlag = false;
            }

            if (!startFlag || restartFlag)
            {
                
                // 停止扫描(立即)
                emit signalSendCommandNetTLS(QString(":WAV:SWE 0"), 1);
                QThread::sleep(1);
                // 停止采集
                DACCli->stop();
                if (!startFlag)
                {
                    // 记录当前未完成的组
                    if (!_currentRecord.startTime.isEmpty() && _currentRecord.endTime.isEmpty())
                    {
                        _currentRecord.endTime = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
                        _currentRecord.status = "测试中断";
                        _cycleRecords.append(_currentRecord);
                    }
                    exportCycleRecords();
                    step = IDLE;
                    abortMsg = "中断流程";
                }
                else
                {
                    // 记录当前组完成信息
                    _currentRecord.dataFile = curFilesFullName.isEmpty()
                        ? QString() : QFileInfo(curFilesFullName.last()).fileName();
                    _currentRecord.endTime = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
                    if (_currentRecord.status.isEmpty())
                        _currentRecord.status = "成功";
                    _cycleRecords.append(_currentRecord);

                    // 总组数
                    int numOfGroup = DC::INST()["numOfGroup"].toVar().toInt();
                    // 总轮次
                    int _cntSet = DC::INST()["numberOfCyclesOfMeasurement"].toVar().toInt();

                    qInfo() << QString("完成 %1/%2 轮 %3/%4 组")
                        .arg(curCycleCount + 1).arg(_cntSet)
                        .arg(curGroupCount + 1).arg(numOfGroup);

                    if ((curGroupCount + 1) >= numOfGroup)
                    {
                        // 一轮完成，开始拆分
                        qDebug() << "一轮完成，开始拆分";
                        step = DATAHANDLE_SPLITTING;
                        // curGroupCount = 0;

                        if (!thrSplitting->commandStart(curFilesFullName))
                        {
                            qCritical() << "拆分失败！";
                            exportCycleRecords();
                            startFlag = false;
                            step = IDLE;
                            abortMsg = "拆分失败";
                        }

                        // if (thrSplitting)
                        //     delete thrSplitting;
                        // thrSplitting = new ThreadSplitting(curFilesFullName, this);
                        // connect(thrSplitting, &ThreadSplitting::signalSplittingFinished, this, [&](bool succ){
                        //     splittingResult = succ;
                        // });
                        // emit signalSplittingRateShare(0); // 归零
                        // connect(thrSplitting, &ThreadSplitting::signalSplittingRate, this, [&](int rate){
                        //     // qDebug() << "转发拆分进度:" << rate;
                        //     emit signalSplittingRateShare(rate);
                        // });
                        // thrSplitting->start();
                        break;
                    }
                    curGroupCount ++;
                    qInfo() << "进入组间歇!";
                    step = REST_INTERVAL;
                }
                break;
            }

            break;

            
        case DATAHANDLE_SPLITTING:
            if (abortFlag)
            {
                qCritical() << "传输失败！中断";
                startFlag = false;
            }

            if (!startFlag)
            {
                // 记录当前未完成的组
                if (!_currentRecord.startTime.isEmpty() && _currentRecord.endTime.isEmpty())
                {
                    _currentRecord.endTime = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
                    _currentRecord.status = "测试中断";
                    _cycleRecords.append(_currentRecord);
                }
                exportCycleRecords();
                step = IDLE;
                abortMsg = "中断流程";
            }

            // if (thrSplitting->isFinished())
            if (!checkBusySplitParse())
            {
                curGroupCount = 0;
                qDebug() << "拆分完成";
                // delete thrSplitting;
                // thrSplitting = nullptr;
                if (!thrSplitting->checkResult())
                {
                    qCritical() << "拆分失败！";
                    exportCycleRecords();
                    startFlag = false;
                    step = IDLE;
                    abortMsg = "拆分失败";
                }
                else 
                {
                    qDebug() << "拆分成功";
                    // 总轮次
                    int _cntSet = DC::INST()["numberOfCyclesOfMeasurement"].toVar().toInt();
                    if (++curCycleCount >= _cntSet)
                    {
                        qInfo() << "已完成设置循环轮次，结束！";
                        exportCycleRecords();
                        startFlag = false;
                        step = IDLE;
                        break;
                    }
                    qInfo() << "进入组间歇!";
                    step = REST_INTERVAL;
                }
            }
            break;

        case REST_INTERVAL:
        {
            double _min = DC::INST()["cyclicMeasurementInterval_min"].toVar().toFloat();
            qint64 _ms_s64 = _min * 60.f * 1000.f;
            if (!startFlag || _check_timeout_time_recorder(_ms_s64))
            {
                if (startFlag) {
                    qDebug() << "组间歇到达: " << _min << " min";
                }
                else
                {
                    // 记录当前未完成的组
                    if (!_currentRecord.startTime.isEmpty() && _currentRecord.endTime.isEmpty())
                    {
                        _currentRecord.endTime = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
                        _currentRecord.status = "测试中断";
                        _cycleRecords.append(_currentRecord);
                    }
                    exportCycleRecords();
                    abortMsg = "中断流程";
                }
                step = IDLE;
                break;
            }
        } break;

        default:
            break;
    }

    if (_last_step != step)
    {
        _reset_time_recorder();
        if (step == IDLE)
        {
            checkCommFlag = false;
            if (!startFlag)
            {
                emit signalFsm2Idle(_last_step, abortMsg);
            }
        }

        emit signalFsmStep(step, _last_step, curCycleCount + 1, curGroupCount + 1);
    }
}

QString CommIO::StepToString(FSM_STEP step)
{
    static const QMap<FSM_STEP, QString> FsmStepStringMap = {
        {UNINIT, "未初始化"},
        {IDLE, "待机"},
        {CHECKCOMM, "通信检查"},
        {CHECKTLS_POWER, "检查光源电源"},
        // {SET_TLS, "光源设置"},
        {SETUP_TLS, "光源配置"},
        {SET_SER, "串口设备配置"},
        // {SET_NET, "TLS&DAC设置"},
        // {START_SCAN, "启动扫描"},
        {DATAHANDLE_XFER, "数据传输"},
        {DATAHANDLE_SPLITTING, "数据拆分"},
        {REST_INTERVAL, "组间歇"},
    };

    Q_ASSERT(FsmStepStringMap.contains(step));
    return FsmStepStringMap[step];
}

QString CommIO::getOPESet(int curGroup)
{
    static const QVector<QString> _sets = {
        "<OSW_SW_01_01_01_01_01_01>",
        "<OSW_SW_02_01_01_01_01_01>",
        "<OSW_SW_02_02_01_01_01_01>",
        "<OSW_SW_01_02_01_01_01_01>",
        "<OSW_SW_01_02_02_01_01_01>",
        "<OSW_SW_02_02_02_01_01_01>",
        "<OSW_SW_02_01_02_01_01_01>",
        "<OSW_SW_01_01_02_01_01_01>",
        "<OSW_SW_01_01_02_02_01_01>",
        "<OSW_SW_02_01_02_02_01_01>",
        "<OSW_SW_02_02_02_02_01_01>",
        "<OSW_SW_01_02_02_02_01_01>",
        "<OSW_SW_01_02_01_02_01_01>",
        "<OSW_SW_02_02_01_02_01_01>",
        "<OSW_SW_02_01_01_02_01_01>",
        "<OSW_SW_01_01_01_02_01_01>",
        "<OSW_SW_01_01_01_02_02_01>",
        "<OSW_SW_02_01_01_02_02_01>",
        "<OSW_SW_02_02_01_02_02_01>",
        "<OSW_SW_01_02_01_02_02_01>",
        "<OSW_SW_01_02_02_02_02_01>",
        "<OSW_SW_02_02_02_02_02_01>",
        "<OSW_SW_02_01_02_02_02_01>",
        "<OSW_SW_01_01_02_02_02_01>",
        "<OSW_SW_01_01_02_01_02_01>",
        "<OSW_SW_02_01_02_01_02_01>",
        "<OSW_SW_02_02_02_01_02_01>",
        "<OSW_SW_01_02_02_01_02_01>",
        "<OSW_SW_01_02_01_01_02_01>",
        "<OSW_SW_02_02_01_01_02_01>",
        "<OSW_SW_02_01_01_01_02_01>",
        "<OSW_SW_01_01_01_01_02_01>",
        "<OSW_SW_01_01_01_01_02_02>",
        "<OSW_SW_02_01_01_01_02_02>",
        "<OSW_SW_02_02_01_01_02_02>",
        "<OSW_SW_01_02_01_01_02_02>",
        "<OSW_SW_01_02_02_01_02_02>",
        "<OSW_SW_02_02_02_01_02_02>",
        "<OSW_SW_02_01_02_01_02_02>",
        "<OSW_SW_01_01_02_01_02_02>",
        "<OSW_SW_01_01_02_02_02_02>",
        "<OSW_SW_02_01_02_02_02_02>",
        "<OSW_SW_02_02_02_02_02_02>",
        "<OSW_SW_01_02_02_02_02_02>",
        "<OSW_SW_01_02_01_02_02_02>",
        "<OSW_SW_02_02_01_02_02_02>",
        "<OSW_SW_02_01_01_02_02_02>",
        "<OSW_SW_01_01_01_02_02_02>",
        "<OSW_SW_01_01_01_02_01_02>",
        "<OSW_SW_02_01_01_02_01_02>",
        "<OSW_SW_02_02_01_02_01_02>",
        "<OSW_SW_01_02_01_02_01_02>",
        "<OSW_SW_01_02_02_02_01_02>",
        "<OSW_SW_02_02_02_02_01_02>",
        "<OSW_SW_02_01_02_02_01_02>",
        "<OSW_SW_01_01_02_02_01_02>",
        "<OSW_SW_01_01_02_01_01_02>",
        "<OSW_SW_02_01_02_01_01_02>",
        "<OSW_SW_02_02_02_01_01_02>",
        "<OSW_SW_01_02_02_01_01_02>",
        "<OSW_SW_01_02_01_01_01_02>",
        "<OSW_SW_02_02_01_01_01_02>",
        "<OSW_SW_02_01_01_01_01_02>",
        "<OSW_SW_01_01_01_01_01_02>",
    };

    curGroup %= _sets.size();
    curGroup = _sets.size() - curGroup - 1;
    return _sets[curGroup];
}

QString CommIO::getECASet(int curGroup)
{
    static const QVector<QString> _sets = {
        "<VOA_01_ATT_00.00>",
        "<VOA_01_ATT_00.00>",
        "<VOA_01_ATT_01.24>",
        "<VOA_01_ATT_02.40>",
        "<VOA_01_ATT_00.00>",
        "<VOA_01_ATT_01.72>",
        "<VOA_01_ATT_01.88>",
        "<VOA_01_ATT_04.04>",
        "<VOA_01_ATT_02.20>",
        "<VOA_01_ATT_02.36>",
        "<VOA_01_ATT_03.52>",
        "<VOA_01_ATT_05.68>",
        "<VOA_01_ATT_03.84>",
        "<VOA_01_ATT_03.00>",
        "<VOA_01_ATT_04.16>",
        "<VOA_01_ATT_04.32>",
        "<VOA_01_ATT_02.48>",
        "<VOA_01_ATT_02.64>",
        "<VOA_01_ATT_04.80>",
        "<VOA_01_ATT_05.96>",
        "<VOA_01_ATT_02.00>",
        "<VOA_01_ATT_03.00>",
        "<VOA_01_ATT_05.44>",
        "<VOA_01_ATT_05.60>",
        "<VOA_01_ATT_03.76>",
        "<VOA_01_ATT_03.92>",
        "<VOA_01_ATT_06.08>",
        "<VOA_01_ATT_06.24>",
        "<VOA_01_ATT_04.40>",
        "<VOA_01_ATT_04.56>",
        "<VOA_01_ATT_06.72>",
        "<VOA_01_ATT_06.88>",
        "<VOA_01_ATT_05.04>",
        "<VOA_01_ATT_05.20>",
        "<VOA_01_ATT_05.36>",
        "<VOA_01_ATT_07.00>",
        "<VOA_01_ATT_05.68>",
        "<VOA_01_ATT_05.84>",
        "<VOA_01_ATT_07.00>",
        "<VOA_01_ATT_07.00>",
        "<VOA_01_ATT_06.32>",
        "<VOA_01_ATT_06.48>",
        "<VOA_01_ATT_09.00>",
        "<VOA_01_ATT_06.80>",
        "<VOA_01_ATT_06.96>",
        "<VOA_01_ATT_07.12>",
        "<VOA_01_ATT_10.00>",
        "<VOA_01_ATT_09.00>",
        "<VOA_01_ATT_07.60>",
        "<VOA_01_ATT_07.76>",
        "<VOA_01_ATT_10.00>",
        "<VOA_01_ATT_12.00>",
        "<VOA_01_ATT_08.24>",
        "<VOA_01_ATT_10.00>",
        "<VOA_01_ATT_12.00>",
        "<VOA_01_ATT_10.00>",
        "<VOA_01_ATT_08.88>",
        "<VOA_01_ATT_09.04>",
        "<VOA_01_ATT_14.00>",
        "<VOA_01_ATT_14.00>",
        "<VOA_01_ATT_09.52>",
        "<VOA_01_ATT_09.68>",
        "<VOA_01_ATT_13.00>",
        "<VOA_01_ATT_12.00>",
    };

    curGroup %= _sets.size();
    curGroup = _sets.size() - curGroup - 1;
    return _sets[curGroup];
}

QString CommIO::getFileName()
{
    Q_ASSERT(!_dir.isEmpty());
    return QDir(_dir).filePath(QString("%1-%2-%3.dat")
        .arg(curCycleCount + 1)
        .arg(getOPESet(curGroupCount))
        .arg(getECASet(curGroupCount))).remove("<").remove(">");
}


// *RST  # 复位仪器，恢复默认参数（避免之前配置干扰，可选）
// :POW:STAT 1  # 提前开启光源，准备预热稳定
// :SYST:DEL 3  # 额外等待3秒（光源功率稳定时间，可按需调整1~5秒）
// :WAV:SWE:MOD 1  # 连续单向扫描模式
// :WAV:SWE:STAR 1300  # 扫描起始波长（1300nm，可自定义）
// :WAV:SWE:STOP 1350  # 扫描终止波长（1350nm，需大于起始值）
// :WAV:SWE:SPE 60  # 扫描速度（60nm/s，范围0.1~240nm/s）
// :WAV:SWE:DEL 0.5  # 扫描前延迟0.5秒（等待外部设备就绪）
// :TRIG:OUTP 3  # 触发输出设为“步进触发”（配合采集设备同步，可选）
// :TRIG:OUTP:STEP 0.01  # 触发间隔0.01nm（确保每个波长点精准采样，可选）
// :WAV:SWE 1  # 启动单次连续扫描
// :WAV:SWE?  # 查询扫描状态（返回1=正在扫描，0=已停止，可选）
// :SYST:DEL?  # 等待扫描完成（实际时长=（1350-1300）/60≈0.83秒，可省略）
// :POW:STAT 0  # 扫描结束后关闭光源（节省功耗，可选）