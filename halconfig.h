#ifndef HALCONFIG_H
#define HALCONFIG_H

#include <QWidget>
#include <QGroupBox>

namespace Ui {
class HalConfig;
}

class HalConfig : public QWidget
{
    Q_OBJECT

public:
    explicit HalConfig(QWidget *parent = nullptr);
    ~HalConfig();

    /// @brief 获取网络设备接口列表
    static QStringList getNetInterfaces();

signals:
    // void signalResetAllSettings();

private:
    Ui::HalConfig *ui;
    // void saveSetting();
    void _commio_reconnect();
    void _setGroupBoxColor(QGroupBox* box, QString colorName);
};

#endif // HALCONFIG_H
