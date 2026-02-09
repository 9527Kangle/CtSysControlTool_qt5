#pragma once

// #include <QObject>
#include <QWidget>

class QCustomPlot;

class PlotFFT : public QWidget
{
    Q_OBJECT
public:
    PlotFFT(QWidget *parent = nullptr);
    void plotILData(const QVector<double>& wavelengths, 
                    const QVector<QVector<double>>& allChannelVoltages, 
                    double refPower);
private:
    QCustomPlot *customPlot;

};
