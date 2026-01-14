#include "scpi.h"
#include <QDebug>
// ===============================
// SCPI Parser (支持缩写 + 多命令)
// ===============================
// ===============================

QList<ScpiCommand> ScpiParser::parseLine(const QString &line)
{
    QList<ScpiCommand> cmds;
    QStringList parts = line.split(';', Qt::SkipEmptyParts);
    for (const QString &p : parts)
        cmds << parseSingle(p.trimmed());
    return cmds;
}

ScpiCommand ScpiParser::parseSingle(const QString &cmd)
{
    ScpiCommand scpi;
    QString input = cmd.trimmed();

    scpi.isQuery = input.endsWith('?');
    if (scpi.isQuery)
        input.chop(1);

    QStringList parts = input.split(' ', Qt::SkipEmptyParts);
    QString path = parts.first();

    if (parts.size() > 1)
        scpi.parameters = parts.mid(1);

    scpi.fullPath = path;
    QString cleanPath = path;
    if (cleanPath.startsWith(':'))
        cleanPath.remove(0, 1);

    scpi.nodes = cleanPath.split(':', Qt::SkipEmptyParts);
    return scpi;
}

ScpiEngine::ScpiEngine(CommIO* io, QObject *parent)
    : QObject(parent), _io(io) {}

ScpiEngine::~ScpiEngine()
{
    qDebug() << __func__;
}

void ScpiEngine::registerCommand(const QString &path, IScpiHandler *handler)
{
    m_handlers[path.toUpper()] = handler;
}

// 处理一行（支持多命令）
QString ScpiEngine::processLine(const QString &line)
{
    QStringList responses;
    auto cmds = ScpiParser::parseLine(line);
    for (const auto &cmd : cmds) {
        QString r = processSingle(cmd);
        if (!r.isEmpty())
            responses << r;
    }
    return responses.join(";");
}

QString ScpiEngine::processSingle(const ScpiCommand &cmd)
{
    ScpiError err = ScpiError::NoError;
    QString key = resolveAbbrev(cmd);
    qDebug() << "+++1" << key;
    if (!m_handlers.contains(key))
        return errorString(ScpiError::InvalidCommand);
    
    qDebug() << "+++2";
    QString resp = m_handlers[key]->handle(_io, cmd, err);
    if (err != ScpiError::NoError)
        return errorString(err);
    return resp;
}

// SCPI 缩写解析（最短唯一匹配）
QString ScpiEngine::resolveAbbrev(const ScpiCommand &cmd) const
{
    QStringList nodes;
    for (const QString &n : cmd.nodes)
        nodes << n.toUpper();

    QString resolved;
    for (int i = 0; i < nodes.size(); ++i) {
        QString prefix = nodes.mid(0, i + 1).join(":");
        QString match;
        for (const QString &k : m_handlers.keys()) {
            QString clean = k;
            if (clean.startsWith(':'))
                clean.remove(0, 1);
            if (clean.startsWith(prefix)) {
                match = clean.section(':', i, i);
                break;
            }
        }
        resolved += ":" + match;
    }
    return resolved.toUpper();
}

QString ScpiEngine::errorString(ScpiError err) const
{
    switch (err) {
    case ScpiError::InvalidCommand:
        return "-100,\"Command error\"";
    case ScpiError::SyntaxError:
        return "-102,\"Syntax error\"";
    case ScpiError::ParameterError:
        return "-104,\"Data type error\"";
    case ScpiError::ExecutionError:
        return "-200,\"Execution error\"";
    default:
        return "0,\"No error\"";
    }
}

