#include "halconfig.h"
#include "ui_halconfig.h"
#include "commio.h"
#include <QSettings>
#include <regex>
#include <QTimer>
#include <QNetworkInterface>
#include <QMessageBox>
#include <QFileDialog>
#include <QSpinBox>
#include "dc.h"
#include "tools.h"

extern void initSettingsForce();

HalConfig::HalConfig(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::HalConfig)
{
    ui->setupUi(this);

    QStringList comList;
    comList << QStringLiteral("未选择");

    #if defined(__x86_64__) || defined(_M_X64)
    comList << "/dev/ttyV0:配套ttyV1";
    comList << "/dev/ttyV2:配套ttyV3";
    #endif

    QMap<QString,QString> allPorts = SerialCusClient::listAllPorts();
    for (const auto& key : allPorts.keys())
    {
        comList << QString("%1:%2").arg(key).arg(allPorts.value(key));
    }

    ui->comboBox_4->addItems(comList);
    ui->comboBox_6->addItems(comList);

    /**Load settings */
    // QSettings settings;

    // IP ADDR
#if 0
    QString comm_net_ip_TLS = settings.value("comm_net_ip_TLS", "127.0.0.1").toString();
    // QString comm_net_ip_DAC = settings.value("comm_net_ip_DAC", "127.0.0.1").toString();
    uint comm_net_port_TLS  = settings.value("comm_net_port_TLS", 9001).toUInt();
    // uint comm_net_port_ECA  = settings.value("comm_net_port_ECA", 9002).toUInt();
#else
    QString comm_net_ip_TLS = DC::INST()["comm_net_ip_TLS"].toVar().toString();
    uint comm_net_port_TLS = DC::INST()["comm_net_port_TLS"].toVar().toUInt();
#endif
    ui->lineEdit->setText(comm_net_ip_TLS);
    // ui->lineEdit_10->setText(comm_net_ip_DAC);
    ui->lineEdit_8->setText(QString("%1").arg(comm_net_port_TLS));
    // ui->lineEdit_9->setText(QString("%1").arg(comm_net_port_ECA));

    // COM选择
#if 0
    QString comm_com_OPE = settings.value("comm_com_OPE", "").toString();
    QString comm_com_ECA = settings.value("comm_com_ECA", "").toString();
#else
    QString comm_com_OPE = DC::INST()["comm_com_OPE"].toVar().toString();
    QString comm_com_ECA = DC::INST()["comm_com_ECA"].toVar().toString();
#endif

    if (!allPorts.contains(comm_com_OPE))
    {
        comm_com_OPE = "";
    }

    if (!allPorts.contains(comm_com_ECA) || comm_com_OPE == comm_com_ECA)
    {
        comm_com_ECA = "";
    }

    for (int i = 0; i < comList.size(); ++i)
    {
        auto& _ = comList[i];
        if (_.split(':')[0] == comm_com_OPE)
        {
            ui->comboBox_4->setCurrentIndex(i);
            break;
        }
    }

    for (int i = 0; i < comList.size(); ++i)
    {
        auto& _ = comList[i];
        if (_.split(':')[0] == comm_com_ECA)
        {
            ui->comboBox_6->setCurrentIndex(i);
            break;
        }
    }

    // 波特率
#if 0
    uint comm_com_baut_OPE = settings.value("comm_com_baut_OPE", 115200).toUInt();
    uint comm_com_baut_ECA = settings.value("comm_com_baut_ECA", 115200).toUInt();
#else
    uint comm_com_baut_OPE = DC::INST()["comm_com_baut_OPE"].toVar().toUInt();
    uint comm_com_baut_ECA = DC::INST()["comm_com_baut_ECA"].toVar().toUInt();
#endif

    ui->lineEdit_3->setText(QString("%1").arg(comm_com_baut_OPE));
    ui->lineEdit_11->setText(QString("%1").arg(comm_com_baut_ECA));

    // IP改变
    connect(ui->lineEdit, &QLineEdit::textChanged, this, [&](const QString &text){
        static const std::regex IP_REGEX(R"(^(\d{1,3}\.\d{1,3}\.\d{1,3}\.\d{1,3})$)");
        std::smatch match;
        std::string _stdNewAddr = text.toStdString();
        if (!std::regex_match(_stdNewAddr, match, IP_REGEX))
        {
            return;
        }
        // saveSetting();
#if 0
        QSettings settings;
        settings.setValue("comm_net_ip_TLS", text);
#else
        DC::INST()["comm_net_ip_TLS"] = text;
#endif
        _commio_reconnect();
    });

    // connect(ui->lineEdit_10, &QLineEdit::textChanged, this, [&](const QString &text){
    //     static const std::regex IP_REGEX(R"(^(\d{1,3}\.\d{1,3}\.\d{1,3}\.\d{1,3})$)");
    //     std::smatch match;
    //     std::string _stdNewAddr = text.toStdString();
    //     if (!std::regex_match(_stdNewAddr, match, IP_REGEX))
    //     {
    //         return;
    //     }
    //     // saveSetting();
    //     QSettings settings;
    //     settings.setValue("comm_net_ip_DAC", text);
    //     _commio_reconnect();
    // });

    connect(ui->lineEdit_8, &QLineEdit::textChanged, this, [&](const QString &text){
        bool ok;
        uint _val = text.toUInt(&ok);
        if (!ok)
            return ;
        // saveSetting();
#if 0
        QSettings settings;
        settings.setValue("comm_net_port_TLS", _val);
#else
        DC::INST()["comm_net_port_TLS"] = _val;
#endif
        _commio_reconnect();
    });

    // connect(ui->lineEdit_9, &QLineEdit::textChanged, this, [&](const QString &text){
    //     bool ok;
    //     uint _val = text.toUInt(&ok);
    //     if (!ok)
    //         return ;
    //     // saveSetting();
    //     QSettings settings;
    //     settings.setValue("comm_net_port_ECA", _val);
    //     _commio_reconnect();
    // });

    /**串口选择互斥信号槽处理 */
    connect(ui->comboBox_4, &QComboBox::currentTextChanged, this, [&](const QString &text){
        QString _other = ui->comboBox_6->currentText();
        QString _me = text;
        if (_other.contains(':') && _me.contains(':'))
        {
            if (_other.split(':')[0] == _me.split(':')[0])
            {
                ui->comboBox_4->setCurrentIndex(0);
                return ;
            }
        }
        // saveSetting();
        if (!_me.contains(':'))
            _me = "";
        else
            _me = _me.split(':')[0];
#if 0
        QSettings settings;
        settings.setValue("comm_com_OPE", _me);
#else
        DC::INST()["comm_com_OPE"] = _me;
#endif
        _commio_reconnect();
    });

    connect(ui->comboBox_6, &QComboBox::currentTextChanged, this, [&](const QString &text){
        QString _other = ui->comboBox_4->currentText();
        QString _me = text;
        if (_other.contains(':') && _me.contains(':'))
        {
            if (_other.split(':')[0] == _me.split(':')[0])
            {
                ui->comboBox_6->setCurrentIndex(0);
                return ;
            }
        }
        // saveSetting();
        // QSettings settings;
        if (!_me.contains(':'))
            _me = "";
        else
            _me = _me.split(':')[0];
#if 0
        settings.setValue("comm_com_ECA", _me);
#else
        DC::INST()["comm_com_ECA"] = _me;
#endif
        _commio_reconnect();
    });

    /**波特率改变 */
    connect(ui->lineEdit_3, &QLineEdit::textChanged, this, [&](const QString &text){
        bool ok;
        uint _val = text.toUInt(&ok);
        if (!ok)
        {
            qWarning() << "请输入有效值!";
            return ;
        }
        // saveSetting();
#if 0
        QSettings settings;
        settings.setValue("comm_com_baut_OPE", _val);
#else
        DC::INST()["comm_com_baut_OPE"] = _val;
#endif
        _commio_reconnect();
    });

    connect(ui->lineEdit_11, &QLineEdit::textChanged, this, [&](const QString &text){
        bool ok;
        uint _val = text.toUInt(&ok);
        if (!ok)
        {
            qWarning() << "请输入有效值!";
            return ;
        }
        // saveSetting();
#if 0
        QSettings settings;
        settings.setValue("comm_com_baut_ECA", _val);
#else
        DC::INST()["comm_com_baut_ECA"] = _val;
#endif
        _commio_reconnect();
    });

    

    // 可调谐光源
#if 0
    double TLS_start_nm = settings.value("TLS_start_nm", 1300.f).toFloat();
    double TLS_stop_nm = settings.value("TLS_stop_nm", 1350.f).toFloat();
    double TLS_speed_nm_s = settings.value("TLS_speed_nm_s", 50.f).toFloat();
#else
    double TLS_start_nm = DC::INST()["TLS_start_nm"].toVar().toFloat();
    double TLS_stop_nm = DC::INST()["TLS_stop_nm"].toVar().toFloat();
    double TLS_speed_nm_s = DC::INST()["TLS_speed_nm_s"].toVar().toFloat();
#endif
    
    ui->lineEdit_5->setText(QString("%1").arg(TLS_start_nm));
    ui->lineEdit_6->setText(QString("%1").arg(TLS_stop_nm));
    ui->lineEdit_7->setText(QString("%1").arg(TLS_speed_nm_s));

    connect(ui->lineEdit_5, &QLineEdit::textChanged, this, [&](const QString &text){
        bool ok;
        double _val = text.toDouble(&ok);
        if (!ok)
        {
            qWarning() << "请输入有效值!";
            return ;
        }
        // saveSetting();
#if 0
        QSettings settings;
        settings.setValue("TLS_start_nm", _val);
#else
        DC::INST()["TLS_start_nm"] = _val;
#endif
        caluSize();
    });
    connect(ui->lineEdit_6, &QLineEdit::textChanged, this, [&](const QString &text){
        bool ok;
        double _val = text.toDouble(&ok);
        if (!ok)
        {
            qWarning() << "请输入有效值!";
            return ;
        }
        // saveSetting();
#if 0
        QSettings settings;
        settings.setValue("TLS_stop_nm", _val);
#else
        DC::INST()["TLS_stop_nm"] = _val;
#endif
        caluSize();
    });
    connect(ui->lineEdit_7, &QLineEdit::textChanged, this, [&](const QString &text){
        bool ok;
        double _val = text.toDouble(&ok);
        if (!ok)
        {
            qWarning() << "请输入有效值!";
            return ;
        }
        // saveSetting();
#if 0
        QSettings settings;
        settings.setValue("TLS_speed_nm_s", _val);
#else
        DC::INST()["TLS_speed_nm_s"] = _val;
#endif
        caluSize();
    });

    // 网口加载
    // QString comm_netIf_TLS = settings.value("comm_netIf_TLS", "").toString();
    QStringList _nil;
    _nil << QStringLiteral("未选择");
    _nil << getNetInterfaces();
    ui->comboBox_5->addItems(_nil);
    ui->comboBox_5->setCurrentIndex(0); // 默认未选择
    // 延迟显示网卡接口确认对话框，避免在构造函数中启动嵌套事件循环导致段错误
    QTimer::singleShot(0, this, [this]()
    {
        QString savedNetIf = DC::INST()["comm_netIf_TLS"].toVar().toString();
        if (!savedNetIf.isEmpty())
        {
            int savedIndex = ui->comboBox_5->findText(savedNetIf);
            if (savedIndex > 0)
            {
                if (QMessageBox::question(this, QStringLiteral("网口确认"),
                        QString("上次使用的网卡接口为 %1，是否继续使用？").arg(savedNetIf),
                        QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes)
                    == QMessageBox::Yes)
                {
                    _startupRestore = true;
                    ui->comboBox_5->setCurrentIndex(savedIndex);
                    _startupRestore = false;
                }
            }
        }
    });
    connect(ui->comboBox_5, &QComboBox::currentTextChanged, this, [&](const QString &text)
    {
        if (ui->comboBox_5->currentIndex() == 0)
            return ;
        // 启动恢复时跳过警告弹窗
        if (_startupRestore)
        {
            DC::INST()["comm_netIf_TLS"] = text;
            _commio_reconnect();
            return;
        }
        if (QMessageBox::StandardButton::Cancel == QMessageBox::warning(this, "切换LAN接口警告", "请不要选择其它网卡！\n否则将导致该网卡不可上网！", 
            QMessageBox::StandardButton::Yes, QMessageBox::StandardButton::Cancel))
        {
            qDebug() << "取消选择";
            ui->comboBox_5->setCurrentIndex(0);
            return ;
        }
        DC::INST()["comm_netIf_TLS"] = text;
        _commio_reconnect();
    });

    // 
#if 0
    QString comm_net_ipLocal_TLS = settings.value("comm_net_ipLocal_TLS").toString();
#else
    QString comm_net_ipLocal_TLS = DC::INST()["comm_net_ipLocal_TLS"].toVar().toString();
#endif
    ui->lineEdit_4->setText(comm_net_ipLocal_TLS);
    connect(ui->lineEdit_4, &QLineEdit::textChanged, this, [&](const QString &text){
        static const std::regex IP_REGEX(R"(^(\d{1,3}\.\d{1,3}\.\d{1,3}\.\d{1,3})$)");
        std::smatch match;
        std::string _stdNewAddr = text.toStdString();
        if (!std::regex_match(_stdNewAddr, match, IP_REGEX))
        {
            return;
        }
        // saveSetting();
#if 0
        QSettings settings;
        settings.setValue("comm_net_ipLocal_TLS", text);
#else
        DC::INST()["comm_net_ipLocal_TLS"] = text;
#endif
        _commio_reconnect();
    });

    // 重连等待时间设置
    {
        QLabel *labelReconnectTolerance = new QLabel(QStringLiteral("重连容忍时间(秒)"), this);
        QSpinBox *spinReconnectTolerance = new QSpinBox(this);
        spinReconnectTolerance->setRange(1, 300);
        spinReconnectTolerance->setSuffix(" s");
        int _reconnect_tolerance = DC::INST()["reconnect_tolerance_sec"].toVar().toInt();
        if (_reconnect_tolerance <= 0) _reconnect_tolerance = 25;
        spinReconnectTolerance->setValue(_reconnect_tolerance);
        
        // 添加到 groupBox_5 的 gridLayout_3 中
        int nextRow = ui->gridLayout_3->rowCount();
        ui->gridLayout_3->addWidget(labelReconnectTolerance, nextRow, 0);
        ui->gridLayout_3->addWidget(spinReconnectTolerance, nextRow, 1);
        
        connect(spinReconnectTolerance, QOverload<int>::of(&QSpinBox::valueChanged), this, [](int val){
            DC::INST()["reconnect_tolerance_sec"] = val;
        });
    }

    _commio_reconnect();

    // 恢复默认设置
    connect(ui->pushButton_2, &QPushButton::clicked, this, [&](bool)
    {
        if (QMessageBox::StandardButton::Yes == \
            QMessageBox::warning(this, ui->pushButton_2->text(), QStringLiteral("确定要执行吗？"), 
            QMessageBox::StandardButton::Yes, QMessageBox::StandardButton::No))
        {
            // emit signalResetAllSettings();

            // initSettingsForce();
            // extern void mainRestartApplication();
            // mainRestartApplication();
            DC::INST().resetAllThenReboot();
        }
    });

    // 通信测试进度
    _setGroupBoxColor(ui->groupBox_5, "white");
    _setGroupBoxColor(ui->groupBox_6, "white");
    _setGroupBoxColor(ui->groupBox_7, "white");
    _setGroupBoxColor(ui->groupBox_8, "white");
    // ui->progressBar->setRange(0, 100);
    // ui->progressBar->setValue(0);
    connect(CommIO::INST(), &CommIO::signalCheckCommRate, this, 
    [&](quint64 maskBits, bool end){
        int _rate = 0;
        if (maskBits & CommIO::SetQueryMaskBits::Q_TLS_IDN)
        {
            _rate += 25;
            _setGroupBoxColor(ui->groupBox_5, "green");
        }
        else if (end)
        {
            _setGroupBoxColor(ui->groupBox_5, "red");
        }

        if (maskBits & CommIO::SetQueryMaskBits::Q_DAC_OK)
        {
            _rate += 25;
            _setGroupBoxColor(ui->groupBox_6, "green");
        }
        else if (end)
        {
            _setGroupBoxColor(ui->groupBox_6, "red");
        }

        if (maskBits & CommIO::SetQueryMaskBits::Q_OPE_INFO)
        {
            _rate += 25;
            _setGroupBoxColor(ui->groupBox_7, "green");
        }
        else if (end)
        {
            _setGroupBoxColor(ui->groupBox_7, "red");
        }

        if (maskBits & CommIO::SetQueryMaskBits::Q_ECA_INFO)
        {
            _rate += 25;
            _setGroupBoxColor(ui->groupBox_8, "green");
        }
        else if (end)
        {
            _setGroupBoxColor(ui->groupBox_8, "red");
        }

        // ui->progressBar->setValue(_rate);

        if (end)
        {
            ui->pushButton->setDisabled(false);
        }
    });

    connect(ui->pushButton, &QPushButton::clicked, this, [&](){
        _setGroupBoxColor(ui->groupBox_5, "white");
        _setGroupBoxColor(ui->groupBox_6, "white");
        _setGroupBoxColor(ui->groupBox_7, "white");
        _setGroupBoxColor(ui->groupBox_8, "white");
        // ui->progressBar->setValue(0);
        if (CommIO::INST()->checkComm())
        {
            ui->pushButton->setDisabled(true);
        }
    });

    // ui->progressBar->hide();
    // ui->pushButton->hide();

    //------- 数据采集卡 -------
    
    // quint64 DAC_AcquisitionSize = settings.value("DAC_AcquisitionSize").toUInt();
#if 0
    int DAC_REFVOL = settings.value("DAC_REFVOL").toInt();
    int DAC_SampleFreq = settings.value("DAC_SampleFreq").toInt();
    int DAC_REFCLK = settings.value("DAC_REFCLK").toInt();
    int DAC_TriggerMode = settings.value("DAC_TriggerMode").toInt();
#else
    int DAC_REFVOL = DC::INST()["DAC_REFVOL"].toVar().toInt();
    int DAC_SampleFreq = DC::INST()["DAC_SampleFreq"].toVar().toInt();
    int DAC_REFCLK = DC::INST()["DAC_REFCLK"].toVar().toInt();
    int DAC_TriggerMode = DC::INST()["DAC_TriggerMode"].toVar().toInt();
#endif

    switch (DAC_SampleFreq)
    {
    case 1: ui->radioButton_14->setChecked(true); break;
    case 2: ui->radioButton_13->setChecked(true); break;
    case 3: ui->radioButton_12->setChecked(true); break;
    case 4: ui->radioButton_11->setChecked(true); break;
    default: Q_ASSERT(0); break;
    }

    auto DAC_SampleFreq_Slot = [&](bool checked){
        int _val = 0;
        if (ui->radioButton_14->isChecked()) {
            _val = 1;
        }
        else if (ui->radioButton_13->isChecked()) {
            _val = 2;
        }
        else if (ui->radioButton_12->isChecked()) {
            _val = 3;
        }
        else if (ui->radioButton_11->isChecked()) {
            _val = 4;
        }
        else 
            return ;
#if 0
        QSettings settings;
        settings.setValue("DAC_SampleFreq", _val);
#else
        DC::INST()["DAC_SampleFreq"] = _val;
#endif
        caluSize();
    };
    connect(ui->radioButton_14, &QRadioButton::clicked, this, DAC_SampleFreq_Slot);
    connect(ui->radioButton_13, &QRadioButton::clicked, this, DAC_SampleFreq_Slot);
    connect(ui->radioButton_12, &QRadioButton::clicked, this, DAC_SampleFreq_Slot);
    connect(ui->radioButton_11, &QRadioButton::clicked, this, DAC_SampleFreq_Slot);

    switch (DAC_REFVOL)
    {
    case 1: ui->radioButton_6->setChecked(true); break;
    case 2: ui->radioButton_10->setChecked(true); break;
    case 3: ui->radioButton_7->setChecked(true); break;
    case 4: ui->radioButton_8->setChecked(true); break;
    default: Q_ASSERT(0); break;
    }

    auto DAC_REFVOL_Slot = [&](bool checked){
        int _val = 0;
        if (ui->radioButton_6->isChecked()) {
            _val = 1;
        }
        else if (ui->radioButton_10->isChecked()) {
            _val = 2;
        }
        else if (ui->radioButton_7->isChecked()) {
            _val = 3;
        }
        else if (ui->radioButton_8->isChecked()) {
            _val = 4;
        }
        else 
            return ;
#if 0
        QSettings settings;
        settings.setValue("DAC_REFVOL", _val);
#else
        DC::INST()["DAC_REFVOL"] = _val;
#endif
    };
    connect(ui->radioButton_6, &QRadioButton::clicked, this, DAC_REFVOL_Slot);
    connect(ui->radioButton_10, &QRadioButton::clicked, this, DAC_REFVOL_Slot);
    connect(ui->radioButton_7, &QRadioButton::clicked, this, DAC_REFVOL_Slot);
    connect(ui->radioButton_8, &QRadioButton::clicked, this, DAC_REFVOL_Slot);

    switch (DAC_REFCLK)
    {
    case 1: ui->radioButton->setChecked(true); break;
    case 2: ui->radioButton_2->setChecked(true); break;
    default: Q_ASSERT(0); break;
    }

    auto DAC_REFCLK_Slot = [&](bool checked){
        int _val = 0;
        if (ui->radioButton->isChecked()) {
            _val = 1;
        }
        else if (ui->radioButton_2->isChecked()) {
            _val = 2;
        }
        else 
            return ;
#if 0
        QSettings settings;
        settings.setValue("DAC_REFCLK", _val);
#else
        DC::INST()["DAC_REFCLK"] = _val;
#endif
    };
    connect(ui->radioButton, &QRadioButton::clicked, this, DAC_REFCLK_Slot);
    connect(ui->radioButton_2, &QRadioButton::clicked, this, DAC_REFCLK_Slot);

    switch (DAC_TriggerMode)
    {
    case 1: ui->radioButton_3->setChecked(true); break;
    case 2: ui->radioButton_4->setChecked(true); break;
    default: Q_ASSERT(0); break;
    }

    auto DAC_TriggerMode_Slot = [&](bool checked){
        int _val = 0;
        if (ui->radioButton_3->isChecked()) {
            _val = 1;
        }
        else if (ui->radioButton_4->isChecked()) {
            _val = 2;
        }
        else 
            return ;
#if 0 
        QSettings settings;
        settings.setValue("DAC_TriggerMode", _val);
#else
        DC::INST()["DAC_TriggerMode"] = _val;
#endif
    };
    connect(ui->radioButton_3, &QRadioButton::clicked, this, DAC_TriggerMode_Slot);
    connect(ui->radioButton_4, &QRadioButton::clicked, this, DAC_TriggerMode_Slot);

    // ui->lineEdit_2->setText(QString("%1").arg(DAC_AcquisitionSize));
    // connect(ui->lineEdit_2, &QLineEdit::textChanged, this, [&](const QString &text){
    //     bool ok;
    //     quint64 _val = text.toUInt(&ok);
    //     if (!ok)
    //         return ;
    //     QSettings settings;
    //     settings.setValue("DAC_AcquisitionSize", _val);
    // });

    // Import, export
    connect(ui->pushButton_5, &QPushButton::clicked, this, &HalConfig::slotImport);
    connect(ui->pushButton_6, &QPushButton::clicked, this, &HalConfig::slotExport);

    // caluSize();

    // QTimer *_t = new QTimer(this);
    // _t->setSingleShot(true);
    // connect(_t, &QTimer::timeout, this, [&](){
    //     caluSize();
    // });
    // _t->start(100);


}

HalConfig::~HalConfig()
{
    delete ui;
}

void HalConfig::_setGroupBoxColor(QGroupBox* box, QString colorName) 
{
    QString style = QString(
        "QGroupBox {"
        "   border: 1px solid %1;"
        "   margin-top: 0.5em;"
        "}"
        "QGroupBox::title {"
        "   subcontrol-origin: margin;"
        "   left: 10px;"
        "}"
    ).arg(colorName);
    
    box->setStyleSheet(style);
};

// 计算:(起始 - 终止) / 扫描速度 * 采样频率 * channel
void HalConfig::caluSize()
{
#if 0
    QSettings settings;
    double TLS_start_nm = settings.value("TLS_start_nm").toFloat();
    double TLS_stop_nm = settings.value("TLS_stop_nm").toFloat();
    double TLS_speed_nm_s = settings.value("TLS_speed_nm_s").toFloat();
    int DAC_SampleFreq = settings.value("DAC_SampleFreq").toInt();
#else
    double TLS_start_nm = DC::INST()["TLS_start_nm"].toVar().toFloat();
    double TLS_stop_nm = DC::INST()["TLS_stop_nm"].toVar().toFloat();
    double TLS_speed_nm_s = DC::INST()["TLS_speed_nm_s"].toVar().toFloat();
    int DAC_SampleFreq = DC::INST()["DAC_SampleFreq"].toVar().toInt();
#endif
    quint64 _freq = 0;
    switch (DAC_SampleFreq) {
        case 1: _freq = 25000000; break;
        case 2: _freq = 50000000; break;
        case 3: _freq = 75000000; break;
        case 4: _freq = 100000000; break;
        default:
            return ;
    }
    double _size = qAbs(TLS_start_nm - TLS_stop_nm) * _freq / TLS_speed_nm_s;
    _size *= 6;
    // QSettings settings;
#if 0
    settings.setValue("DAC_AcquisitionSize", _size);
#else
    DC::INST()["acq_size"] = _size;
#endif

    emit signalCaluSize(_size);
}

void HalConfig::_commio_reconnect()
{
    if (ui->comboBox_6->currentText().contains(":") && 
        ui->comboBox_4->currentText().contains(":") &&
        ui->comboBox_5->currentIndex() != 0) {
        CommIO::INST()->reconnect(ui->comboBox_5->currentText(), ui->lineEdit_4->text(),
            ui->lineEdit->text(), ui->lineEdit_8->text().toUInt(),
            /*ui->lineEdit_10->text(), ui->lineEdit_9->text().toUInt(),*/
            ui->comboBox_4->currentText().split(':')[0], ui->lineEdit_3->text().toUInt(),
            ui->comboBox_6->currentText().split(':')[0], ui->lineEdit_11->text().toUInt()
        );
        // _setGroupBoxColor(ui->groupBox_5, "white");
        // _setGroupBoxColor(ui->groupBox_6, "white");
        // _setGroupBoxColor(ui->groupBox_7, "white");
        // _setGroupBoxColor(ui->groupBox_8, "white");
        // ui->progressBar->setValue(0);
        // if (CommIO::INST()->checkComm())
        // {
        //     ui->pushButton->setDisabled(true);
        // }
    }
}

QStringList HalConfig::getNetInterfaces()
{
    QStringList list;
    // 获取系统中所有的网络接口列表
    QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();

    foreach (const QNetworkInterface &interface, interfaces) {
        // 过滤掉无效或未运行的接口（可选）
        // if (!interface.isValid()) continue;

        qDebug() << "[Interface:" << interface.name() << "]";         // 接口名 (如 eth0)
        qDebug() << "\tDisplay Name:" << interface.humanReadableName(); // 显示名称
        qDebug() << "\tHardware Address:" << interface.hardwareAddress(); // MAC 地址

        // 获取该接口下挂载的所有 IP 地址项
        // QList<QNetworkAddressEntry> entries = interface.addressEntries();
        // foreach (const QNetworkAddressEntry &entry, entries) {
        //     qDebug() << "  IP Address:" << entry.ip().toString();
        //     qDebug() << "  Netmask:   " << entry.netmask().toString();
        //     qDebug() << "  Broadcast: " << entry.broadcast().toString();
        // }
        list << interface.name();
    }

#if defined(__x86_64__) || defined(_M_X64)
    list << "simu";
#endif

    return list;
}

// void HalConfig::saveSetting()
// {
//     QSettings settings;
//     bool ok;

//     QString _ = ui->comboBox_4->currentText();
//     if (!_.contains(':'))
//         _ = "";
//     else
//         _ = _.split(':')[0];
//     settings.setValue("comm_com_OPE", _);

//     _ = ui->comboBox_6->currentText();
//     if (!_.contains(':'))
//         _ = "";
//     else
//         _ = _.split(':')[0];
//     settings.setValue("comm_com_ECA", _);

//     uint _uint = ui->lineEdit_3->text().toUInt(&ok);
//     if (ok)
//     {
//         settings.setValue("comm_com_baut_OPE", _uint);
//     }

//     _uint = ui->lineEdit_11->text().toUInt(&ok);
//     if (ok)
//     {
//         settings.setValue("comm_com_baut_ECA", _uint);
//     }
// }


void HalConfig::slotImport()
{
    QString configFile = QFileDialog::getOpenFileName(this, 
        QStringLiteral("选择配置文件..."),
        QDir::homePath());
    
    if (configFile.isEmpty() || !QFile::exists(configFile))
    {
        qWarning() << QString("Wrong file!");
        return ;
    }
    // ui->lineEdit_8->setText(savePath);
    qDebug() << "Selected config file: " << configFile;

    // 1. 创建默认配置文件的实例 (通常关联到你的组织和应用名)
    QSettings defaultSettings; 

    // 2. 创建指向指定外部配置文件的实例
    // 假设是 .ini 格式
    QSettings customSettings(configFile, QSettings::IniFormat);

    // 3. 遍历外部文件的所有键
    QStringList allKeys = customSettings.allKeys();
    QStringList allKeys_dft = defaultSettings.allKeys();

    bool _match_one = false;
    for (const QString &key : allKeys_dft) 
    {
        if (!allKeys.contains(key))
            continue;
        // 读取外部项的值
        QVariant value = customSettings.value(key);
        // 将该值写入（替换）到默认配置中
        defaultSettings.setValue(key, value);
        qDebug() << "Updated key:" << key << "with value:" << value;
        _match_one = true;
    }
    if (!_match_one)
    {
        QMessageBox::warning(this, QStringLiteral("警告"), QStringLiteral("文件似乎不正确！"));
        return ;
    }

    // 4. 强制保存到磁盘（可选，Qt会自动同步）
    defaultSettings.sync();

    // Reboot
    extern void mainRestartApplication();
    mainRestartApplication();
}

void HalConfig::slotExport()
{
    QString newConfigFile = QFileDialog::getSaveFileName(this, QStringLiteral("导出配置文件到..."), QDir::homePath());
    if (newConfigFile.isEmpty())
    {
        qWarning() << QString("Wrong path!");
        return ;
    }
    QFile f(newConfigFile), fold(QSettings().fileName());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)  || !fold.open(QIODevice::ReadOnly))
    {
        return ;
    }

    qint64 ret = f.write(fold.readAll());
    if (ret > 0)
    {
        QMessageBox::information(this, QStringLiteral("结果"), QStringLiteral("成功"));
    }
    else
    {
        QMessageBox::information(this, QStringLiteral("结果"), QStringLiteral("失败"));
    }
}
