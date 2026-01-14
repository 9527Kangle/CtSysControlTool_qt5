#include "qmltest.h"
#include "ui_qmltest.h"

QMLTest::QMLTest(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::QMLTest)
{
    ui->setupUi(this);
    ui->quickWidget->setSource(QUrl("qrc:/res/qml/qmlts.qml"));
}

QMLTest::~QMLTest()
{
    delete ui;
}
