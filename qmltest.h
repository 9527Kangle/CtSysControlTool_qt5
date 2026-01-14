#ifndef QMLTEST_H
#define QMLTEST_H

#include <QWidget>

namespace Ui {
class QMLTest;
}

class QMLTest : public QWidget
{
    Q_OBJECT

public:
    explicit QMLTest(QWidget *parent = nullptr);
    ~QMLTest();

private:
    Ui::QMLTest *ui;
};

#endif // QMLTEST_H
