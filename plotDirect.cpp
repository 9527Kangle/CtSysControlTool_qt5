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
        // 启用openGL
        plot->setOpenGl(true);
        customPlots.append(plot);
        
        plot->addGraph();
        // 线宽 0 被称为 Cosmetic Pen（装饰性画笔），它始终精确占据 1 个物理像素，渲染速度极快
        plot->graph(0)->setPen(QPen(colors[i], 0));
        plot->graph(0)->setName(channelNames[i]);
        plot->graph(0)->setAdaptiveSampling(true);
        // 降低曲线质量
        plot->graph(0)->setScatterStyle(QCPScatterStyle(QCPScatterStyle::ssNone));
        
        plot->setInteractions(QCP::iRangeDrag | QCP::iRangeZoom/* | QCP::iSelectPlottables*/);
        // 限制拖拽：仅允许水平（X轴）拖拽
        plot->axisRect()->setRangeDrag(Qt::Horizontal);
        // 限制缩放：仅允许水平（X轴）缩放
        plot->axisRect()->setRangeZoom(Qt::Horizontal);
        // 禁用交互以提升性能
        // plot->setInteractions(QCP::iSelectPlottables);

        // 禁用抗锯齿
        plot->setNoAntialiasingOnDrag(true);
        plot->graph(0)->setAntialiased(false);
        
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

    double startNm = DC::INST()["TLS_start_nm"].toVar().toDouble();
    double stopNm = DC::INST()["TLS_stop_nm"].toVar().toDouble();
    double _x = (stopNm - startNm) / keys[0].size();

    for (int ch = 0; ch < 6; ++ch) 
    {
        if (keys[ch].size() != values[ch].size()) {
            continue;
        }

        // 创建一个副本用于显示，不破坏原始 keys 变量
        QVector<double> displayKeys = keys[ch];
        
        // 线性映射：将 0 ~ keys[ch].size() 映射到 startNm~stopNm
        for (double &val : displayKeys) {
            val = val * _x + startNm;
        }

        customPlots[ch]->graph(0)->setData(displayKeys, values[ch]);
    
        // customPlots[ch]->xAxis->setRange(keys[ch].first(), keys[ch].last());
        // double minVal = *std::min_element(values[ch].begin(), values[ch].end());
        // double maxVal = *std::max_element(values[ch].begin(), values[ch].end());
        // double padding = (maxVal - minVal) * 0.1;
        // if (padding < 0.1) padding = 0.1;
        // customPlots[ch]->yAxis->setRange(minVal - padding, maxVal + padding);
    
        // 只有当你希望它“自动滚动”时才调用这些
        // 如果用户正在拖拽，QCustomPlot 会自动处理，你不需要在这里写 setRange
        // if (!customPlots[ch]->xAxis->selectedParts().testFlag(QCPAxis::spAxis)) { 
        //     customPlots[ch]->yAxis->setRange(-12000, 12000);
        //     customPlots[ch]->xAxis->rescale();
        // }

        customPlots[ch]->yAxis->setRange(-12000, 12000);
        customPlots[ch]->xAxis->rescale();

        // customPlots[ch]->rescaleAxes();
        // 队列重绘 (Queued Replot)，它会合并短时间内的多次重绘请求，避免阻塞 UI 线程
        customPlots[ch]->replot(QCustomPlot::rpQueuedReplot);
    }
}