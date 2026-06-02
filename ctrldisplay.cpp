#include "ctrldisplay.h"
#include <QHBoxLayout>
#include "ctrlarea.h"
#include "statusarea.h"
#include "resultarea.h"
#include "commio.h"

namespace {
constexpr int kStatusCollapsedHeight = 200;
}

CtrlDisplay::CtrlDisplay(QWidget *parent)
    : QWidget{parent}
{
    resultArea = new ResultArea;
    statusArea = new StatusArea;
    ctrlArea = new CtrlArea;

    splitterLeft = new QSplitter(Qt::Vertical, this);
    splitterLeft->setObjectName(QStringLiteral("splitterChartsRecords"));
    splitterLeft->setHandleWidth(6);
    splitterLeft->setChildrenCollapsible(false);
    splitterLeft->addWidget(resultArea);
    splitterLeft->addWidget(statusArea);

    splitterMain = new QSplitter(Qt::Horizontal, this);
    splitterMain->setObjectName(QStringLiteral("splitterMain"));
    splitterMain->setHandleWidth(5);
    splitterMain->setChildrenCollapsible(false);
    splitterMain->addWidget(splitterLeft);
    splitterMain->addWidget(ctrlArea);

    auto *hbox = new QHBoxLayout(this);
    hbox->setContentsMargins(0, 0, 0, 0);
    hbox->addWidget(splitterMain);

    splitterMain->setStretchFactor(0, 1);
    splitterMain->setStretchFactor(1, 0);
    splitterLeft->setStretchFactor(0, 4);
    splitterLeft->setStretchFactor(1, 1);

    splitterMain->setSizes({900, 320});
    splitterLeft->setSizes({720, kStatusCollapsedHeight});
    savedLeftSizes_ = splitterLeft->sizes();

    statusArea->setMinimumHeight(120);
    setStatusMax(false);

    connect(statusArea, &StatusArea::clickedWhenMin, this, &CtrlDisplay::statusClickMax);
    connect(ctrlArea, &CtrlArea::signal_btnStartClicked, this, &CtrlDisplay::signal_btnStartClicked);
}

void CtrlDisplay::setCaluSize(double size)
{
    ctrlArea->setCaluSize(size);
}

void CtrlDisplay::setStatusMax(bool max)
{
    if (statusExpanded_ == max)
        return;
    statusExpanded_ = max;
    statusArea->setExpanded(max);

    const int total = qMax(kStatusCollapsedHeight + 200, splitterLeft->height());
    if (max) {
        savedLeftSizes_ = splitterLeft->sizes();
        splitterLeft->setSizes({0, total});
    } else {
        if (savedLeftSizes_.size() == 2 && savedLeftSizes_[0] > 80)
            splitterLeft->setSizes(savedLeftSizes_);
        else
            splitterLeft->setSizes({total - kStatusCollapsedHeight, kStatusCollapsedHeight});
    }
}

void CtrlDisplay::statusClickMax(bool isMax)
{
    setStatusMax(isMax);
}
