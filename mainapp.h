#pragma once

#include <QApplication>

class MainApp : public QObject
{
public:
    MainApp(int &argc, char **argv);
    QApplication *getInst(){return app;};
    int exec();
    void setMainWidget(QWidget *w);
protected:
    bool eventFilter(QObject *obj, QEvent *event) override;
private:
    QWidget *mw{nullptr};
    QApplication *app;
};