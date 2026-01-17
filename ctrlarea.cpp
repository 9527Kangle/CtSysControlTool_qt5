#include "ctrlarea.h"
#include "ui_ctrlarea.h"
#include <QSettings>
#include <QDir>
#include <QFileDialog>
#include <QMessageBox>
#include "commio.h"

CtrlArea::CtrlArea(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::CtrlArea)
{
    ui->setupUi(this);
    loadSettings();
    
    connect(ui->lineEdit, &QLineEdit::textChanged, this, &CtrlArea::saveSettings);
    connect(ui->comboBox_2, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &CtrlArea::saveSettings);
    connect(ui->lineEdit_3, &QLineEdit::textChanged, this, &CtrlArea::saveSettings);
    connect(ui->lineEdit_4, &QLineEdit::textChanged, this, &CtrlArea::saveSettings);
    connect(ui->comboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &CtrlArea::saveSettings);
    connect(ui->lineEdit_6, &QLineEdit::textChanged, this, &CtrlArea::saveSettings);
    connect(ui->lineEdit_7, &QLineEdit::textChanged, this, &CtrlArea::saveSettings);
    connect(ui->lineEdit_8, &QLineEdit::textChanged, this, &CtrlArea::saveSettings);

    connect(ui->toolButton, &QToolButton::clicked, this, &CtrlArea::selectSavePath);
    connect(ui->pushButton, &QPushButton::clicked, this, &CtrlArea::btnStartClicked);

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

    connect(CommIO::INST(), &CommIO::signalFsm2Idle, this, [&](CommIO::FSM_STEP lastStep){
        ui->pushButton->setChecked(false);
        btnViewSet(false);
    });
}

CtrlArea::~CtrlArea()
{
    delete ui;
}

void CtrlArea::setCaluSize(double size)
{
    quint64 _mb = size / MB;
    ui->lineEdit_9->setText(QString("%1").arg(_mb));
}

void CtrlArea::loadSettings()
{
    QSettings settings;
    // 测量距离
    double measureDistance_m = settings.value("measureDistance_m", 1.0f).toDouble();
    // 空间精度索引
    int spatialAccuracy_index = settings.value("spatialAccuracy_index", 0).toInt();
    // 折射率
    double refractivity = settings.value("refractivity", 0).toDouble();
    // 光源光功率
    double lightSourceOpticalPower = settings.value("lightSourceOpticalPower", 0).toDouble();
    // 测量模式索引
    int measurementMode_index = settings.value("measurementMode_index", 0).toInt();
    // 测量循环次数
    int numberOfCyclesOfMeasurement = settings.value("numberOfCyclesOfMeasurement", 1).toInt();
    // 测量循环间隔
    double cyclicMeasurementInterval_min = settings.value("cyclicMeasurementInterval_min", 1.0f).toDouble();
    // 保存路径
    QString savePath = settings.value("savePath", "").toString();

    ui->lineEdit->setText(QString::number(measureDistance_m));

    if (spatialAccuracy_index < 0 || spatialAccuracy_index >= ui->comboBox_2->count())
        spatialAccuracy_index = 0;
    ui->comboBox_2->setCurrentIndex(spatialAccuracy_index);

    ui->lineEdit_3->setText(QString::number(refractivity));

    ui->lineEdit_4->setText(QString::number(lightSourceOpticalPower));

    if (measurementMode_index < 0 || measurementMode_index >= ui->comboBox->count())
        measurementMode_index = 0;
    ui->comboBox->setCurrentIndex(measurementMode_index);

    ui->lineEdit_6->setText(QString::number(numberOfCyclesOfMeasurement));

    ui->lineEdit_7->setText(QString::number(cyclicMeasurementInterval_min));

    ui->lineEdit_8->setText(savePath);
}

void CtrlArea::saveSettings()
{
    bool ok;
    QSettings settings;

    double measureDistance_m = ui->lineEdit->text().toDouble(&ok);
    if (ok)
    {
        settings.setValue("measureDistance_m", measureDistance_m);
    }

    int spatialAccuracy_index = ui->comboBox_2->currentIndex();
    settings.setValue("spatialAccuracy_index", spatialAccuracy_index);

    double refractivity = ui->lineEdit_3->text().toDouble(&ok);
    if (ok)
    {
        settings.setValue("refractivity", refractivity);
    }

    double lightSourceOpticalPower = ui->lineEdit_4->text().toDouble(&ok);
    if (ok)
    {
        settings.setValue("lightSourceOpticalPower", lightSourceOpticalPower);
    }

    int measurementMode_index = ui->comboBox->currentIndex();
    settings.setValue("measurementMode_index", measurementMode_index);

    int numberOfCyclesOfMeasurement = ui->lineEdit_6->text().toInt(&ok);
    if (ok)
    {
        settings.setValue("numberOfCyclesOfMeasurement", numberOfCyclesOfMeasurement);
    }

    double cyclicMeasurementInterval_min = ui->lineEdit_7->text().toDouble(&ok);
    if (ok)
    {
        settings.setValue("cyclicMeasurementInterval_min", cyclicMeasurementInterval_min);
    }

    QString savePath = ui->lineEdit_8->text();
    if (QDir(savePath).exists())
        settings.setValue("savePath", savePath);
}

void CtrlArea::selectSavePath()
{
    QString savePath = QFileDialog::getExistingDirectory(this, tr("Select save path..."), 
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
    ui->pushButton->setText(checked ? tr("STOP") : tr("START"));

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
        // 验证参数有效性
        QString savePath = ui->lineEdit_8->text();
        if (savePath.isEmpty() || !QDir(savePath).exists()) {
            QMessageBox::warning(this, "错误", "保存路径无效!", QMessageBox::Ok);
            ui->pushButton->setChecked(false);
            return ;
        }
        btnViewSet(true);
        CommIO::INST()->start();
    }
    else
    {
        CommIO::INST()->stop();
        btnViewSet(false);
    }

    emit signal_btnStartClicked(checked);
}
