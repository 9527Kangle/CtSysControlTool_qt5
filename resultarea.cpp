#include "resultarea.h"
// #include <QQuickWidget>
#include <QHBoxLayout>
#include <QLabel>
// #include <QQmlContext>
#include <QPushButton>
#include "qmltest.h"
#include "commio.h"

ResultArea::ResultArea(QWidget *parent)
    : QWidget{parent}
{

}

void ResultArea::slot_test(const QString& msg)
{
    qDebug() << msg;
}
