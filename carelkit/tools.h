#include <QCoreApplication>
#include <QNetworkInterface>
#include <QNetworkAddressEntry>
#include <QDebug>

class Tools
{
public:
    static QString NetGetIpv4Addr(const QString &interfaceName);
};

