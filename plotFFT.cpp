#include "plotFFT.h"
#include "qcustomplot/qcustomplot.h"
#include <QHBoxLayout>
#include "commio.h"
#include "dc.h"

PlotFFT::PlotFFT(QWidget *parent) : QWidget(parent)
{
    QHBoxLayout *hbox = new QHBoxLayout(this);
    hbox->setContentsMargins(0, 0, 0, 0);

    customPlot = new QCustomPlot;
    hbox->addWidget(customPlot);

    // 创建 6 条曲线，并为不同通道设置颜色
    QList<QColor> colors = {Qt::red, Qt::green, Qt::blue, Qt::magenta, Qt::cyan, Qt::darkYellow};
    for (int i = 0; i < 6; ++i) {
        customPlot->addGraph();
        customPlot->graph(i)->setPen(QPen(colors[i], 1.5));
        customPlot->graph(i)->setName(QString("通道 %1").arg(i + 1));
    }

    // 允许用户通过鼠标拖动和缩放
    customPlot->setInteractions(QCP::iRangeDrag | QCP::iRangeZoom | QCP::iSelectPlottables);

    // 设置坐标轴标签
    customPlot->xAxis->setLabel("波长 (nm)");
    customPlot->yAxis->setLabel("插入损耗 (dB)");

    // 显示图例
    customPlot->legend->setVisible(true);
    customPlot->legend->setBrush(QBrush(QColor(255, 255, 255, 150)));

    // 习惯上，插入损耗曲线通常将 Y 轴反向显示（损耗越大，数值在图表中越靠下）
    customPlot->yAxis->setRangeReversed(true);

    connect(CommIO::INST(), &CommIO::signalDataParser, this, 
    [&](CommIO::DataParserResult result)
    {
        plotILData(result.wavelengths, result.allChannelVoltages,
            DC::INST()["lightSourceOpticalPower"].toVar().toFloat());
    });
}

void PlotFFT::plotILData(const QVector<double>& wavelengths, 
                    const QVector<QVector<double>>& allChannelVoltages, 
                    double refPower)
{
    for (int ch = 0; ch < 1; ++ch) 
    {
        QVector<double> ilData;
        for (double volt : allChannelVoltages[ch]) 
        {
            // A. 将电压转为功率 dBm (假设采集卡已配置好光电探测器的增益)
            double powerDBm = CommIO::voltageToDBm(volt); 
            
            // B. 计算插入损耗 IL = 激光源输出功率 - 探测器接收功率
            // 根据手册，6317 输出功率平坦性为 ±0.2dB [cite: 140, 994]
            double ilValue = refPower - powerDBm; 
            ilData.append(ilValue);
        }

        // 优化性能：自适应采样开启
        customPlot->graph(ch)->setAdaptiveSampling(true);

        // 注入数据
        customPlot->graph(ch)->setData(wavelengths, ilData);
    }

    // 自动缩放轴范围以显示完整波段 (如 1260nm-1360nm) [cite: 816, 994]
    customPlot->rescaleAxes();
    customPlot->replot();
}