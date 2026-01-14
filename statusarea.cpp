#include "statusarea.h"
#include "iconhelper.h"
#include <QHBoxLayout>

RecordItem::RecordItem(const QString& msg)
{
    QLabel *tsLabel = new QLabel(msg, this);

}

StatusArea::StatusArea(QWidget *parent)
    : QWidget{parent}
{
    QHBoxLayout *hbox = new QHBoxLayout(this);
    hbox->setContentsMargins(0, 0, 0 ,0);
    statusList = new QListWidget;

    // 状态指示
    statusIndicator = new QLabel(tr("Ready"));
    statusIndicator->setAlignment(Qt::AlignmentFlag::AlignHCenter | Qt::AlignmentFlag::AlignTop);
    statusIndicator->setWordWrap(true);

    hbox->addWidget(statusList);
    hbox->addWidget(statusIndicator);
    hbox->setStretch(0, 85);
    hbox->setStretch(1, 15);

    installEventFilter(this);

    btnMax = new QPushButton(this);
    btnMax->setFixedSize(20, 20);
    btnMax->raise();
    int btn_margin = 1;
    btnMax->move(statusList->width() - btnMax->width() - btn_margin - 18, 
                    btn_margin);
    IconHelper::setIcon(btnMax, QChar(0xE616), 21);
    // connect(statusList, &QListWidget::customContextMenuRequested, )

    connect(btnMax, &QPushButton::clicked, this, &StatusArea::btnMaxClicked);

    // debug
    for (int i = 0; i < 100; ++i)
    {
        addItem(QString("test string %1").arg(i))
        ;
    } 
}   

void StatusArea::btnMaxClicked(bool checked)
{
    Q_UNUSED(checked);
    isMax = !isMax;
    IconHelper::setIcon(btnMax, isMax ? QChar(0xE61A) : QChar(0xE616), 21);
    emit clickedWhenMin(isMax);
}

void StatusArea::addItem(const QString& msg)
{
    RecordItem *recordItem = new RecordItem(msg);
    recordList.push_back(recordItem);
    QListWidgetItem *listWidgetItem = new QListWidgetItem(statusList);
    // 防止被压缩
    listWidgetItem->setSizeHint(recordItem->sizeHint()); 
    statusList->setItemWidget(listWidgetItem, recordItem);
    // 滚动到底部
    statusList->scrollToBottom();
    // 选中
    statusList->setCurrentItem(listWidgetItem);
}

bool StatusArea::eventFilter(QObject *obj, QEvent *event)
{
    // qDebug() << event->type();
    // if (event->type() == QEvent::MouseButtonPress)
    // {
    //     // QMouseEvent *mouseEvent = static_cast<QMouseEvent *>(event);
    //     emit clickedWhenMin();
    // }
    
    return QObject::eventFilter(obj, event);
}

void StatusArea::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (btnMax && statusList) {
        int btn_margin = 1;
        btnMax->move(statusList->width() - btnMax->width() - btn_margin - 18, 
                        btn_margin);
    }
}