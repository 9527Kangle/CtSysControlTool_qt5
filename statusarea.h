#ifndef STATUSAREA_H
#define STATUSAREA_H

#include <QWidget>
#include <QListWidget>
#include <QLabel>
#include <QMouseEvent>
#include <QToolButton>
#include <QList>

class PrograssBar;

class RecordItem : public QWidget
{
public:
    RecordItem(const QString& msg);
};

class StatusArea : public QWidget
{
    Q_OBJECT
public:
    explicit StatusArea(QWidget *parent = nullptr);
    void setExpanded(bool expanded);

private:
    QListWidget *statusList{nullptr};
    QToolButton *btnToggle{nullptr};
    QLabel *headerTitle{nullptr};
    bool isMax{false};
    QList<PrograssBar*> recordList;

    void addItem(int cycle);
    void setCurItem(int cycle, int group, int p);
    void clear();
    PrograssBar *getCurItem();
    void updateToggleAppearance();

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;

signals:
    void clickedWhenMin(bool isMax);

private slots:
    void onToggleClicked(bool checked);
};

#endif // STATUSAREA_H
