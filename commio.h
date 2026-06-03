#ifndef COMMIO_H
#define COMMIO_H

#include <QObject>
#include <QRecursiveMutex>
#include <QTcpSocket>
#include <QSerialPort>
#include <QMap>
#include <QTimer>
#include <QElapsedTimer>
#include <QWaitCondition>
#include <QMetaType>
#include <QSharedPointer>
#include <QDialog>
#include <functional>
#include <qmutex.h>
#include <qobjectdefs.h>
#include <qwaitcondition.h>
#include "commio_xdma.h"

class QThread;
class QTcpSocket;
class ScpiEngine;
// class QSerialPort;

/// @class SCPI客户端
class ScpiClient : public QObject
{
    Q_OBJECT
public:

    explicit ScpiClient();
    ~ScpiClient();
    void reconnect(const QString& addr);
    void reconnect();
    void setNetworkConfig(const QString& netIf, const QString& localIp);
    // bool getLast(QString& resp);
    // bool getLast();
    
private:
    QThread *_thread;
    QTcpSocket *tcpSocket;
    QRecursiveMutex rmutex;
    QString newAddr;
    QString _netInterface;           // 网卡接口名（如 eth0）
    QString _localIp;                // 本地IP地址
    bool parseTlsEndpoint(QString &ip, ushort &port) const;

private slots:
    void initInThread(void);
    void onConnected();
    void onDisconnected();
    void onErrorOccurred(QAbstractSocket::SocketError err);

public slots:
    /// 网卡 ifconfig 与 TCP connectToHost 一并执行（不再由定时器自动重连）
    void recoverNetworkAndTcpReconnect(QString addr);
    void slotSendCommand(const QString& cmd, int, int msec, int readyReadMsec);

signals:
    void signalSendCmdResp(bool ok, const QString& resp);
    void signalConnStatus(bool succOrFail);
};

/// @class 串口自定义程控客户端 
class SerialCusClient : public QObject
{
    Q_OBJECT
public:
    explicit SerialCusClient(QObject *parent = nullptr);
    ~SerialCusClient();
    bool reopen(const QString& dev, quint32 baut);
    bool reopen();
    void close();
    bool sendCommand(const QString& cmd);

    static QMap<QString,QString> listAllPorts();

private:
    // QThread *_thread;
    QSerialPort *port;
    QByteArray dataBuffer;

signals:
    void signalCommandQueue(const QString& cmd);

private slots:
    void initInThread(void);
    void slotReadyRead();
    void slotError(const QSerialPort::SerialPortError& err);
};

class CommIO;
class ThreadSplitting : public QThread
{
    friend class CommIO;
    Q_OBJECT
public:
    ThreadSplitting(CommIO *commio);
    ~ThreadSplitting();
    
private:
    QStringList _curFilesFullName;
    CommIO *_commio;
    QMutex mtx;
    QWaitCondition wc;
    bool runningFlag{false};
    bool ifSplit{false};
    bool ifParser{false};
    bool splittingResult{false};
    bool commandStart(QStringList curFilesFullName, bool ifSplit = true, bool ifParser = false);
    bool checkResult() { return splittingResult; };

protected:
    void run() override;
signals:
    void signalSplittingRate(int rate);
    void signalSplittingFinished(bool succ);
    void signalParserStatus(bool true_start_false_end);
};


struct CycleRecord {
    int cycle{0};            // 大轮次号
    int group{0};            // 小轮次号
    QString startTime;       // 开始时间
    QString endTime;         // 结束时间
    QString opeCmd;          // OPE下发命令
    QString ecaCmd;          // ECA下发命令
    QString tlsCmd;          // TLS命令摘要
    QString dataFile;        // 数据文件名
    QString status;          // 状态
};

class TLS_IDNHandler;
// class DAC_IDNHandler;
class TLS_WavSweStarHandler;
class TLS_WavSweStopHandler;
class TLS_WavSweSpeHandler;
class TLS_PowStatHandler;
class TLS_PowHandler;
class TLS_WAVSEWHandler;
class CommIO : public QObject
{
    friend class ThreadSplitting;
    friend class TLS_IDNHandler;
    // friend class DAC_IDNHandler;
    friend class TLS_WavSweStarHandler;
    friend class TLS_WavSweStopHandler;
    friend class TLS_WavSweSpeHandler;
    friend class TLS_PowStatHandler;
    friend class TLS_PowHandler;
    friend class TLS_WAVSEWHandler;
    Q_OBJECT
public:

    /// @brief FSM步骤
    enum FSM_STEP : int 
    {
        UNINIT,
        WAIT_RECONNECT,         ///< 等待重连
        REST_INTERVAL,          ///< 组间歇
        IDLE,
        CHECKCOMM,              ///< 通信检查
        CHECKTLS_POWER,         ///< 检查光源电源
        SETUP_TLS,              ///< 光源设置并上电
        SET_SER,                ///< 下发串口设置
        // START_SCAN,             ///< 启动扫描
        DATAHANDLE_XFER,        ///< 数据处理:传输
        DATAHANDLE_SPLITTING,   ///< 数据处理:拆分
        MAX,
    };
    /// @brief Step转字符串
    static QString StepToString(FSM_STEP step);

    enum SetQueryMaskBits : int
    {
        Q_TLS_IDN = 1 << 0,
        Q_DAC_OK = 1 << 1,
        Q_OPE_INFO = 1 << 2,
        Q_ECA_INFO = 1 << 3,
        Q_TLS_START = 1 << 4,
        Q_TLS_STOP = 1 << 5,
        Q_TLS_SPEED = 1 << 6,
        Q_TLS_POW = 1 << 7,     
        // S_DAC_SAMPLINGRATE = 1 << 7,
        // S_DAC_REFVOL = 1 << 8,
        // S_DAC_TERMFREQ = 1 << 9,
        S_TLS_SWEEP_TRIGGER = 1 << 10,
        S_OPE_ALL = 1 << 11,
        Q_OPE_ALL = 1 << 12,
        S_OPE_SAVEALL = 1 << 13,
        Q_TLS_PWR_START = 1 << 14,
        S_ECA_VOA01 = 1 << 15,
        Q_TLS_SWE = 1 << 16,
    };

    /// 绘图用解析结果（已降采样，keys 为波长 nm）
    struct DataParserResultDirect
    {
        QVector<int> sourcePointCounts;       ///< 各通道原始点数（降采样前）
        QVector<QString> splitPaths;          ///< 各通道 .split 文件，供缩放时重采样
        double startNm{0};
        double stopNm{0};
        QVector<QVector<double>> keys;        ///< 全谱概览（min-max 包络）
        QVector<QVector<double>> values;
    };
    using DataParserResultDirectPtr = QSharedPointer<DataParserResultDirect>;

    static constexpr int kPlotMaxDisplayPoints = 32768;

    // enum COMM_DEV : int
    // {
    //     NET_TLS,            ///< 可调谐光源
    //     NET_DAC,            ///< 数据采集卡
    //     SERIAL_OPE,         ///< 光程编码器
    //     SERIAL_ECA,         ///< 电控衰减器
    // };

    static CommIO *setup(
        const QString& ipTunableLaserSource,
        const QString& ipDataAcquisitionCard,
        const QString& serialOpticalPathEncoder,
        const QString& serialElectronicControlAttenuator
    );

    static CommIO *INST() { return _inst; }

    void testSend()
    {
        // QString rcv = scpiCliTLS->sendCommand("*IDN?");
        emit signalSendCommandNetTLS("WAVelength?");
    };

    void start(bool c, bool debug = false);
    void stop();
    bool checkComm();
    void reconnect(
        const QString& tlsNetIf, const QString& tlsIpLocal,
        const QString& tlsIp, uint tlsPort,
        /*const QString& dacIp, uint dacPort,*/
        const QString& opeCom, uint opeBaud,
        const QString& ecaCom, uint ecaBaud
    );
    QString getFileName();

    static double voltageToDBm(double voltage, double responsivity = 0.85, double ampGain = 10000.0);
    /// 按可见波长区间从 .split 重采样（缩放后调用，最多 kPlotMaxDisplayPoints 点）
    static bool reparseChannelPlotRange(const DataParserResultDirectPtr &result, int channel,
                                        double viewStartNm, double viewStopNm,
                                        QVector<double> &keys, QVector<double> &values);
    ScpiClient *getScpiClient() { return scpiCliTLS; }
    XDMAClient *getXDMAClient() { return DACCli; };
    
    bool commandStartSplitParse(QStringList curFilesFullName, bool ifSplit = true, bool ifParser = false);
    bool checkBusySplitParse();
    QDialog *loadingDlgGet() { return loadingDlg; }
    void showLoadingDlgParser(bool show);
    void exportCycleRecords();           // 导出测量记录CSV

private:
    
    static CommIO *_inst;
    FSM_STEP step{UNINIT};
    bool startFlag{false};
    // bool fullFlag{false};
    bool checkCommFlag{false};
    bool restartFlag{false};
    QString abortMsg;
    QString _dir;
    int curCycleCount{0};
    int curGroupCount{0};
    QStringList curFilesFullName;   ///< 本轮各组采集完成的 .dat（每轮拆分后清空）
    bool abortFlag{false};
    quint64 queryMask{0};
    bool _scpiConnected{false};          // SCPI连接状态
    QElapsedTimer _reconnectWaitTimer;       // 重连等待总计时
    QElapsedTimer _reconnectRecoveryTimer;   // 距上次网卡+TCP恢复的间隔
    static constexpr qint64 kReconnectRecoveryIntervalMs = 8000;
    void enterWaitReconnect(const QString &reason);
    void triggerTlsNetworkRecover();
    void resumeTestAfterReconnect();
    qint64 reconnectToleranceMs() const;
    QMap<int, QVariant> queryMaskArgs;
    ThreadSplitting *thrSplitting{nullptr};
    // bool splittingResult{false};
    QList<CycleRecord> _cycleRecords;    // 测量记录列表
    CycleRecord _currentRecord;          // 当前正在记录的组

    /// @brief 构造
    /// @param ipTunableLaserSource ip 可调谐光源
    /// @param ipDataAcquisitionCard ip 数据采集卡
    /// @param serialOpticalPathEncoder 串口 光程编码器
    /// @param serialElectronicControlAttenuator 串口 电控衰减器
    explicit CommIO(
        const QString& ipTunableLaserSource,
        const QString& ipDataAcquisitionCard,
        const QString& serialOpticalPathEncoder,
        const QString& serialElectronicControlAttenuator
    );
    CommIO(const CommIO&) = delete;
    CommIO(CommIO&&) = delete;

    ScpiClient *scpiCliTLS;
    // ScpiClient *scpiCliDAC;
    SerialCusClient *serCusCliOPE;
    SerialCusClient *serCusCliECA;
    ScpiEngine *engineTLS;
    // ScpiEngine *engineDAC;
    XDMAClient *DACCli;

    bool sendCommandQuerySerial();

    void clearQueryBits(quint64 bits);
    void clearQueryBits(quint64 bits, const QVariant& arg);
    bool checkQueryBits(quint64 bits);
    // 0121
    bool checkQueryBits(quint64 bits, QVariant& arg);

    void reconnectSendCommandNetTLS();

    static QString getOPESet(int curCycle);
    static QString getECASet(int curCycle);

    void dataParser(QVector<QString> splits);
    QDialog *loadingDlg{nullptr};
    // void showMsgBoxParser(bool show);

private slots:
    void fsm();

signals:
    void signalSendCommandNetTLS(const QString& cmd, 
        int delayMs = 1500, int msec = 1000, int readyReadMsec = 1000);
    // void signalSendCommandNetDAC(const QString& cmd, int msec = 1000, int readyReadMsec = 3000);
    /// @brief 通信检查进度
    /// @param maskBits 参见Q_TLS_IDN | Q_DAC_IDN | Q_OPE_INFO | Q_ECA_INFO
    /// @param timeout 是否超时
    void signalCheckCommRate(quint64 maskBits, bool end);
    /// @brief 流程结束信号
    /// @param lastStep 
    void signalFsm2Idle(FSM_STEP lastStep, const QString& errMsg);
    /// @brief 流程开始
    /// @param clear 是否清楚
    void signalStart(bool clear);
    /// @brief 状态机Step事件
    /// @param newStep 新Step
    /// @param oldStep 上一个Step
    /// @param curCycle 当前轮次
    void signalFsmStep(FSM_STEP newStep, FSM_STEP oldStep, quint64 curCycle, quint64 curGroup);

    void signalDataParser(DataParserResultDirectPtr result);

    /// @brief 拆分进度转发
    /// @param rate 拆分进度0-100
    void signalSplittingRateShare(int rate);

    void signalSplittingFinishedShare(bool succ);
};

Q_DECLARE_METATYPE(CommIO::DataParserResultDirectPtr)

#endif // COMMIO_H
