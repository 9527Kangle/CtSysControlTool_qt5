// ===============================
// SCPI Protocol Full Implementation (Qt / C++)
// 适用于 仪器控制 / 采集卡 / 麒麟 / 飞腾
// ===============================

#pragma once
#include <QObject>
#include <QString>
#include <QStringList>
#include <QMap>
#include <QByteArray>

class CommIO;

// ===============================
// SCPI Command Structure
// ===============================
struct ScpiCommand
{
    QString fullPath;            // :MEAS:VOLT:DC?
    QStringList nodes;           // [MEAS, VOLT, DC]
    QList<QString> parameters;   // 参数列表
    bool isQuery = false;         // 是否为查询命令
};

// ===============================
// SCPI Error Codes
// ===============================
enum class ScpiError
{
    NoError = 0,
    InvalidCommand = -100,
    SyntaxError = -102,
    ParameterError = -104,
    ExecutionError = -200
};

// ===============================
// SCPI Parser (支持缩写 + 多命令)
// ===============================
// ===============================
class ScpiParser
{
public:
    // 解析一整行，支持 ; 分隔的多命令
    static QList<ScpiCommand> parseLine(const QString &line);

    // 解析单条 SCPI 命令
    static ScpiCommand parseSingle(const QString &cmd);
};

// ===============================
// SCPI Command Handler Interface
// ===============================
class IScpiHandler
{
    // friend class CommIO;
public:
    virtual ~IScpiHandler() {}
    virtual QString handle(CommIO* io, const ScpiCommand &cmd, ScpiError &err) = 0;
};

// ===============================
// SCPI Core Engine
// ===============================
class ScpiEngine : public QObject
{
    Q_OBJECT
public:
    explicit ScpiEngine(CommIO* io, QObject *parent = nullptr);
    virtual ~ScpiEngine();

    void registerCommand(const QString &path, IScpiHandler *handler);

    // 处理一行（支持多命令）
    QString processLine(const QString &line);

private:
    CommIO* _io;

    QString processSingle(const ScpiCommand &cmd);

    // SCPI 缩写解析（最短唯一匹配）
    QString resolveAbbrev(const ScpiCommand &cmd) const;

    QString errorString(ScpiError err) const;

private:
    QMap<QString, IScpiHandler*> m_handlers;
};
#if 0
// ===============================
// Example: *IDN? Command
// ===============================
class IdnHandler : public IScpiHandler
{
public:
    QString handle(const ScpiCommand &cmd, ScpiError &err) override
    {
        Q_UNUSED(cmd)
        err = ScpiError::NoError;
        return "MyCompany,FT2000,SCPI,1.0";
    }
};

// ===============================
// Example: MEAS:VOLT?
// ===============================
class MeasureVoltHandler : public IScpiHandler
{
public:
    QString handle(const ScpiCommand &cmd, ScpiError &err) override
    {
        Q_UNUSED(cmd)
        err = ScpiError::NoError;
        return QString::number(3.300, 'f', 3);
    }
};

// ===============================
// Example: 自定义
// ===============================
class CustomHandler : public IScpiHandler
{
public:
    QString handle(const ScpiCommand &cmd, ScpiError &err) override
    {
        if (cmd.parameters.size() != 1) {
            err = ScpiError::ParameterError;
            return {};
        }
        int rate = cmd.parameters[0].toInt();
        // TODO
        // 
    }
};


// ===============================
// Usage Example
// ===============================
/*
ScpiEngine engine;
engine.registerCommand("*IDN", new IdnHandler);
engine.registerCommand(":MEAS:VOLT", new MeasureVoltHandler);
engine.registerCommand(":XXX:YYY", new CustomHandler);
qDebug() << engine.process("*IDN?");
qDebug() << engine.process(":MEAS:VOLT?");
*/
#endif
struct ScpiQuantity
{
    double valueSI;   // SI 单位（米）
    QString unit;     // 原始单位
};

static QMap<QString, double> wavelengthUnits = {
    {"M",  1.0},
    {"CM", 1e-2},
    {"MM", 1e-3},
    {"UM", 1e-6},
    {"NM", 1e-9},
    {"PM", 1e-12},
};
