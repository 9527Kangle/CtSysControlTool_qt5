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
    void signalCaluSize(double size);

private:
    Ui::HalConfig *ui;
    // void saveSetting();
    void _commio_reconnect();
    void _setGroupBoxColor(QGroupBox* box, QString colorName);
    // 计算:(起始 - 终止) / 扫描速度 * 采样频率
    void caluSize();
    bool _startupRestore{false}; // 启动恢复标记，避免双重弹窗

private slots:
    void slotImport();
    void slotExport();
};

#endif // HALCONFIG_H
