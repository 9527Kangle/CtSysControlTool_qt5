#include "dialogabout.h"
#include "ui_dialogabout.h"
#include "config.h"
#include <QFile>

DialogAbout::DialogAbout(QWidget *parent)
    : QDialog(nullptr)
    , ui(new Ui::DialogAbout)
{
    setWindowFlag(Qt::WindowMaximizeButtonHint, false);
    setWindowFlag(Qt::WindowMinimizeButtonHint, false);
    
    ui->setupUi(this);
    ui->label_18->setText(CMAKE_BUILD_TYPE);
    ui->label_11->setText(CMAKE_BUILD_VERSION);
    ui->label_15->setText(CMAKE_BUILD_DATE " " CMAKE_BUILD_TIME);

    QFile f("release_notes.txt");
    if (f.open(QFile::ReadOnly | QFile::Text))
    {
        QByteArray ba = f.readAll();
        ui->textBrowser->setText(QString::fromUtf8(ba));
    }
}

DialogAbout::~DialogAbout()
{
    delete ui;
}
