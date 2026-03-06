#include "plotDirect.h"
#include "qcustomplot/qcustomplot.h"
#include <QGridLayout>
#include <algorithm>
#include "commio.h"
#include "dc.h"

PlotDirect::PlotDirect(QWidget *parent) : QWidget(parent)
{
    mainLayout = new QGridLayout(this);
    mainLayout->setContentsMargins(2, 2, 2, 2);
    mainLayout->setSpacing(3);

    // QList<QColor> colors = {Qt::red, Qt::green, Qt::blue, Qt::magenta, Qt::cyan, Qt::darkYellow};
    QList<QColor> colors = {Qt::cyan, Qt::cyan, Qt::cyan, Qt::cyan, Qt::cyan, Qt::cyan};
    QStringList channelNames = {"通道 1", "通道 2", "通道 3", "通道 4", "通道 5", "通道 6"};

    for (int i = 0; i < 6; ++i) {
        QCustomPlot *plot = new QCustomPlot;
        customPlots.append(plot);
        
        plot->addGraph();
        plot->graph(0)->setPen(QPen(colors[i], 1.5));
        plot->graph(0)->setName(channelNames[i]);
        plot->graph(0)->setAdaptiveSampling(true);
        // 降低曲线质量
        plot->graph(0)->setScatterStyle(QCPScatterStyle(QCPScatterStyle::ssNone));
        
        // plot->setInteractions(QCP::iRangeDrag | QCP::iRangeZoom | QCP::iSelectPlottables);
        // 禁用交互以提升性能
        plot->setInteractions(QCP::iSelectPlottables);

        // 禁用抗锯齿
        plot->setNoAntialiasingOnDrag(true);
        
        if (i >= 3) {
            plot->xAxis->setLabel("波长(nm)");
        }
        // plot->yAxis->setLabel(QString("通道 %1").arg(i + 1));
        
        plot->legend->setVisible(false);
        // plot->legend->setBrush(QBrush(QColor(255, 255, 255, 150)));
        plot->yAxis->setRangeReversed(false);
        
        plot->setMinimumHeight(150);
        plot->setMinimumWidth(300);
        
        int row = i / 3;
        int col = i % 3;
        mainLayout->addWidget(plot, row, col);
    }

    connect(CommIO::INST(), &CommIO::signalDataParser, this, 
    [&](CommIO::DataParserResultDirect result)
    {
        plotData(result.keys, result.values);
    });
}

void PlotDirect::plotData(const QVector<QVector<double>>& keys, 
                          const QVector<QVector<double>>& values)
{
    if (keys.size() != 6 || values.size() != 6) {
        return;
    }

    for (int ch = 0; ch < 6; ++ch) 
    {
        if (keys[ch].size() != values[ch].size()) {
            continue;
        }

        customPlots[ch]->graph(0)->setData(keys[ch], values[ch]);
    
        // customPlots[ch]->xAxis->setRange(keys[ch].first(), keys[ch].last());
        // double minVal = *std::min_element(values[ch].begin(), values[ch].end());
        // double maxVal = *std::max_element(values[ch].begin(), values[ch].end());
        // double padding = (maxVal - minVal) * 0.1;
        // if (padding < 0.1) padding = 0.1;
        // customPlots[ch]->yAxis->setRange(minVal - padding, maxVal + padding);
    
        customPlots[ch]->yAxis->setRange(-12000, 12000);
        customPlots[ch]->xAxis->rescale();
        // customPlots[ch]->rescaleAxes();
        customPlots[ch]->replot();
    }
}