#include "tools.h"

QString Tools::NetGetIpv4Addr(const QString &interfaceName)
{
    // 1. 根据名称获取指定的网络接口
    QNetworkInterface interface = QNetworkInterface::interfaceFromName(interfaceName);

    if (!interface.isValid()) {
        qWarning() << "接口无效或未找到:" << interfaceName;
        return "";
    }

    // 2. 检查网卡是否已启用且正在运行 (可选)
    if (!(interface.flags() & QNetworkInterface::IsUp)) {
        qWarning() << "接口未启动:" << interfaceName;
        return "";
    }

    // 3. 遍历该接口关联的所有 IP 地址
    QList<QNetworkAddressEntry> entries = interface.addressEntries();
    for (const QNetworkAddressEntry &entry : entries) {
        QHostAddress ip = entry.ip();
        
        // 4. 判断是否为 IPv4
        if (ip.protocol() == QAbstractSocket::IPv4Protocol) {
            // qDebug() << "找到 IPv4 地址:" << ip.toString();
            return ip.toString();
        }
    }

    return "";
}
