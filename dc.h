#pragma once

#include <QObject>
#include <QSettings>

class DC;

class DCProxy
{
private:
    QString key;
    DC *parent;
public:
    DCProxy(const QString& k, DC *par) : key(k), parent(par) {}
    DCProxy& operator=(const QVariant& var);
    QVariant toVar();
};

class DC : public QObject
{
    Q_OBJECT
    friend class DCProxy;
public:
    static DC& INST();
    void resetAllThenReboot();
    DCProxy operator[](const QString& key);
    void sync();
private:
    DC();
    DC(const DC&) = delete;
    DC(DC&&) = delete;
    static DC* _inst;
    void setDefault(bool force = false);
    void setValue(const QString& key, const QVariant& var);

signals:
    void signalValueChanged(const QString& key, const QVariant& var);
};
