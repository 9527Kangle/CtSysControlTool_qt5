#include "prograssbar.h"
#include "ui_prograssbar.h"
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QLCDNumber>
#include <QListWidget>
#include "dc.h"
#include "commio.h"

PrograssBar::PrograssBar(const QString& styleForLcd, QWidget *parent) :
    QWidget(parent),
    ui(new Ui::PrograssBar)
{
    ui->setupUi(this);

    // // 创建文件显示标签
    // fileInfo = new QLabel(this);
    // fileInfo->setFixedSize(this->size().width() + 50, this->size().height());
    // // fileInfo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    // fileInfo->setAlignment(Qt::Alignment::enum_type::AlignLeft);
    // fileInfo->raise();
    // fileInfo->move(0, 0);
    // fileInfo->setText("1-----------------------------2");

    // 让整个 Widget 不处理鼠标事件，从而透传给底层的 ListWidgetItem
    this->setAttribute(Qt::WA_TransparentForMouseEvents);

    ui->lcdNumber->setStyleSheet(styleForLcd);

    QHBoxLayout *hbox = new QHBoxLayout(ui->progressBar);
    hbox->setContentsMargins(0, 0, 0, 0);
//    int curRange = 0;
    // 
    // QProgressBar *xx;
    // xx->setValue()
    // xx
    // xx->ra

    auto _addItem = [&](const QString& t)
    {
        QLabel *lb = new QLabel(t);
        lb->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        lb->setAlignment(Qt::Alignment::enum_type::AlignHCenter | Qt::Alignment::enum_type::AlignVCenter);
        lb->setStyleSheet(R"(
            background-color: transparent; border: none;
        )");
        hbox->addWidget(lb);
    };

    for (int i = CommIO::FSM_STEP::UNINIT + 1; i < CommIO::FSM_STEP::MAX; ++i)
    {
        _addItem(CommIO::StepToString(static_cast<CommIO::FSM_STEP>(i)));
    }
    // qDebug() << "--range: " <<  hbox->count();
    ui->progressBar->setRange(0, hbox->count());
}

PrograssBar::~PrograssBar()
{
    delete ui;
}

void PrograssBar::setProgress(int cycle, int group, int p)
{
    ui->lcdNumber->display(QString::asprintf("%02d", cycle));
    ui->lcdNumber_2->display(QString::asprintf("%02d", group));
    ui->progressBar->setValue(p);
    // qDebug() << "--value: " <<  ui->progressBar->value();
}


// // 在自定义的子 Widget 类中重写鼠标按下事件
// void PrograssBar::mousePressEvent(QMouseEvent *event) 
// {
//     // 1. 找到该 Widget 所在的 QListWidget
//     QListWidget *listPtr = qobject_cast<QListWidget*>(this->parentWidget()->parentWidget());
    
//     if (listPtr) 
//     {
//         // 2. 找到该 Widget 对应的 QListWidgetItem 并设为选中
//         QListWidgetItem *item = listPtr->itemAt(this->pos());
//         listPtr->setCurrentItem(item);
//     }
    
//     // 3. 继续执行原有的事件流（保证子控件可能有的逻辑）
//     QWidget::mousePressEvent(event);
// }
