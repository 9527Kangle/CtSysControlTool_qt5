#include "scpi.h"


/// @brief *IDN
class TLS_IDNHandler : public IScpiHandler
{
public:
    QString handle(CommIO* io, const ScpiCommand &cmd, ScpiError &err) override
    {
        qDebug() << cmd.parameters;
        if (cmd.isQuery) {
            err = ScpiError::InvalidCommand;
            return {};
        }

        io->queryMask |= CommIO::Q_TLS_IDN;

        err = ScpiError::NoError;
        return {};
    }
};

/// @brief :WAV:SWE:STAR
class TLS_WavSweStarHandler : public IScpiHandler
{
public:
    QString handle(CommIO* io, const ScpiCommand &cmd, ScpiError &err) override
    {
        qDebug() << cmd.parameters;
        if (cmd.isQuery || cmd.parameters.size() != 1) {
            err = ScpiError::InvalidCommand;
            return {};
        }

        if (!io->queryMaskArgs.count(CommIO::Q_TLS_START)) {
            err = ScpiError::ExecutionError;
            return {};
        }

        if (cmd.parameters[0].toFloat() != io->queryMaskArgs[CommIO::Q_TLS_START].toFloat()) {
            err = ScpiError::InvalidCommand;
            return {};
        }

        io->queryMask |= CommIO::Q_TLS_START;

        err = ScpiError::NoError;
        return {};
    }
};

/// @brief :WAV:SWE:STOP
class TLS_WavSweStopHandler : public IScpiHandler
{
public:
    QString handle(CommIO* io, const ScpiCommand &cmd, ScpiError &err) override
    {
        qDebug() << cmd.parameters;
        if (cmd.isQuery || cmd.parameters.size() != 1) {
            err = ScpiError::InvalidCommand;
            return {};
        }

        if (!io->queryMaskArgs.count(CommIO::Q_TLS_STOP)) {
            err = ScpiError::ExecutionError;
            return {};
        }

        if (cmd.parameters[0].toFloat() != io->queryMaskArgs[CommIO::Q_TLS_STOP].toFloat()) {
            err = ScpiError::InvalidCommand;
            return {};
        }

        io->queryMask |= CommIO::Q_TLS_STOP;

        err = ScpiError::NoError;
        return {};
    }
};

/// @brief :WAV:SWE:SPE
class TLS_WavSweSpeHandler : public IScpiHandler
{
public:
    QString handle(CommIO* io, const ScpiCommand &cmd, ScpiError &err) override
    {
        qDebug() << cmd.parameters;
        if (cmd.isQuery || cmd.parameters.size() != 1) {
            err = ScpiError::InvalidCommand;
            return {};
        }

        if (!io->queryMaskArgs.count(CommIO::Q_TLS_SPEED)) {
            err = ScpiError::ExecutionError;
            return {};
        }

        if (cmd.parameters[0].toFloat() != io->queryMaskArgs[CommIO::Q_TLS_SPEED].toFloat()) {
            err = ScpiError::InvalidCommand;
            return {};
        }

        io->queryMask |= CommIO::Q_TLS_SPEED;

        err = ScpiError::NoError;
        return {};
    }
};

/// @brief :POW
class TLS_PowHandler : public IScpiHandler
{
public:
    QString handle(CommIO* io, const ScpiCommand &cmd, ScpiError &err) override
    {
        qDebug() << cmd.parameters;
        if (cmd.isQuery || cmd.parameters.size() != 1) {
            err = ScpiError::InvalidCommand;
            return {};
        }

        if (!io->queryMaskArgs.count(CommIO::Q_TLS_POW)) {
            err = ScpiError::ExecutionError;
            return {};
        }

        if (cmd.parameters[0].toFloat() != io->queryMaskArgs[CommIO::Q_TLS_POW].toFloat()) {
            err = ScpiError::InvalidCommand;
            return {};
        }

        io->queryMask |= CommIO::Q_TLS_POW;

        err = ScpiError::NoError;
        return {};
    }
};

/// @brief :POW:STAT
class TLS_PowStatHandler : public IScpiHandler
{
public:
    QString handle(CommIO* io, const ScpiCommand &cmd, ScpiError &err) override
    {
        if (cmd.isQuery /*|| cmd.parameters.size() != 1*/) {
            err = ScpiError::InvalidCommand;
            return {};
        }

        if (io->queryMaskArgs.contains(CommIO::Q_TLS_PWR_START))
        {
            if (cmd.parameters[0].toInt() != io->queryMaskArgs[CommIO::Q_TLS_PWR_START].toInt()) {
                err = ScpiError::InvalidCommand;
                return {};
            }
        }
        else
        {qDebug() << "----=========";
            io->queryMaskArgs.remove(CommIO::Q_TLS_PWR_START);
            io->queryMaskArgs.insert(CommIO::Q_TLS_PWR_START, QVariant(cmd.parameters[0].toInt()));
        }

        io->queryMask |= CommIO::Q_TLS_PWR_START;

        err = ScpiError::NoError;
        return {};
    }
};

/// @brief :WAV:SWE
class TLS_WAVSEWHandler : public IScpiHandler
{
public:
    QString handle(CommIO* io, const ScpiCommand &cmd, ScpiError &err) override
    {
        if (cmd.isQuery /*|| cmd.parameters.size() != 1*/) {
            err = ScpiError::InvalidCommand;
            return {};
        }

        if (io->queryMaskArgs.contains(CommIO::Q_TLS_SWE))
        {
            if (cmd.parameters[0].toInt() != io->queryMaskArgs[CommIO::Q_TLS_SWE].toInt()) {
                err = ScpiError::InvalidCommand;
                return {};
            }
        }
        else
        {
            io->queryMaskArgs.remove(CommIO::Q_TLS_SWE);
            io->queryMaskArgs.insert(CommIO::Q_TLS_SWE, QVariant(cmd.parameters[0].toInt()));
        }

        io->queryMask |= CommIO::Q_TLS_SWE;

        err = ScpiError::NoError;
        return {};
    }
};

/// @brief WAVelength
class TLS_WaveLengthHandler : public IScpiHandler
{
public:
    QString handle(CommIO* io, const ScpiCommand &cmd, ScpiError &err) override
    {
        qDebug() << "---------------";
        // WAVelength? 查询
        if (cmd.isQuery) {
            err = ScpiError::NoError;
            // 假设当前波长 1550nm
            // return "1550 NM";
            return {};
        }

        // WAVelength <value> <unit>
        if (cmd.parameters.size() < 1) {
            err = ScpiError::ParameterError;
            return {};
        }

        // 数值
        bool ok = false;
        double value = cmd.parameters[0].toDouble(&ok);
        if (!ok) {
            err = ScpiError::ParameterError;
            return {};
        }

        // 单位（可选）
        QString unit = "M";   // 默认单位
        if (cmd.parameters.size() >= 2)
            unit = cmd.parameters[1].toUpper();

        if (!wavelengthUnits.contains(unit)) {
            err = ScpiError::ParameterError;
            return {};
        }

        double wavelengthSI = value * wavelengthUnits[unit];

        // 👉 在这里写入你的设备 / 参数
        qDebug() << "Set wavelength =" << wavelengthSI << "meter";

        err = ScpiError::NoError;
        return {};
    }
};
