#ifndef CTRLAREA_H
#define CTRLAREA_H

#include <QWidget>

namespace Ui {
class CtrlArea;
}

class CtrlArea : public QWidget
{
    Q_OBJECT

public:
    explicit CtrlArea(QWidget *parent = nullptr);
    ~CtrlArea();
    void setCaluSize(double size);

private:
    Ui::CtrlArea *ui;
    void loadSettings();
    void btnViewSet(bool checked);

private slots:
    void saveSettings();
    void selectSavePath();
    void btnStartClicked(bool checked);
    

signals:
    void signal_btnStartClicked(bool checked);
};

#endif // CTRLAREA_H
