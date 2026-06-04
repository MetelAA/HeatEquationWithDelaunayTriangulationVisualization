#ifndef HEATMAPPLAYERWINDOW_H
#define HEATMAPPLAYERWINDOW_H

#include <QMainWindow>
#include <QWidget>
#include <QTimer>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QImage>
#include <QPainter>
#include <QSizePolicy>
#include <QResizeEvent>
#include <QColor>

#include <vector>
#include <cmath>
#include <algorithm>
#include <limits>

#include "DTO.h"
#include "magic_constants.h"

class HeatMapCanvas;
class GradientBar;


class HeatMapPlayerWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit HeatMapPlayerWindow(const DTO::AllDataResult& data,
                                 QWidget* parent = nullptr);
    ~HeatMapPlayerWindow() override = default;

protected:
    void resizeEvent(QResizeEvent* event) override;

private slots:
    void onPlayPause();
    void onShowLastFrame();
    void onTimerTick();
    void onNextButtonClicked();
    void onFpsChanged(int fps);
    void onStepChanged(int step);

private:
    DTO::AllDataResult  m_data;
    std::vector<DTO::StepResultAndInfoForWrite> m_frames;
    double m_minTemp = 0.0;
    double m_maxTemp = 1.0;

    int  m_currentFrameIdx = 0;
    bool m_isPlaying       = false;
    int  m_fps             = 10;
    int  m_step            = 1;

    HeatMapCanvas* m_canvas      = nullptr;
    GradientBar*   m_gradientBar = nullptr;

    QPushButton* m_btnPlayPause = nullptr;
    QPushButton* m_btnLastFrame = nullptr;
    QPushButton* m_btnNext      = nullptr;

    QSpinBox* m_spinFps  = nullptr;
    QSpinBox* m_spinStep = nullptr;

    QLabel* m_lblTimeInfo = nullptr;

    QTimer* m_timer = nullptr;

    void buildUI();
    void showFrame(int frameIdx);
    void updateTimeLabel(int frameIdx);
    void updatePlayPauseButton();
    void reachEnd();
};


class GradientBar : public QWidget
{
    Q_OBJECT
public:
    explicit GradientBar(double minTempK, double maxTempK, QWidget* parent = nullptr);
    QSize minimumSizeHint() const override { return {75, 150}; }
    QSize sizeHint()        const override { return {85, 300}; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    double m_minK, m_maxK;
    static QColor tempToColor(double t);  // t∈[0,1]
};


class HeatMapCanvas : public QWidget
{
    Q_OBJECT
public:
    explicit HeatMapCanvas(QWidget* parent = nullptr);

    void setFrame(const DTO::HeatEquationStepResult& frame,
                  double minTemp, double maxTemp,
                  double plateWidth, double plateHeight);

    QSize sizeHint() const override { return {700, 500}; }

protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;

private:
    struct TriData {
        double x[3], y[3];
        double temp[3];
    };

    std::vector<TriData> m_triangles;
    double m_plateWidth  = 1.0;
    double m_plateHeight = 1.0;
    double m_minTemp     = 0.0;
    double m_maxTemp     = 1.0;

    QImage m_image;
    bool   m_dirty = true;

    double m_viewOffX   = 0.0;
    double m_viewOffY   = 0.0;
    double m_viewScaleX = 1.0;
    double m_viewScaleY = 1.0;

    void renderToImage();
    void rasterizeTriangle(const TriData& tri);
    void drawEdgesAndVertices(QPainter& p);
    double toPixX(double wx) const;
    double toPixY(double wy) const;

    static QColor tempToColor(double t);
};
#endif // HEATMAPPLAYERWINDOW_H