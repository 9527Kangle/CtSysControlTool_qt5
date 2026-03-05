#ifndef RESULTAREA_H
#define RESULTAREA_H

#include <QWidget>

// class QQuickWidget;
// class PlotFFT;
class PlotDirect;

class ResultArea : public QWidget
{
    Q_OBJECT
public:
    explicit ResultArea(QWidget *parent = nullptr);

private:
    // QQuickWidget *quickTs;
    // QMLTest *qmlts;
    PlotDirect *directPlot;
signals:

public slots:
    void slot_test(const QString& msg);
};

#endif // RESULTAREA_H
