#include "mw.h"
#include "./ui_mw.h"
#include "config.h"
#include <QTabBar>
#include <QMouseEvent>
#include <QInputDialog>
#include <QMessageBox>
#include <QHBoxLayout>
#include <QTranslator>
#include <QSettings>
#include <QFile>
#include <QProcess>
#include <QThread>
#include <QScrollArea>
#include "ctrldisplay.h"
#include "configuration.h"
#include "dialogabout.h"
#include "commio.h"
#include <QLabel>
#include "config.h"
#include "dc.h"
#include "logBridge.h"

MW::MW(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MW)
{
    ui->setupUi(this);
    // setMinimumWidth(1000);
    setMinimumSize(1500, 1000);

    // title
    setWindowTitle(tr("CTSysControlTool"));

    // Version
    QLabel *versionLabel = new QLabel(this);
    versionLabel->setText(QString("Ver %1, Build-time %2 %3, Type %4")
                          .arg(CMAKE_BUILD_VERSION)
                          .arg(CMAKE_BUILD_DATE).arg(CMAKE_BUILD_TIME)
                          .arg(CMAKE_BUILD_TYPE));
    versionLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    versionLabel->setContentsMargins(0, 0, 2, 0);
    ui->statusbar->addPermanentWidget(versionLabel);

    // protected icon
    ui->tabWidget->setTabIcon(1, QIcon(":/res/icons/LOCKUP.ICO"));

    // 给tabBar安装拦截器
    if (QTabBar *tabBar = ui->tabWidget->findChild<QTabBar *>())
    {
        tabBar->installEventFilter(this);
    }
    
    // 添加tabWidget内容
    ctrlDisplay = new CtrlDisplay;
    QHBoxLayout *hbox = new QHBoxLayout(ui->tabWidget->widget(0));
    hbox->setContentsMargins(0, 0, 0, 0);
    hbox->addWidget(ctrlDisplay);

    

    configuration = new Configuration;
    // c(ui->tabWidget->widget(1));
    // hbox2->setContentsMargins(0, 0, 0, 0);
    // hbox2->addWidget(configuration);
    configuration->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    scrollArea = new QScrollArea();

    scrollArea->setWidget(configuration);
    // 禁用横向滚动条，开启纵向滚动条
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    // 宽度自适应
    scrollArea->setWidgetResizable(true);
    scrollArea->viewport()->installEventFilter(this);


    QHBoxLayout *hbox2 = new QHBoxLayout(ui->tabWidget->widget(1));
    hbox2->setContentsMargins(0, 0, 0, 0);
    hbox2->addWidget(scrollArea);

    connect(ui->actionAbout, &QAction::triggered, this, [&](){
        if (!about)
        {
            about = new DialogAbout;
        }
        about->exec(); // 模态展示
    });
    connect(ctrlDisplay, &CtrlDisplay::signal_btnStartClicked, this, [&](bool start){
        ui->tabWidget->setTabEnabled(1, !start);
    });

    connect(CommIO::INST(), &CommIO::signalFsm2Idle, this, [&](CommIO::FSM_STEP lastStep, const QString& errMsg){
        ui->tabWidget->setTabEnabled(1, true);
    });

    connect(CommIO::INST(), &CommIO::signalFsmStep, this,
    [&](CommIO::FSM_STEP newStep, CommIO::FSM_STEP oldStep, quint64 curCycle, quint64 curGroup)
    {
        ui->statusbar->showMessage(QString("第 %1 轮 %2 组 %3")
            .arg(curCycle)
            .arg(curGroup)
            .arg(CommIO::StepToString(newStep)));
        if (newStep == CommIO::FSM_STEP::DATAHANDLE_XFER)
        {
            // QMessageBox::information(this, "", "数据处理中", QMessageBox::NoButton);
            blockPopup(true);
        }
        else
        {
            blockPopup(false);
        }
    });

    // 计算采集尺寸
    connect(configuration, &Configuration::signalCaluSize, this, [&](double size)
    {
        ctrlDisplay->setCaluSize(size);
    });

    // 安装log管理器
    connect(LogBridge::INST(), &LogBridge::newLog, this, [&](const QString& log){
        ui->textBrowser->append(log);
        // 日志数量过多时清理，防止内存占用过大
        if (ui->textBrowser->document()->blockCount() > 1000) {
            ui->textBrowser->clear();
        }
    });
}

void MW::blockPopup(bool show)
{   
    static QDialog *topDlg = nullptr;
    if (show)
    {
        if (!topDlg)
        {
            topDlg = new QDialog(); 
            topDlg->setWindowTitle("数据处理中");
            topDlg->resize(200, 0);
            // Qt::Window 是基础标志，Qt::WindowStaysOnTopHint 确保置顶
            topDlg->setWindowFlags(Qt::Window | Qt::WindowStaysOnTopHint);

            // 设置属性：关闭时自动释放内存（非常重要，因为没法手动 delete）
            topDlg->setAttribute(Qt::WA_DeleteOnClose);

            // 使用 show() 而不是 exec()
            // show() 不会阻塞主 UI 线程，用户仍可以操作主界面
            topDlg->show();
        }
    }
    else
    {
        if (topDlg)
        {
            delete topDlg;
            topDlg = nullptr;
        }
    }
}


MW::~MW()
{
    delete ui;
}

bool MW::eventFilter(QObject *watched, QEvent *event)
{
    // if (!CommIO::INST()->loadingDlgGet()->isHidden())
    // {
    //     CommIO::INST()->showLoadingDlgParser(true);
    //     return false;
    // }


    if (watched == scrollArea->viewport() && event->type() == QEvent::Resize)
    {
        configuration->setMinimumWidth(
            scrollArea->viewport()->width());
    }

    QTabBar *tabBar = ui->tabWidget->findChild<QTabBar *>();
    if (watched == tabBar && event->type() == QEvent::MouseButtonPress)
    {
        QMouseEvent *mouseEvent = static_cast<QMouseEvent *>(event);
        int targetIndex = tabBar->tabAt(mouseEvent->pos());
        if (PROTECTED_TAB_INDEX == targetIndex)
        {
            if (targetIndex == ui->tabWidget->currentIndex())
            {
               goto __end;
            }
            bool ok;
            QString text;
            if (!authorized)
            {
                text = QInputDialog::getText(this, 
                    tr("Authentication"), 
                    tr("Enter the administrator password to access this page:"),
                    QLineEdit::Password,
                    PROTECTED_TAB_PASSWD /** @todo 替换成空 */, &ok);
            }
            if (authorized || (ok && PROTECTED_TAB_PASSWD == text))
            {
                if (!authorized)
                {
                    authorized = true;
                    ui->tabWidget->setTabIcon(1, QIcon());
                }
                ui->tabWidget->setCurrentIndex(targetIndex);
            }
            else
            {
                if (ok)
                {
                    QMessageBox::warning(this, tr("ERROR"), tr("Incorrect password~!"));
                }
            }

            return true;
        }
    }
__end:
    return QMainWindow::eventFilter(watched, event);
}

void MW::on_actionChinese_triggered()
{
    DC::INST()["language"] = QString("zh_CN");
    DC::INST().sync();
    // QSettings settings;
    // settings.setValue("language", "zh_CN");
    // settings.sync();
    restartApplication();
}


void MW::on_actionEnglish_triggered()
{
    DC::INST()["language"] = QString("en_US");
    DC::INST().sync();
    // QSettings settings;
    // settings.setValue("language", "en_US");
    // settings.sync();
    restartApplication();
}

void MW::restartApplication()
{
    extern void mainRestartApplication();
    mainRestartApplication();
    // // 获取当前应用程序的可执行文件路径
    // QString applicationPath = QCoreApplication::applicationFilePath();
    
    // // TODO 准备参数（如果有的话，通常是空的）
    // QStringList arguments; 

    // // 启动新实例（Start Detached）
    // // QProcess::startDetached 会启动一个新的独立进程，然后立即返回。
    // // 这保证了当前进程可以安全退出而不影响新进程。
    // if (QProcess::startDetached(applicationPath, arguments)) 
    // {
    //     qDebug() << "Successfully started new application instance.";
    // } 
    // else 
    // {
    //     qDebug() << "ERROR: Failed to start new application instance!";
    // }

    // // QThread::msleep(100);

    // // 退出当前应用程序实例
    // // Qt 事件循环会立即停止，程序关闭。
    // QCoreApplication::quit();
}
