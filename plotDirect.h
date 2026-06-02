#pragma once

#include <QWidget>
#include <QVector>
#include <QSharedPointer>
#include "commio.h"

class QCustomPlot;
class QGridLayout;
class QTimer;
class QToolButton;
class QFrame;
class QLabel;

class PlotDirect : public QWidget
{
    Q_OBJECT
public:
    PlotDirect(QWidget *parent = nullptr);
    void plotData(const QVector<QVector<double>>& keys,
                  const QVector<QVector<double>>& values);

private slots:
    void onZoomDebounceTimeout();
    void onResetView();
    void onLinkXAxisToggled(bool enabled);

private:
    struct ChannelPanel {
        QFrame *frame{nullptr};
        QLabel *title{nullptr};
        QCustomPlot *plot{nullptr};
    };

    void setupPlotStyle(QCustomPlot *plot, int channelIndex);
    void onXRangeChanged(int channel, double viewStartNm, double viewStopNm);
    void refreshZoomedChannel(int channel, double viewStartNm, double viewStopNm);
    void refreshAllChannelsInView(double viewStartNm, double viewStopNm);
    void syncXRangeFrom(int sourceChannel, double viewStartNm, double viewStopNm);
    void rescaleYAxis(int channel);

    QVector<ChannelPanel> panels;
    QGridLayout *gridLayout{nullptr};
    QTimer *zoomDebounceTimer{nullptr};
    QToolButton *btnResetView{nullptr};
    QToolButton *btnLinkX{nullptr};
    CommIO::DataParserResultDirectPtr cachedResult;
    int pendingZoomChannel{-1};
    double pendingViewStartNm{0};
    double pendingViewStopNm{0};
    bool updatingRange{false};
    bool linkXAxis{true};
};
