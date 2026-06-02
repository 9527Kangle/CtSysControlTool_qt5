#include "statusarea.h"
#include <QFrame>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include "commio.h"
#include <QList>
#include "prograssbar.h"
#include "commio_xdma.h"

RecordItem::RecordItem(const QString& msg)
{
    QLabel *tsLabel = new QLabel(msg, this);
    QHBoxLayout *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(tsLabel);
    setLayout(layout);
}

StatusArea::StatusArea(QWidget *parent)
    : QWidget{parent}
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto *header = new QWidget(this);
    header->setObjectName(QStringLiteral("statusAreaHeader"));
    header->setFixedHeight(32);
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(8, 0, 6, 0);
    headerLayout->setSpacing(6);

    headerTitle = new QLabel(QStringLiteral("测量记录"), header);
    headerTitle->setObjectName(QStringLiteral("statusAreaTitle"));

    btnToggle = new QToolButton(header);
    btnToggle->setObjectName(QStringLiteral("statusAreaToggle"));
    btnToggle->setCheckable(true);
    btnToggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    btnToggle->setAutoRaise(true);
    btnToggle->setFocusPolicy(Qt::NoFocus);
    updateToggleAppearance();

    headerLayout->addWidget(headerTitle);
    headerLayout->addStretch(1);
    headerLayout->addWidget(btnToggle);

    statusList = new QListWidget(this);
    statusList->setObjectName(QStringLiteral("statusRecordList"));
    statusList->setFrameShape(QFrame::NoFrame);

    root->addWidget(header);
    root->addWidget(statusList, 1);

    connect(btnToggle, &QToolButton::toggled, this, &StatusArea::onToggleClicked);

    installEventFilter(this);

    static quint64 lastCycle = -1;
    static quint64 lastGroup = -1;
    connect(CommIO::INST(), &CommIO::signalFsmStep, this,
    [&](CommIO::FSM_STEP newStep, CommIO::FSM_STEP oldStep, quint64 curCycle, quint64 curGroup)
    {
        if (lastCycle != curCycle || lastGroup != curGroup || !getCurItem())
        {
            lastCycle = curCycle;
            lastGroup = curGroup;
            addItem(static_cast<int>(curCycle));
        }
        setCurItem(static_cast<int>(curCycle), static_cast<int>(curGroup), static_cast<int>(newStep));
    });

    connect(CommIO::INST(), &CommIO::signalFsm2Idle, this,
    [&](CommIO::FSM_STEP, const QString&)
    {
        lastCycle = -1;
    });

    connect(CommIO::INST(), &CommIO::signalStart, this, [&](bool c)
    {
        if (c)
            clear();
    });

    connect(CommIO::INST()->getXDMAClient(), &XDMAClient::signalXferComplete, this,
    [&](bool succ, const QString& fullFile)
    {
        if (!succ)
            return;
        if (auto pb = getCurItem())
            pb->setAssociatedFile(fullFile);
    });

    connect(statusList, &QListWidget::currentItemChanged, this,
    [&](QListWidgetItem *current, QListWidgetItem *)
    {
        if (auto pb = static_cast<PrograssBar *>(statusList->itemWidget(current)))
            pb->selectNotify();
    });
}

void StatusArea::setExpanded(bool expanded)
{
    if (isMax == expanded)
        return;
    btnToggle->blockSignals(true);
    btnToggle->setChecked(expanded);
    btnToggle->blockSignals(false);
    isMax = expanded;
    updateToggleAppearance();
}

void StatusArea::updateToggleAppearance()
{
    if (isMax) {
        btnToggle->setText(QStringLiteral("收起"));
        btnToggle->setArrowType(Qt::DownArrow);
        btnToggle->setToolTip(QStringLiteral("收起测量记录，恢复波形显示"));
    } else {
        btnToggle->setText(QStringLiteral("展开"));
        btnToggle->setArrowType(Qt::UpArrow);
        btnToggle->setToolTip(QStringLiteral("展开测量记录，查看更多轮次详情"));
    }
}

void StatusArea::onToggleClicked(bool checked)
{
    isMax = checked;
    updateToggleAppearance();
    emit clickedWhenMin(isMax);
}

void StatusArea::addItem(int cycle)
{
    QVector<QString> _colors = {
        "red", "blue", "green", "yellow", "white", "black"
    };
    cycle %= _colors.size();
    auto *recordItem = new PrograssBar(
        QString("QLCDNumber { color: blue ; background-color: %1; }").arg(_colors[cycle]));

    recordList.push_back(recordItem);
    auto *listWidgetItem = new QListWidgetItem(statusList);
    listWidgetItem->setSizeHint(recordItem->sizeHint());
    statusList->setItemWidget(listWidgetItem, recordItem);
    statusList->scrollToBottom();
    statusList->setCurrentItem(listWidgetItem);
    recordItem->installEventFilter(this);
}

void StatusArea::setCurItem(int cycle, int group, int p)
{
    PrograssBar *pb = recordList.isEmpty() ? nullptr : recordList.last();
    if (!pb)
        return;
    pb->setProgress(cycle, group, p);
}

PrograssBar *StatusArea::getCurItem()
{
    return recordList.isEmpty() ? nullptr : recordList.last();
}

void StatusArea::clear()
{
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
                pb->setEnterStatus(true);
            else if (event->type() == QEvent::Leave)
                pb->setEnterStatus(false);
            break;
        }
    }
    return QObject::eventFilter(obj, event);
}
