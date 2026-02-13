#ifndef MW_H
#define MW_H

#include <QMainWindow>
#include <QDialog>

QT_BEGIN_NAMESPACE
namespace Ui { class MW; }
QT_END_NAMESPACE

class QTranslator;
class Configuration;
class CtrlDisplay;
class DialogAbout;
class QScrollArea;

class MW : public QMainWindow
{
    Q_OBJECT

public:
    MW(QWidget *parent = nullptr);
    ~MW();

private:
    Ui::MW *ui;
    QScrollArea *scrollArea;
    CtrlDisplay *ctrlDisplay;
    Configuration *configuration;
    QTranslator *appTranslator{nullptr};
    DialogAbout *about{nullptr};
    bool authorized{false};
 
    // 受保护的tab索引
    const int PROTECTED_TAB_INDEX = 1;
    // 密码 @todo 替换成其他方式
    const QString PROTECTED_TAB_PASSWD = "1111";

    void restartApplication();
    void blockPopup(bool show);

protected:
    // 事件拦截器
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void on_actionChinese_triggered();
    void on_actionEnglish_triggered();
};
#endif // MW_H
