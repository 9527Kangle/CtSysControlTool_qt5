#include "mw.h"

#include "mainapp.h"
#include "config.h"
// #include "globalconfig.h"
#include <QTranslator>
#include <QLocale>
#include <QFile>
#include <QSettings>
#include <QFontDatabase>
// #include <QQuickWindow>
#include <QProcess>
#include <QQuickStyle>
#include <QMessageBox>
#include <QApplication>
#include <QFileInfo>
#include <QDir>
// #include <unistd.h>
#include "commio.h"
#include <stdio.h>
#include "dc.h"
#include "logBridge.h"

static void loadLanguage();
static void initSettings(bool force = false);

int main(int argc, char *argv[])
{
    LogBridge::install();
    
    MainApp a(argc, argv);

    // 注册自定义类型，注意：类型名称必须完全匹配
    qRegisterMetaType<CommIO::DataParserResultDirect>("DataParserResultDirect");

    // 获取程序可执行文件所在的绝对路径
    QString appPath = QCoreApplication::applicationDirPath();
    
    // 更改当前工作目录
    if (QDir::setCurrent(appPath)) {
        qDebug() << "工作目录已成功更改为:" << QDir::currentPath();
    } else {
        qCritical() << "无法更改工作目录！";
    }

    bool _insmodOk = false;

    // 架构判断宏
#if defined(__x86_64__) || defined(_M_X64)
    // x86_64（AMD64）架构（64位x86）
    #define ARCH_X86_64 1
    #define ARCH_NAME "x86_64 (AMD64)"
#elif defined(__i386__) || defined(_M_IX86)
    // x86（32位）架构
    #define ARCH_X86 1
    #define ARCH_NAME "x86 (32-bit)"
#elif defined(__aarch64__) || defined(_M_ARM64)
    // ARM64（AArch64）架构
    #define ARCH_ARM64 1
    #define ARCH_NAME "ARM64 (AArch64)"
#else
    // 未知架构
    #define ARCH_UNKNOWN 1
    #define ARCH_NAME "Unknown Architecture"
#endif

    printf("Current CPU Architecture: %s\n", ARCH_NAME);
#if ARCH_ARM64
    // 加载驱动xdma
    QString scriptPath = QApplication::applicationDirPath() + "/xdma_insmod.sh";
    int exitCode = QProcess::execute("/bin/bash", QStringList() << scriptPath);
    if (exitCode == 0) {
        _insmodOk = true;
    }
#endif

    // chdir("~");
    // DEBUG:强制使用软件渲染，牺牲 GPU 性能换取显示稳定
    // QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);

    // QApplication a(argc, argv);


    // 设置为 Fusion 风格
    QQuickStyle::setStyle("Fusion");

    /**Information */
    qInfo().noquote() << (
                        " ██████████      █████ █████    █████\n"         
                        "░░███░░░░███    ░░███ ░░███    ░░███\n"          
                        " ░███   ░░███    ░░███ ███      ░███\n"          
                        " ░███    ░███     ░░█████       ░███\n"          
                        " ░███    ░███      ███░███      ░███\n"          
                        " ░███    ███      ███ ░░███     ░███      █\n"   
                        " ██████████   ██ █████ █████ ██ ███████████ ██\n"
                        "░░░░░░░░░░   ░░ ░░░░░ ░░░░░ ░░ ░░░░░░░░░░░ ░░\n")
                      << "Project:    " << CMAKE_BUILD_PRONAME "\n"
                      << "Build.time: " << CMAKE_BUILD_DATE " " CMAKE_BUILD_TIME "\n"
                      << "Version:    " << CMAKE_BUILD_VERSION "\n"
                      << "-----------------------------------------------\n";

    /**Load font */
    #if 1
    QString fontRes = ":/res/font/HarmonyOS_SansSC_Light.ttf";
    int fontId = QFontDatabase::addApplicationFont(fontRes);
    if (-1 == fontId)
    {
        qWarning() << "Failed to load custom font from: " << fontRes;
    }
    else
    {
        QStringList families = QFontDatabase::applicationFontFamilies(fontId);
        if (!families.isEmpty())
        {
            qInfo() << "Custom font loaded. Family: " << families.first();
            QApplication::setFont(QFont(families.first()/*, 10*/));
        }
    }
    #endif

    /**Style Sheet */
    QFile f(":/res/qss/root.css");
    if (f.open(QFile::ReadOnly))
    {
        QString qss = QLatin1String(f.readAll());
        a.getInst()->setStyleSheet(qss);
    }
#if 0
    /**Parsing yaml*/
    GlobalConfig::setupInst("config.yaml");
    bool _debug = GlobalConfig::getInst()["sys"]["debug"].as<bool>();
    qWarning() << _debug;
#endif

    /**Init Settings */
    // initSettings();

    /**Load language */
    loadLanguage();
    

    CommIO::setup("", "", "", "");

    MW w;
    a.setMainWidget(&w);
    w.show();
#if ARCH_ARM64
    if (!_insmodOk)
    {
        // 如果脚本返回非0（加载失败或文件不存在）
        QMessageBox::warning(nullptr, "驱动预警", 
            "驱动加载脚本执行异常，请确认硬件连接或 root 权限。");
        QApplication::exit();
    }
#endif
    return a.exec();
}

static void loadLanguage()
{
    // QSettings settings;
    // QString _locale_name;
    // const QStringList uiLanguages = QLocale::system().uiLanguages();
    // for (const QString &locale : uiLanguages) {
    //     qDebug() << locale;
    //     const QString baseName = QString(":/i18n/CtSysControlTool_qt5_%1.ts").arg(QLocale(locale).name());
    //     QFile f(baseName);
    //     _locale_name = QLocale(locale).name();
    //     if (f.exists())
    //     {
    //         qWarning() << "select locale: " << _locale_name;
    //         break;
    //     }
    //     qWarning() << QString("TS %1 不存在!").arg(baseName);
    // }
    // if (!settings.contains("language"))
    //     settings.setValue("language", _locale_name);
    // QString localeCode = settings.value("language", _locale_name).toString();
    QString localeCode = DC::INST()["language"].toVar().toString();

    static QTranslator *appTranslator = new QTranslator(qApp);

    // 尝试加载新翻译文件
    // 文件名格式: appname_localeCode.qm
    QString qmFileName = QString("CtSysControlTool_qt5_%1.qm").arg(localeCode);
// QFileInfo checkFile(qmFileName);
// qDebug() << "Current working directory:" << QDir::currentPath();
// qDebug() << "Attempting to load file at:" << checkFile.absoluteFilePath();
    // if (appTranslator->load(":/i18n/" + qmFileName)) {
    if (appTranslator->load(qmFileName)) {
        // 安装新翻译
        qApp->installTranslator(appTranslator);
        qDebug() << "Language switched to:" << localeCode;
    } else {
        // 无法找到或加载新的 QM 文件，保持当前语言环境
        qCritical() << "Error: Could not load translation file for" << localeCode;
        // 确保没有安装空的翻译器
        if (appTranslator) {
            qApp->removeTranslator(appTranslator);
        }
    }
}
#if 0
static void initSettings(bool force)
{
    // 必须在 QSettings 实例创建之前设置
    QCoreApplication::setOrganizationName("DXL");
    QCoreApplication::setApplicationName("CTSysControlTool");
    
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, 
        QSettings::UserScope,
        QCoreApplication::applicationDirPath()
    );

    QSettings settings;
    auto __setDefaultValue = [&](const QString &key, const QVariant &value)
    {
        if (force || !settings.contains(key)) 
                settings.setValue(key, value);
    };
    
    __setDefaultValue("TLS_start_nm", 1530.f);
    __setDefaultValue("TLS_stop_nm", 1550.f);
    __setDefaultValue("TLS_speed_nm_s", 50.f);
    // __setDefaultValue("comm_net_ip_DAC", "127.0.0.1");
    // __setDefaultValue("comm_net_ip_DAC", 9001);
    __setDefaultValue("comm_com_OPE", "");
    __setDefaultValue("comm_com_ECA", "");
    __setDefaultValue("comm_com_baut_OPE", 19200);
    __setDefaultValue("comm_com_baut_ECA", 115200);
    __setDefaultValue("measureDistance_m", 1.f);             // 测量距离
    __setDefaultValue("spatialAccuracy_index", 0);              // 空间精度索引
    __setDefaultValue("refractivity", 0);                       // 折射率
    __setDefaultValue("measurementMode_index", 0);              // 测量模式索引
    __setDefaultValue("numberOfCyclesOfMeasurement", 1);        // 测量循环次数
    __setDefaultValue("cyclicMeasurementInterval_min", 1.f);    // 测量循环间隔
    __setDefaultValue("savePath", "");                          // 保存路径
    __setDefaultValue("DAC_AcquisitionSize", 1024);             // 采集尺寸MB
    __setDefaultValue("DAC_REFVOL", 3);                         // 参考电压
    __setDefaultValue("DAC_SampleFreq", 1);                     // 采样频率
    __setDefaultValue("DAC_REFCLK", 1);                         // 参考时钟
    __setDefaultValue("DAC_TriggerMode", 1);                    // 触发模式
    // __setDefaultValue("", 1024);         // 采集尺寸MB
    // __setDefaultValue("comm_netIf_TLS", "");                    // LAN网口TLS
    __setDefaultValue("comm_net_ipLocal_TLS", "192.168.1.222");
    __setDefaultValue("comm_net_ip_TLS", "192.168.1.122");
    __setDefaultValue("comm_net_port_TLS", 5001);
    __setDefaultValue("lightSourceOpticalPower", 10.f);         // 光源光功率(0~15dBm)
    __setDefaultValue("autoSplitting", true);                   // 自动拆分

}

void initSettingsForce()
{
    initSettings(true);

}
#endif
void mainRestartApplication()
{
    // 获取当前应用程序的可执行文件路径
    QString applicationPath = QCoreApplication::applicationFilePath();
    
    // TODO 准备参数（如果有的话，通常是空的）
    QStringList arguments; 

    // 启动新实例（Start Detached）
    // QProcess::startDetached 会启动一个新的独立进程，然后立即返回。
    // 这保证了当前进程可以安全退出而不影响新进程。
    if (QProcess::startDetached(applicationPath, arguments)) 
    {
        qDebug() << "Successfully started new application instance.";
    } 
    else 
    {
        qDebug() << "ERROR: Failed to start new application instance!";
    }

    // QThread::msleep(100);

    // 退出当前应用程序实例
    // Qt 事件循环会立即停止，程序关闭。
    QCoreApplication::quit();
}


// #include <QApplication>

// int main(int argc, char *argv[])
// {
//     QApplication a(argc, argv);
//     MW w;
//     w.show();
//     return a.exec();
// }
