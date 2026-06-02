#include "ctrlarea.h"
#include "ui_ctrlarea.h"
#include <QSettings>
#include <QDir>
#include <QFileDialog>
#include <QMessageBox>
#include <clocale>
#include <cmath>
#include <QStorageInfo>
#include <QCheckBox>
#include <qchar.h>
#include <qdebug.h>
#include <qglobal.h>
#include <qvector.h>
#include "commio.h"
#include "dc.h"

CtrlArea::CtrlArea(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::CtrlArea)
{
    ui->setupUi(this);
    loadSettings();

    auto _setGourp = [&](const QString &text)
    {
        bool ok = false;
        double _val = ui->lineEdit->text().toDouble(&ok);
        if (ok)
        {
            ///@todo 距离转换轮次待确认
            _val /= 400.f;
            _val = std::round(_val);
            quint64 _groups = static_cast<quint64>(_val);
            if (!_groups)
                _groups = 1;
            else if (_groups > 99)
                _groups = 99;
            // 刷新轮次显示
            ui->lcdNumber->display(QString::asprintf("%02d", _groups));
            DC::INST()["numOfGroup"] = _groups;
        }
    };  

    _setGourp(ui->lineEdit->text());
    
    connect(ui->lineEdit, &QLineEdit::textChanged, this, _setGourp);
    // connect(ui->lineEdit, &QLineEdit::textChanged, this, &CtrlArea::saveSettings);
    connect(ui->comboBox_2, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &CtrlArea::saveSettings);
    connect(ui->lineEdit_3, &QLineEdit::textChanged, this, &CtrlArea::saveSettings);
    connect(ui->lineEdit_4, &QLineEdit::textChanged, this, &CtrlArea::saveSettings);
    // connect(ui->comboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &CtrlArea::saveSettings);
    connect(ui->lineEdit_6, &QLineEdit::textChanged, this, &CtrlArea::saveSettings);
    connect(ui->lineEdit_7, &QLineEdit::textChanged, this, &CtrlArea::saveSettings);
    connect(ui->lineEdit_8, &QLineEdit::textChanged, this, &CtrlArea::saveSettings);
    connect(ui->lineEdit_9, &QLineEdit::textChanged, this, [&](const QString& text)
    {
        bool ok;
        quint64 acq_size = text.toUInt(&ok);
        if (ok)
        {
            DC::INST()["acq_size"] = static_cast<quint64>(acq_size * MB);
            qDebug() << "acq_size: " << acq_size;
        }
    });

    connect(ui->toolButton, &QToolButton::clicked, this, &CtrlArea::selectSavePath);
    connect(ui->pushButton, &QPushButton::clicked, this, &CtrlArea::btnStartClicked);

    connect(ui->checkBox_2, &QCheckBox::clicked, this, [&](bool checked){
        DC::INST()["breakRun"] = checked;
    });

    // connect(ui->pushButton, &QPushButton::clicked, this, [&](bool checked){
    //     if (checked)
    //     {
    //         // 验证参数有效性
    //         QString savePath = ui->lineEdit_8->text();
    //         if (savePath.isEmpty() || !QDir(savePath).exists()) {
    //             QMessageBox::warning(this, "错误", "保存路径无效!", QMessageBox::Ok);
    //             ui->pushButton->setChecked(false);
    //             return ;
    //         }
            
    //         CommIO::INST()->start();
    //     }
    //     else
    //     {
    //         CommIO::INST()->stop();
    //     }
    // });

    ui->label_5->setText(QStringLiteral("就绪"));
    ui->label_5->setStyleSheet(R"(
        background-color: gray;
    )");

    connect(CommIO::INST(), &CommIO::signalFsm2Idle, this, [&](CommIO::FSM_STEP lastStep, const QString& errMsg){
        ui->pushButton->setChecked(false);
        btnViewSet(false); 
        if (errMsg.isEmpty())
        {
            ui->label_5->setText(QStringLiteral("完成"));
            ui->label_5->setStyleSheet(R"(
                background-color: green;
            )");
        }
        else
        {
            ui->label_5->setText(QStringLiteral("中止: %1").arg(errMsg));
            ui->label_5->setStyleSheet(R"(
                background-color: red;
            )");
        }
    });

    connect(CommIO::INST(), &CommIO::signalStart, this, [&](bool clear){
        ui->label_5->setText(QStringLiteral("运行中"));
        ui->label_5->setStyleSheet(R"(
            background-color: yellow;
        )");
    });

    // 第三方bin文件解包
    // 点击按钮选择bin文件
    // 然后调用数据解析
    connect(ui->toolButton_2, &QToolButton::clicked, this, [&](){
        QString binFile = QFileDialog::getOpenFileName(this, QStringLiteral("选择 bin 文件..."));
        QStringList splits;
        splits << binFile;
        if (!CommIO::INST()->commandStartSplitParse(splits, true, true))
        {
            qDebug() << "解析器忙!";
            return ;
        }
    }); 

    /**监测TLS status. */
    setTLSStatus(TS_UNKNOWN);
    connect(&DC::INST(), &DC::signalValueChanged, this, [&](const QString& key, const QVariant& var)
    {
        if ("TLS_status" == key)
        {
            bool _st = var.toBool();
            setTLSStatus(_st ? TS_ON : TS_OFF);
        }
    });

    

    // 设置采集尺寸
    quint64 acq_size = DC::INST()["acq_size"].toVar().toUInt();
    quint64 _mb = acq_size / MB;
    ui->lineEdit_9->setText(QString("%1").arg(_mb));
    // setCaluSize(DC::INST()["acq_size"].toVar().toUInt(), false);

    QTimer *t = new QTimer(this);
    t->setInterval(3000);
    t->setTimerType(Qt::TimerType::CoarseTimer);
    connect(t, &QTimer::timeout, this, [&]()
    {
        QStorageInfo storage(ui->lineEdit_8->text());

        // 检查存储设备是否有效且就绪
        if (storage.isValid() && storage.isReady()) {
            // 获取数值（单位：字节 Byte）
            qint64 bytesTotal = storage.bytesTotal();
            qint64 bytesAvailable = storage.bytesAvailable(); // 当前用户可用的空闲空间

            // 转换为 GB 以便阅读
            double totalGB = bytesTotal / (1024.0 * 1024.0 * 1024.0);
            double freeGB = bytesAvailable / (1024.0 * 1024.0 * 1024.0);

            ui->progressBar->setFormat(QString("%p% %1/%2 GB").arg(totalGB - freeGB).arg(totalGB));
            ui->progressBar->setRange(0, totalGB);
            ui->progressBar->setValue(totalGB - freeGB);
        } else {
            qDebug() << "错误: 路径无效或驱动器未就绪";
        }
    });
    t->start();

    // 拆分进度
    connect(CommIO::INST(), &CommIO::signalSplittingRateShare, this, [&](int progress)
    {
        ui->progressBar_2->setValue(progress);
    });
}

CtrlArea::~CtrlArea()
{
    delete ui;
}

void CtrlArea::setCaluSize(double size)
{
    // static QTimer *_t = nullptr;
    // if (!_t)
    // {
    //     _t = new QTimer(this);
    //     _t->setSingleShot(true);
    // }
    // if (!syncDc)
    //     _t->start(1000);
    // else if (_t->isActive())
    //     return ;
    
    quint64 _mb = size / MB;

    qDebug() << "setCaluSize : " << size << ", " << _mb;

    ui->lineEdit_9->setText(QString("%1").arg(_mb));
    // if (syncDc)
    //     DC::INST()["acq_size"] = (quint64)size;
}

void CtrlArea::setTLSStatus(TLS_STATUS st)
{
    switch (st)
    {
        case TS_ON:
            ui->label_2->setText(QStringLiteral("开启"));
            ui->label_2->setStyleSheet(R"(
                background-color: green;
            )");
            break;
        case TS_OFF:
            ui->label_2->setText(QStringLiteral("关闭"));
            ui->label_2->setStyleSheet(R"(
                background-color: gray;
            )");
            break;
        default:
            ui->label_2->setText(QStringLiteral("未知"));
            ui->label_2->setStyleSheet(R"(
                background-color: white;
            )");
            break;
    }
}

void CtrlArea::loadSettings()
{
#if 0
    QSettings settings;
    // 测量距离
    double measureDistance_m = settings.value("measureDistance_m", 1.0f).toFloat();
    // 空间精度索引
    int spatialAccuracy_index = settings.value("spatialAccuracy_index", 0).toInt();

    // 折射率
    double refractivity = settings.value("refractivity", 0).toFloat();
    // 光源光功率
    double lightSourceOpticalPower = settings.value("lightSourceOpticalPower", 0).toFloat();
    // 测量模式索引
    int measurementMode_index = settings.value("measurementMode_index", 0).toInt();
    // 测量循环次数
    int numberOfCyclesOfMeasurement = settings.value("numberOfCyclesOfMeasurement", 1).toInt();
    // 测量循环间隔
    double cyclicMeasurementInterval_min = settings.value("cyclicMeasurementInterval_min", 1.0f).toFloat();
    // 保存路径
    QString savePath = settings.value("savePath", "").toString();
#else
    double measureDistance_m = DC::INST()["measureDistance_m"].toVar().toFloat();
    int spatialAccuracy_index = DC::INST()["spatialAccuracy_index"].toVar().toInt();
    double refractivity = DC::INST()["refractivity"].toVar().toFloat();
    double lightSourceOpticalPower = DC::INST()["lightSourceOpticalPower"].toVar().toFloat();
    int measurementMode_index = DC::INST()["measurementMode_index"].toVar().toInt();
    int numberOfCyclesOfMeasurement = DC::INST()["numberOfCyclesOfMeasurement"].toVar().toInt();
    double cyclicMeasurementInterval_min = DC::INST()["cyclicMeasurementInterval_min"].toVar().toFloat();
    QString savePath = DC::INST()["savePath"].toVar().toString();
#endif
    ui->lineEdit->setText(QString::number(measureDistance_m));

    if (spatialAccuracy_index < 0 || spatialAccuracy_index >= ui->comboBox_2->count())
        spatialAccuracy_index = 0;
    ui->comboBox_2->setCurrentIndex(spatialAccuracy_index);

    ui->lineEdit_3->setText(QString::number(refractivity));

    ui->lineEdit_4->setText(QString::number(lightSourceOpticalPower));

    // if (measurementMode_index < 0 || measurementMode_index >= ui->comboBox->count())
    //     measurementMode_index = 0;
    // ui->comboBox->setCurrentIndex(measurementMode_index);

    ui->lineEdit_6->setText(QString::number(numberOfCyclesOfMeasurement));

    ui->lineEdit_7->setText(QString::number(cyclicMeasurementInterval_min));

    ui->lineEdit_8->setText(savePath);
}

void CtrlArea::saveSettings()
{
    bool ok;

    // QSettings settings;

    // quint64 acq_size = ui->lineEdit_9->text().toUInt(&ok);
    // if (ok)
    // {
    //     DC::INST()["acq_size"] = static_cast<quint64>(acq_size * MB);
    //     qDebug() << "acq_size: " << acq_size;
    // }

    double measureDistance_m = ui->lineEdit->text().toDouble(&ok);
    if (ok)
    {
        DC::INST()["measureDistance_m"] = measureDistance_m;
    }

    int spatialAccuracy_index = ui->comboBox_2->currentIndex();
    
    DC::INST()["spatialAccuracy_index"] = spatialAccuracy_index;
    // settings.setValue("spatialAccuracy_index", spatialAccuracy_index);

    double refractivity = ui->lineEdit_3->text().toDouble(&ok);
    if (ok)
    {
        
        DC::INST()["refractivity"] = refractivity;
        // settings.setValue("refractivity", refractivity);
    }

    double lightSourceOpticalPower = ui->lineEdit_4->text().toDouble(&ok);
    if (ok)
    {
        
        DC::INST()["lightSourceOpticalPower"] = lightSourceOpticalPower;
        // settings.setValue("lightSourceOpticalPower", lightSourceOpticalPower);
    }

    // int measurementMode_index = ui->comboBox->currentIndex();
    
    // DC::INST()["measurementMode_index"] = measurementMode_index;
    // settings.setValue("measurementMode_index", measurementMode_index);

    int numberOfCyclesOfMeasurement = ui->lineEdit_6->text().toInt(&ok);
    if (ok)
    {
        
        DC::INST()["numberOfCyclesOfMeasurement"] = numberOfCyclesOfMeasurement;
        // settings.setValue("numberOfCyclesOfMeasurement", numberOfCyclesOfMeasurement);
    }

    double cyclicMeasurementInterval_min = ui->lineEdit_7->text().toDouble(&ok);
    if (ok)
    {
        
        DC::INST()["cyclicMeasurementInterval_min"] = cyclicMeasurementInterval_min;
        // settings.setValue("cyclicMeasurementInterval_min", cyclicMeasurementInterval_min);
    }

    QString savePath = ui->lineEdit_8->text();
    if (QDir(savePath).exists())
        DC::INST()["savePath"] = savePath;
        // settings.setValue("savePath", savePath);
}

void CtrlArea::selectSavePath()
{
    QString savePath = QFileDialog::getExistingDirectory(this, QStringLiteral("选择保存路径..."),
        QDir::homePath(), QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
    // qWarning() << savePath;
    if (savePath.isEmpty() || !QDir(savePath).exists())
    {
        qWarning() << QString("Wrong path!");
        return ;
    }
    ui->lineEdit_8->setText(savePath);
    saveSettings();
}

void CtrlArea::btnViewSet(bool checked)
{
    ui->pushButton->setText(checked ? QStringLiteral("停止") : QStringLiteral("开始"));

    QList<QLineEdit *> allLineEdits = this->findChildren<QLineEdit *>();
    QList<QComboBox *> allComboBoxs = this->findChildren<QComboBox *>();
    for (auto& le : allLineEdits)
        le->setDisabled(checked);
    for (auto& cb : allComboBoxs)
        cb->setDisabled(checked);
    ui->toolButton->setDisabled(checked);
}

void CtrlArea::btnStartClicked(bool checked)
{
    if (checked)
    {
        bool _clear = false;
        // 验证参数有效性
        QString savePath = ui->lineEdit_8->text();
        if (savePath.isEmpty() || !QDir(savePath).exists()) {
            QMessageBox::warning(this, "错误", "保存路径无效!", QMessageBox::Ok);
            ui->pushButton->setChecked(false);
            return ;
        }
        if (QMessageBox::StandardButton::Yes == QMessageBox::information(this, 
            QStringLiteral("确认"), QStringLiteral("清除历史记录？"),
            QMessageBox::StandardButton::Yes, QMessageBox::StandardButton::No)) {
            // 清空历史记录
            _clear = true;
        }
        btnViewSet(true);
        CommIO::INST()->start(_clear);
    }
    else
    {
        CommIO::INST()->stop();
        btnViewSet(false);
    }

    emit signal_btnStartClicked(checked);
}
