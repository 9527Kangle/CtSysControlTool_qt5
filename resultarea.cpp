#include "resultarea.h"
// #include <QQuickWidget>
#include <QHBoxLayout>
#include <QLabel>
// #include <QQmlContext>
#include <QPushButton>
#include <QTabWidget>
#include "qmltest.h"
#include "commio.h"
// #include "plotFFT.h"
#include "plotDirect.h"

ResultArea::ResultArea(QWidget *parent)
    : QWidget{parent}
{
    QHBoxLayout *hbox = new QHBoxLayout(this);
    hbox->setContentsMargins(0, 0, 0, 0);

    directPlot = new PlotDirect();

    QTabWidget *tw = new QTabWidget();
    hbox->addWidget(tw);
    tw->setTabPosition(QTabWidget::TabPosition::South);
    tw->addTab(directPlot, "数据直接显示RAW");
}

void ResultArea::slot_test(const QString& msg)
{
    qDebug() << msg;
}
