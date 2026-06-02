#include "resultarea.h"
#include <QVBoxLayout>
#include "plotDirect.h"

ResultArea::ResultArea(QWidget *parent)
    : QWidget{parent}
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    directPlot = new PlotDirect(this);
    layout->addWidget(directPlot);
}

void ResultArea::slot_test(const QString& msg)
{
    Q_UNUSED(msg);
}
