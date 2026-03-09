#include "prograssbar.h"
#include "ui_prograssbar.h"
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QLCDNumber>
#include <QListWidget>
#include <QMouseEvent>
#include <qregexp.h>
#include "dc.h"
#include "commio.h"

PrograssBar::PrograssBar(const QString& styleForLcd, QWidget *parent) :
    QWidget(parent),
    ui(new Ui::PrograssBar)
{
    ui->setupUi(this);

    // 创建文件显示标签
    fileInfo = new QLabel(this);
    fileInfo->setAlignment(Qt::Alignment::enum_type::AlignLeft | Qt::Alignment::enum_type::AlignVCenter);
    fileInfo->raise();
    fileInfo->move(0, 0);
    fileInfo->hide();
    fileInfo->setStyleSheet(R"(
        QLabel {
            background-color: #88ffffff;
        }
    )");

    // 让整个 Widget 不处理鼠标事件，从而透传给底层的 ListWidgetItem
    // this->setAttribute(Qt::WA_TransparentForMouseEvents);

    ui->lcdNumber->setStyleSheet(styleForLcd);

    QHBoxLayout *hbox = new QHBoxLayout(ui->progressBar);
    hbox->setContentsMargins(0, 0, 0, 0);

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

    installEventFilter(this);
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
}

void PrograssBar::setEnterStatus(bool en)
{
    if (en)
    {
        // 处理进入逻辑
        fileInfo->setFixedSize(this->size());
        fileInfo->show();
        fileInfo->raise();
        fileInfo->setText(QString("数据文件: %1").arg(associatedFile.isEmpty()?"无":associatedFile));
    }
    else
    {
        // 处理离开逻辑
        fileInfo->hide();
    }
}


// // 在自定义的子 Widget 类中重写鼠标按下事件
// void PrograssBar::mousePressEvent(QMouseEvent *event) 
// {
//     switch (event->type())
//     {

//     }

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

void PrograssBar::selectNotify()
{
    if (associatedFile.isEmpty())
        return ;
    qDebug() << "选中! 当前数据文件: " << associatedFile;

    // debug 解析
    // QStringList splits;
    // for (int i = 0; i < 6; ++i)
    // {
    //     splits << QString("%1.split%2").arg(associatedFile).arg(i + 1);
    // }
    // CommIO::INST()->dataParser(splits);
    CommIO::INST()->commandStartSplitParse(QStringList() << associatedFile, false, true);
}
