#include "statusarea.h"
#include "iconhelper.h"
#include <QHBoxLayout>
#include "commio.h"
#include <QTimer>
#include <QList>
#include "prograssbar.h"
#include "commio.h"
#include "commio_xdma.h"

RecordItem::RecordItem(const QString& msg)
{
    QLabel *tsLabel = new QLabel(msg, this);
    // tsLabel->setWordWrap(true);

    QHBoxLayout *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(tsLabel);

    setLayout(layout);
}

StatusArea::StatusArea(QWidget *parent)
    : QWidget{parent}
{
    QHBoxLayout *hbox = new QHBoxLayout(this);
    hbox->setContentsMargins(0, 0, 0 ,0);
    statusList = new QListWidget;

    // 状态指示
    // statusIndicator = new QLabel(tr("Ready"));
    // statusIndicator->setObjectName("statusIndicator");
    // statusIndicator->setAlignment(Qt::AlignmentFlag::AlignLeft | Qt::AlignmentFlag::AlignVCenter);
    // statusIndicator->setWordWrap(true);

    hbox->addWidget(statusList);
    // hbox->addWidget(statusIndicator);
    // hbox->setStretch(0, 80);
    // hbox->setStretch(1, 20);

    installEventFilter(this);

    btnMax = new QPushButton(tr("Expand"), this);
    // btnMax->setStyleSheet("background-color: transparent;");
    // btnMax->setFixedSize(20, 20);
    // btnMax->setFixedSize(60, 60);
    btnMax->setFixedWidth(78);
    btnMax->raise();
    int btn_margin = 1;
    // btnMax->move(statusList->width() - btnMax->width() - btn_margin - 18, 
    //                 btn_margin - 20);
    // IconHelper::setIcon(btnMax, QChar(0xE616), 21);
#if 0
    lbMax = new QLabel("展开", this);
    lbMax->setAlignment(Qt::AlignLeft);
    lbMax->setFixedSize(30, 20);

    QHBoxLayout *_wh = new QHBoxLayout();
    _wh->setContentsMargins(0,0,0,0);
    wMax = new QWidget();
    wMax->setLayout(_wh);
    wMax->setFixedSize(50, 20);
    _wh->addWidget(btnMax);
    _wh->addWidget(lbMax);
    wMax->raise();
    int btn_margin = 1;
    wMax->move(statusList->width() - wMax->width() - btn_margin - 18 - 30, 
                    btn_margin);
#endif
    connect(btnMax, &QPushButton::clicked, this, &StatusArea::btnMaxClicked);

    //TODO test
    // QTimer *ts = new QTimer(this);
    // ts->setSingleShot(true);
    // ts->start(1000);
    // connect(ts, &QTimer::timeout, this, [&](){
    //     btnMax->setChecked(true);
    //     btnMaxClicked(true);
    // });
    

    // debug
    // for (int i = 0; i < 100; ++i)
    // {
    //     addItem(QString("test string %1").arg(i))
    //     ;
    // } 

    static quint64 lastCycle = -1;
    static quint64 lastGroup = -1;
    connect(CommIO::INST(), &CommIO::signalFsmStep, this,
    [&](CommIO::FSM_STEP newStep, CommIO::FSM_STEP oldStep, quint64 curCycle, quint64 curGroup)
    {
        if (lastCycle != curCycle || lastGroup != curGroup || !getCurItem())
        {
            lastCycle = curCycle;
            lastGroup = curGroup;
            addItem(curCycle);
        }

        setCurItem(curCycle, curGroup, (int)newStep);
    });

    connect(CommIO::INST(), &CommIO::signalFsm2Idle, this,
    [&](CommIO::FSM_STEP lastStep, const QString& errMsg)
    {
        // 重置记录
        lastCycle = -1;
    });

    connect(CommIO::INST(), &CommIO::signalStart, this,
    [&](bool c)
    {
        if (c)
            clear();
    });

    // 单轮采集完成
    connect(CommIO::INST()->getXDMAClient(), &XDMAClient::signalXferComplete, this, [&](bool succ, const QString& fullFile)
    {
        if (!succ)
            return ;

        if (auto pb = getCurItem())
        {
            pb->setAssociatedFile(fullFile);
        }
    });

    // item选中
    connect(statusList, &QListWidget::currentItemChanged, this, 
    [&](QListWidgetItem *current, QListWidgetItem *previous){
        if (PrograssBar *pb = static_cast<PrograssBar *>(statusList->itemWidget(current)))
        {
            pb->selectNotify();
        }
    });
}   

void StatusArea::btnMaxClicked(bool checked)
{
    Q_UNUSED(checked);
    isMax = !isMax;
    if (isMax)
        btnMax->setText(QString("⬇️%1").arg(tr("Fold")));
    else
        btnMax->setText(QString("⬆️%1").arg(tr("Expand")));
    
    // IconHelper::setIcon(btnMax, isMax ? QChar(0xE61A) : QChar(0xE616), 21);
    // lbMax->setText(checked ? "折叠" : "展开");
    emit clickedWhenMin(isMax);
}

void StatusArea::addItem(int cycle)
{
    QVector<QString> _colors = {
        "red", "blue", "green", "yellow", "white", "black"
    };
    cycle %= _colors.size();
    PrograssBar *recordItem = new PrograssBar(QString("QLCDNumber { color: blue ; background-color: %1; }").arg(_colors[cycle]));
    
    // RecordItem *recordItem = new RecordItem(msg);
    recordList.push_back(recordItem);
    QListWidgetItem *listWidgetItem = new QListWidgetItem(statusList);
    // 防止被压缩
    listWidgetItem->setSizeHint(recordItem->sizeHint()); 
    statusList->setItemWidget(listWidgetItem, recordItem);
    // 滚动到底部
    statusList->scrollToBottom();
    // 选中
    statusList->setCurrentItem(listWidgetItem);

    // 安装过滤
    recordItem->installEventFilter(this);
}

void StatusArea::setCurItem(int cycle, int group, int p)
{
    PrograssBar *pb = recordList.last();
    if (!pb)
        return ;
    pb->setProgress(cycle, group, p);
}

PrograssBar *StatusArea::getCurItem()
{
    if (recordList.isEmpty())
        return nullptr;
    return recordList.last();
}

void StatusArea::clear()
{
    // 自动delete
    recordList.clear();
    statusList->clear();
}

bool StatusArea::eventFilter(QObject *obj, QEvent *event)
{
    for (auto& pb : recordList)
    {
        if (pb == obj)
        {
            if (event->type() == QEvent::Enter) 
            {
                pb->setEnterStatus(true);
            } 
            else if (event->type() == QEvent::Leave) 
            {
                pb->setEnterStatus(false);
            }
            break;
        }
    }
    
    return QObject::eventFilter(obj, event);
}

void StatusArea::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (btnMax && statusList) {
        int btn_margin = 1;
        btnMax->move(statusList->width() - btnMax->width() - btn_margin - 2, 
                        btn_margin);
    }
}
