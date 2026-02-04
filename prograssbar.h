#ifndef PROGRASSBAR_H
#define PROGRASSBAR_H

#include <QWidget>

namespace Ui {
class PrograssBar;
}

class PrograssBar : public QWidget
{
    Q_OBJECT

public:
    explicit PrograssBar(const QString& styleForLcd, QWidget *parent = nullptr);
    ~PrograssBar();
    void setProgress(int cycle, int group, int p);

private:
    Ui::PrograssBar *ui;
};

#endif // PROGRASSBAR_H
