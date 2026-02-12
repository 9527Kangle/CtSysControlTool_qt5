#include "ctrldisplay.h"
#include <QSplitter>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include "ctrlarea.h"
#include "statusarea.h"
#include "resultarea.h"
#include "commio.h"

CtrlDisplay::CtrlDisplay(QWidget *parent)
    : QWidget{parent}
{
    // 创建自定义组件
    resultArea = new ResultArea;
    statusArea = new StatusArea;
    
    
    ctrlArea = new CtrlArea;

    // 添加水平splitter
    QHBoxLayout *hbox = new QHBoxLayout(this);
    hbox->setContentsMargins(0,0,0,0);
    QSplitter *splitter = new QSplitter(Qt::Horizontal);
    hbox->addWidget(splitter);

    

    // 左区添加
    QWidget *widgetLeft = new QWidget;
    // resultArea->setStyleSheet("background-color: rgb(170, 0, 0);"); // debug

    // splitterLeft = new QSplitter(Qt::Orientation::Vertical);
    // splitterLeft->addWidget(resultArea);
    // splitterLeft->addWidget(statusArea);

    
    QVBoxLayout *vbox = new QVBoxLayout(widgetLeft);
    vbox->setContentsMargins(0,0,0,0);
    vbox->addWidget(resultArea);
    vbox->addWidget(statusArea);
    vbox->setStretch(0, 80);
    vbox->setStretch(1, 20);

    splitter->addWidget(widgetLeft);
    splitter->addWidget(ctrlArea);

    // 设置比例
    QList<int> sizes;
    sizes << 600 << 70;
    splitter->setSizes(sizes);

    setStatusMax(false);

    // 连接信号槽
    connect(statusArea, &StatusArea::clickedWhenMin, this, &CtrlDisplay::statusClickMax);
    // 信号向上传递
    connect(ctrlArea, &CtrlArea::signal_btnStartClicked, this, [&](bool start){
        emit signal_btnStartClicked(start);
    });


}

void CtrlDisplay::setCaluSize(double size)
{
    ctrlArea->setCaluSize(size);
}

void CtrlDisplay::setStatusMax(bool max)
{
    if (max)
    {
        statusArea->setMaximumHeight(1000000);
        statusArea->setSizePolicy(QSizePolicy::Policy::Preferred, QSizePolicy::Policy::Expanding);
        resultArea->hide();
    }
    else
    {
        statusArea->setMaximumHeight(200);
        statusArea->setSizePolicy(QSizePolicy::Policy::Preferred, QSizePolicy::Policy::Preferred);
        resultArea->show();
    }
}

void CtrlDisplay::statusClickMax(bool isMax)
{
    setStatusMax(isMax);
}


