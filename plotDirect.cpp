#include "plotDirect.h"
#include "qcustomplot/qcustomplot.h"
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFrame>
#include <QLabel>
#include <QToolButton>
#include <QTimer>
#include <QtConcurrent/QtConcurrent>
#include <algorithm>

namespace {

const QColor kChannelColors[6] = {
    QColor("#0078D4"),
    QColor("#107C10"),
    QColor("#D83B01"),
    QColor("#8764B8"),
    QColor("#008272"),
    QColor("#CA5010"),
};

const char *kChannelNames[6] = {
    "通道 1", "通道 2", "通道 3", "通道 4", "通道 5", "通道 6",
};

} // namespace

PlotDirect::PlotDirect(QWidget *parent) : QWidget(parent)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(4, 4, 4, 4);
    root->setSpacing(6);

    auto *toolbar = new QHBoxLayout();
    toolbar->setSpacing(8);
    auto *hint = new QLabel(QStringLiteral("六通道光谱 · 拖曳平移 · 滚轮缩放"));
    hint->setObjectName(QStringLiteral("plotToolbarHint"));

    btnLinkX = new QToolButton(this);
    btnLinkX->setObjectName(QStringLiteral("plotLinkX"));
    btnLinkX->setText(QStringLiteral("X 轴联动"));
    btnLinkX->setCheckable(true);
    btnLinkX->setChecked(true);
    btnLinkX->setToolTip(QStringLiteral("开启后，任意通道缩放波长时其余通道同步"));

    btnResetView = new QToolButton(this);
    btnResetView->setObjectName(QStringLiteral("plotResetView"));
    btnResetView->setText(QStringLiteral("重置视图"));
    btnResetView->setToolTip(QStringLiteral("恢复全部通道的波长与幅度显示范围"));

    toolbar->addWidget(hint);
    toolbar->addStretch(1);
    toolbar->addWidget(btnLinkX);
    toolbar->addWidget(btnResetView);
    root->addLayout(toolbar);

    gridLayout = new QGridLayout();
    gridLayout->setSpacing(8);
    gridLayout->setContentsMargins(0, 0, 0, 0);
    for (int row = 0; row < 2; ++row)
        gridLayout->setRowStretch(row, 1);
    for (int col = 0; col < 3; ++col)
        gridLayout->setColumnStretch(col, 1);

    zoomDebounceTimer = new QTimer(this);
    zoomDebounceTimer->setSingleShot(true);
    zoomDebounceTimer->setInterval(200);
    connect(zoomDebounceTimer, &QTimer::timeout, this, &PlotDirect::onZoomDebounceTimeout);
    connect(btnResetView, &QToolButton::clicked, this, &PlotDirect::onResetView);
    connect(btnLinkX, &QToolButton::toggled, this, &PlotDirect::onLinkXAxisToggled);

    panels.resize(6);
    for (int i = 0; i < 6; ++i) {
        ChannelPanel &panel = panels[i];

        panel.frame = new QFrame(this);
        panel.frame->setObjectName(QStringLiteral("plotChannelFrame"));
        panel.frame->setProperty("channelIndex", i);
        panel.frame->setFrameShape(QFrame::StyledPanel);
        panel.frame->setFrameShadow(QFrame::Plain);
        panel.frame->setStyleSheet(QStringLiteral(
            "QFrame#plotChannelFrame {"
            "  background-color: #ffffff;"
            "  border: 1px solid #e0e0e0;"
            "  border-radius: 4px;"
            "  border-left: 4px solid %1;"
            "}").arg(kChannelColors[i].name()));

        auto *cardLayout = new QVBoxLayout(panel.frame);
        cardLayout->setContentsMargins(6, 4, 6, 4);
        cardLayout->setSpacing(2);

        panel.title = new QLabel(QString::fromUtf8(kChannelNames[i]), panel.frame);
        panel.title->setObjectName(QStringLiteral("plotChannelTitle"));
        panel.title->setStyleSheet(QStringLiteral("color: %1; font-weight: bold;")
                                       .arg(kChannelColors[i].name()));

        panel.plot = new QCustomPlot(panel.frame);
        panel.plot->setObjectName(QStringLiteral("plotChannelCanvas"));
        panel.plot->setMinimumHeight(120);
        panel.plot->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setupPlotStyle(panel.plot, i);

        cardLayout->addWidget(panel.title);
        cardLayout->addWidget(panel.plot, 1);

        gridLayout->addWidget(panel.frame, i / 3, i % 3);

        connect(panel.plot->xAxis,
                QOverload<const QCPRange &>::of(&QCPAxis::rangeChanged),
                this, [this, i](const QCPRange &range) {
            onXRangeChanged(i, range.lower, range.upper);
        });
    }

    root->addLayout(gridLayout, 1);

    connect(CommIO::INST(), &CommIO::signalDataParser, this,
            [this](CommIO::DataParserResultDirectPtr result) {
        if (!result)
            return;
        cachedResult = result;
        plotData(result->keys, result->values);
    });
}

void PlotDirect::setupPlotStyle(QCustomPlot *plot, int channelIndex)
{
    const QColor lineColor = kChannelColors[channelIndex % 6];

    plot->setOpenGl(true);
    plot->setBackground(QBrush(QColor("#FAFBFC")));

    plot->axisRect()->setAutoMargins(QCP::msAll);
    plot->axisRect()->setMargins(QMargins(4, 2, 4, 2));

    plot->addGraph();
    plot->graph(0)->setPen(QPen(lineColor, 1.2));
    plot->graph(0)->setName(QString::fromUtf8(kChannelNames[channelIndex]));
    plot->graph(0)->setAdaptiveSampling(true);
    plot->graph(0)->setAntialiased(true);
    plot->graph(0)->setScatterStyle(QCPScatterStyle(QCPScatterStyle::ssNone));

    plot->xAxis->setLabel(QStringLiteral("波长 (nm)"));
    plot->yAxis->setLabel(QStringLiteral("码值"));
    plot->xAxis->setLabelColor(QColor("#5a5a5a"));
    plot->yAxis->setLabelColor(QColor("#5a5a5a"));
    plot->xAxis->setTickLabelColor(QColor("#6a6a6a"));
    plot->yAxis->setTickLabelColor(QColor("#6a6a6a"));
    plot->xAxis->setBasePen(QPen(QColor("#c8c8c8")));
    plot->yAxis->setBasePen(QPen(QColor("#c8c8c8")));
    plot->xAxis->setTickPen(QPen(QColor("#dcdcdc")));
    plot->yAxis->setTickPen(QPen(QColor("#dcdcdc")));
    plot->xAxis->grid()->setPen(QPen(QColor(0, 0, 0, 25)));
    plot->yAxis->grid()->setPen(QPen(QColor(0, 0, 0, 25)));
    plot->xAxis->grid()->setSubGridVisible(false);
    plot->yAxis->grid()->setSubGridVisible(false);

    plot->setInteractions(QCP::iRangeDrag | QCP::iRangeZoom);
    plot->axisRect()->setRangeDrag(Qt::Horizontal);
    plot->axisRect()->setRangeZoom(Qt::Horizontal);
    plot->setNoAntialiasingOnDrag(true);

    plot->legend->setVisible(false);
}

void PlotDirect::rescaleYAxis(int channel)
{
    if (channel < 0 || channel >= panels.size())
        return;
    QCustomPlot *plot = panels[channel].plot;
    QCPGraph *graph = plot->graph(0);
    if (!graph || graph->data()->isEmpty())
        return;

    bool found = false;
    QCPRange valueRange = graph->getValueRange(found, QCP::sdBoth,
                                                plot->xAxis->range());
    if (!found)
        return;

    double pad = (valueRange.size()) * 0.06;
    if (pad < 1.0)
        pad = 1.0;
    plot->yAxis->setRange(valueRange.lower - pad, valueRange.upper + pad);
}

void PlotDirect::plotData(const QVector<QVector<double>>& keys,
                          const QVector<QVector<double>>& values)
{
    if (keys.size() != 6 || values.size() != 6)
        return;

    updatingRange = true;
    for (int ch = 0; ch < 6; ++ch) {
        if (keys[ch].size() != values[ch].size() || keys[ch].isEmpty())
            continue;

        QCustomPlot *plot = panels[ch].plot;
        plot->graph(0)->setData(keys[ch], values[ch], true);
        plot->xAxis->rescale();
        rescaleYAxis(ch);
        plot->replot(QCustomPlot::rpQueuedReplot);
    }
    updatingRange = false;
}

void PlotDirect::syncXRangeFrom(int sourceChannel, double viewStartNm, double viewStopNm)
{
    if (!linkXAxis)
        return;

    updatingRange = true;
    for (int ch = 0; ch < 6; ++ch) {
        if (ch == sourceChannel)
            continue;
        panels[ch].plot->xAxis->setRange(viewStartNm, viewStopNm);
    }
    updatingRange = false;
}

void PlotDirect::onXRangeChanged(int channel, double viewStartNm, double viewStopNm)
{
    if (updatingRange || !cachedResult || cachedResult->splitPaths.size() != 6)
        return;

    syncXRangeFrom(channel, viewStartNm, viewStopNm);
    pendingZoomChannel = channel;
    pendingViewStartNm = viewStartNm;
    pendingViewStopNm = viewStopNm;
    zoomDebounceTimer->start();
}

void PlotDirect::onLinkXAxisToggled(bool enabled)
{
    linkXAxis = enabled;
}

void PlotDirect::onResetView()
{
    if (!cachedResult)
        return;
    plotData(cachedResult->keys, cachedResult->values);
}

void PlotDirect::onZoomDebounceTimeout()
{
    if (!cachedResult)
        return;
    if (linkXAxis)
        refreshAllChannelsInView(pendingViewStartNm, pendingViewStopNm);
    else if (pendingZoomChannel >= 0)
        refreshZoomedChannel(pendingZoomChannel, pendingViewStartNm, pendingViewStopNm);
}

void PlotDirect::refreshZoomedChannel(int channel, double viewStartNm, double viewStopNm)
{
    auto result = cachedResult;
    QtConcurrent::run([this, result, channel, viewStartNm, viewStopNm]() {
        QVector<double> keys;
        QVector<double> values;
        if (!CommIO::reparseChannelPlotRange(result, channel, viewStartNm, viewStopNm, keys, values))
            return;
        if (keys.isEmpty())
            return;

        QTimer::singleShot(0, this, [this, channel, keys, values]() {
            if (channel < 0 || channel >= panels.size())
                return;
            updatingRange = true;
            QCustomPlot *plot = panels[channel].plot;
            plot->graph(0)->setData(keys, values, true);
            rescaleYAxis(channel);
            plot->replot(QCustomPlot::rpQueuedReplot);
            updatingRange = false;
        });
    });
}

void PlotDirect::refreshAllChannelsInView(double viewStartNm, double viewStopNm)
{
    for (int ch = 0; ch < 6; ++ch)
        refreshZoomedChannel(ch, viewStartNm, viewStopNm);
}
