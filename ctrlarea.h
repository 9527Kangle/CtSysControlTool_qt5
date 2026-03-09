#ifndef CTRLAREA_H
#define CTRLAREA_H

#include <QWidget>

namespace Ui {
class CtrlArea;
}

class ThreadSplitting;

class CtrlArea : public QWidget
{
    Q_OBJECT

public:
    explicit CtrlArea(QWidget *parent = nullptr);
    ~CtrlArea();
    void setCaluSize(double size);

private:
    enum TLS_STATUS {
        TS_UNKNOWN,
        TS_ON,
        TS_OFF,
    };
    Ui::CtrlArea *ui;
    // ThreadSplitting *thrSplitting{nullptr};
    void loadSettings();
    void btnViewSet(bool checked);
    void setTLSStatus(TLS_STATUS st);

private slots:
    void saveSettings();
    void selectSavePath();
    void btnStartClicked(bool checked);
    

signals:
    void signal_btnStartClicked(bool checked);
};

#endif // CTRLAREA_H
