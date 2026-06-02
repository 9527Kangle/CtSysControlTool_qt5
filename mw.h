#ifndef MW_H
#define MW_H

#include <QMainWindow>
#include <QDialog>

QT_BEGIN_NAMESPACE
namespace Ui { class MW; }
QT_END_NAMESPACE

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
    DialogAbout *about{nullptr};
    bool authorized{false};

    const int PROTECTED_TAB_INDEX = 1;
    const QString PROTECTED_TAB_PASSWD = "1111";

    void blockPopup(bool show);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
};
#endif // MW_H
