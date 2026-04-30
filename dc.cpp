#include "dc.h"
#include <QSettings>
#include <QApplication>
#include <QDebug>

DCProxy& DCProxy::operator=(const QVariant& var)
{
    parent->setValue(key, var);
    return *this;
};

QVariant DCProxy::toVar()
{
    QSettings settings;
    return settings.value(key);
}

DC::DC()
{
    // 必须在 QSettings 实例创建之前设置
    QCoreApplication::setOrganizationName("DXL");
    QCoreApplication::setApplicationName("CTSysControlTool");
    
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, 
        QSettings::UserScope,
        QCoreApplication::applicationDirPath()
    );

    setDefault();
}

void DC::setDefault(bool force)
{
    QSettings settings;
    auto __setDefaultValue = [&](const QString &key, const QVariant &value, bool forceSelf = false)
    {
        if (force || forceSelf || !settings.contains(key)) {
            qWarning() << QString("DC set %1 -> %2").arg(key).arg(0);
            settings.setValue(key, value);
        }
    };
    
    __setDefaultValue("language", "zh_CN");
    
    __setDefaultValue("TLS_start_nm", 1530.f);
    __setDefaultValue("TLS_stop_nm", 1550.f);
    __setDefaultValue("TLS_speed_nm_s", 50.f);
    // __setDefaultValue("comm_net_ip_DAC", "127.0.0.1");
    // __setDefaultValue("comm_net_ip_DAC", 9001);
    __setDefaultValue("comm_com_OPE", "");
    __setDefaultValue("comm_com_ECA", "");
    __setDefaultValue("comm_com_baut_OPE", 19200);
    __setDefaultValue("comm_com_baut_ECA", 115200);
    __setDefaultValue("measureDistance_m", 1200.f);             // 测量距离
    __setDefaultValue("spatialAccuracy_index", 0);              // 空间精度索引
    __setDefaultValue("refractivity", 0);                       // 折射率
    __setDefaultValue("measurementMode_index", 0);              // 测量模式索引
    __setDefaultValue("numberOfCyclesOfMeasurement", 1);        // 测量循环次数
    __setDefaultValue("cyclicMeasurementInterval_min", 1.f);    // 测量循环间隔
    __setDefaultValue("savePath", "");                          // 保存路径
    // __setDefaultValue("DAC_AcquisitionSize", 1024);             // 采集尺寸MB
    __setDefaultValue("DAC_REFVOL", 3);                         // 参考电压
    __setDefaultValue("DAC_SampleFreq", 1);                     // 采样频率
    __setDefaultValue("DAC_REFCLK", 1);                         // 参考时钟
    __setDefaultValue("DAC_TriggerMode", 1);                    // 触发模式
    __setDefaultValue("acq_size", 512);                         // 采集尺寸
    __setDefaultValue("comm_netIf_TLS", "");                    // LAN网口TLS
    __setDefaultValue("comm_net_ipLocal_TLS", "192.168.1.222");
    __setDefaultValue("comm_net_ip_TLS", "192.168.1.122");
    __setDefaultValue("comm_net_port_TLS", 5001);
    __setDefaultValue("lightSourceOpticalPower", 10.f);         // 光源光功率(0~15dBm)
    __setDefaultValue("autoSplitting", true);                   // 自动拆分

    __setDefaultValue("TLS_status", false);                     // TLS运行状态
    __setDefaultValue("numOfGroup", 0);                         // 组数
    __setDefaultValue("breakRun", false, true);                         // 断点运行
    __setDefaultValue("reconnect_tolerance_sec", 15);
    
}

void DC::resetAllThenReboot()
{
    setDefault(true);
    extern void mainRestartApplication();
    mainRestartApplication();
}

DCProxy DC::operator[](const QString& key)
{
    return DCProxy(key, this);
}

void DC::setValue(const QString& key, const QVariant& var)
{
    QSettings settings;
    settings.setValue(key, var);
    // 信号
    emit signalValueChanged(key, var);
}

void DC::sync()
{
    QSettings settings;
    settings.sync();
}

DC* DC::_inst = nullptr;
DC& DC::INST()
{
    if (!_inst)
    {
        _inst = new DC;
    }
    return *_inst;
}
