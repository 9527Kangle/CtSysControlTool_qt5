#ifndef PROGRASSBAR_H
#define PROGRASSBAR_H

#include <QWidget>
#include <qvector.h>

class QLabel;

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
    void setAssociatedFile(const QString& af) { associatedFile = af; };
    void setEnterStatus(bool en);
    void selectNotify();

private:
    Ui::PrograssBar *ui;
    QString associatedFile;
    QLabel *fileInfo;

    // bool eventFilter(QObject *watched, QEvent *event);

protected:

    // void mousePressEvent(QMouseEvent *event) override;
};

#endif // PROGRASSBAR_H
