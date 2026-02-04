#ifndef STATUSAREA_H
#define STATUSAREA_H

#include <QWidget>
#include <QListWidget>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QList>

class PrograssBar;

/// @class 记录项
/// @todo 
class RecordItem : public QWidget
{
public:
    RecordItem(const QString& msg);
};

/// @class 状态区域
class StatusArea : public QWidget
{
    Q_OBJECT
public:
    // enum StatusEnum
    // {
    //     StatusIdle, 
    //     Status
    // };
    explicit StatusArea(QWidget *parent = nullptr);


private:
    QListWidget *statusList;
    // QLabel *statusIndicator;
    // QWidget *wMax;
    QPushButton *btnMax;
    // QLabel *lbMax;
    bool isMax{false};
    QList<PrograssBar*> recordList;

    void addItem(int cycle);
    void setCurItem(int cycle, int group, int p);
    void clear();
    PrograssBar *getCurItem();

protected:
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;

signals:
    void clickedWhenMin(bool isMax);

private slots:
    void btnMaxClicked(bool checked);
};

#endif // STATUSAREA_H
