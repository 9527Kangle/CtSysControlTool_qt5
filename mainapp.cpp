#include "mainapp.h"
#include <QWidget>
#include <QMouseEvent>
#include <QDebug>

MainApp::MainApp(int &argc, char **argv) : app(new QApplication(argc, argv))
{
    app->installEventFilter(this);
}

int MainApp::exec()
{
    return app->exec();
}

void MainApp::setMainWidget(QWidget *w)
{
    mw = w;
}

bool MainApp::eventFilter(QObject *obj, QEvent *event)
{
    return QObject::eventFilter(obj, event);
}