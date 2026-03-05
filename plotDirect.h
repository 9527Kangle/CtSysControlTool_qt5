#pragma once

#include <QWidget>
#include <QVector>
#include <QList>

class QCustomPlot;
class QGridLayout;

class PlotDirect : public QWidget
{
    Q_OBJECT
public:
    PlotDirect(QWidget *parent = nullptr);
    void plotData(const QVector<QVector<double>>& keys, 
                  const QVector<QVector<double>>& values);
    
private:
    QList<QCustomPlot*> customPlots;
    QGridLayout *mainLayout;

};