#ifndef CTRLDISPLAY_H
#define CTRLDISPLAY_H

#include <QWidget>
#include <QSplitter>
// #include <QPushButton>

class CtrlArea;
class StatusArea;
class ResultArea;

class CtrlDisplay : public QWidget
{
    Q_OBJECT
public:
    explicit CtrlDisplay(QWidget *parent = nullptr);
    void setCaluSize(double size);

private:
    CtrlArea *ctrlArea;
    StatusArea *statusArea;
    ResultArea *resultArea;
    // QSplitter *splitterLeft;

    void setStatusMax(bool max);

signals:
    void signal_btnStartClicked(bool start);

private slots:
    void statusClickMax(bool isMax);
};

#endif // CTRLDISPLAY_H
