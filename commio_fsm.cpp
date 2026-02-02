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
#include "dc.h"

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

                // 切换到6317模式
                emit signalSendCommandNetTLS(":SYST:COMM:COD 0");
                // 下发光源设置项
                double _start = DC::INST()["TLS_start_nm"].toVar().toFloat();
                double _stop = DC::INST()["TLS_stop_nm"].toVar().toFloat();
                double _spe = DC::INST()["TLS_speed_nm_s"].toVar().toFloat();
                double _lightSourceOpticalPower = DC::INST()["lightSourceOpticalPower"].toVar().toFloat();
                emit signalSendCommandNetTLS(QString(":WAV:SWE:STAR %1")
                    .arg(_start));
                emit signalSendCommandNetTLS(QString(":WAV:SWE:STOP %1")
                    .arg(_stop));
                emit signalSendCommandNetTLS(QString(":WAV:SWE:SPE %1")
                    .arg(_spe));
                emit signalSendCommandNetTLS(QString(":POW %1")
                    .arg(_lightSourceOpticalPower));
                // 连续单次扫描
                emit signalSendCommandNetTLS(QString(":WAV:SWE:MOD 1"));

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
                    serCusCliOPE->sendCommand(getOPESet(curCycleCount));
                    // serCusCliOPE->sendCommand("<OSW_SW_01_01_01_01_01_01>");
                    // serCusCliOPE->sendCommand("<OSW_SW_02_02_02_02_02_02>");

                    // 衰减器
                    clearQueryBits(S_ECA_VOA01);
                    serCusCliECA->sendCommand(getECASet(curCycleCount));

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
                qDebug() << "让采集卡进入采集模式";

                int DAC_REFVOL = DC::INST()["DAC_REFVOL"].toVar().toInt();
                int DAC_SampleFreq = DC::INST()["DAC_SampleFreq"].toVar().toInt();
                int DAC_REFCLK = DC::INST()["DAC_REFCLK"].toVar().toInt();
                int DAC_TriggerMode = DC::INST()["DAC_TriggerMode"].toVar().toInt();

                if (!DACCli->start(static_cast<XDMAClient::RefVoltage>(DAC_REFVOL),
                              static_cast<XDMAClient::SampleFreq>(DAC_SampleFreq),
                              static_cast<XDMAClient::TriggerMode>(DAC_TriggerMode),
                              static_cast<XDMAClient::RefClock>(DAC_REFCLK)))
                {
                    qCritical() << "让采集卡进入采集模式 失败";
                    startFlag = false;
                    abortMsg = "让采集卡进入采集模式 失败";
                    step = IDLE;
                    break;
                }
                // Ensure DAC Ready.
                QThread::msleep(1000);

                // Startup TLS.
                emit signalSendCommandNetTLS(QString(":WAV:SWE 1"));

                // 进入数据处理
                step = DATAHANDLE_XFER;
                restartFlag = false;
                fullFlag = false;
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
                // 停止采集
                DACCli->stop();
                // 停止扫描
                emit signalSendCommandNetTLS(QString(":WAV:SWE 0"));
                if (!startFlag)
                {
                    step = IDLE;
                    abortMsg = "中断流程";
                }
                else
                {
                    ++curCycleCount;
                    qInfo() << "完成轮次：" << curCycleCount;
                    int _cntSet = DC::INST()["numberOfCyclesOfMeasurement"].toVar().toInt();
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
                break;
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

        emit signalFsmStep(step, _last_step, curCycleCount + 1);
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
        {SETUP_TLS, "光源设置&预热"},
        {SET_SER, "OPE&ECA设置"},
        // {SET_NET, "TLS&DAC设置"},
        // {START, "启动采集&扫描触发"},
        {DATAHANDLE_XFER, "数据处理:传输"},
        {DATAHANDLE_SPLITTING, "数据处理:拆分"},
        {REST_INTERVAL, "组间歇"},
    };

    Q_ASSERT(FsmStepStringMap.contains(step));
    return FsmStepStringMap[step];
}

QString CommIO::getOPESet(int curCycle)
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

    curCycle %= _sets.size();
    return _sets[curCycle];
}

QString CommIO::getECASet(int curCycle)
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

    curCycle %= _sets.size();
    return _sets[curCycle];
}

QString CommIO::getFileName()
{
    Q_ASSERT(!_dir.isEmpty());
    return QDir(_dir).filePath(QString("%1_%2.dat")
        .arg(getOPESet(curCycleCount))
        .arg(getECASet(curCycleCount)));
}
