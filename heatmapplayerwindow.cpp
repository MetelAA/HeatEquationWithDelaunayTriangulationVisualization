#include "HeatMapPlayerWindow.h"

#include <QStatusBar>
#include <QApplication>
#include <QProcess>
#include <sstream>
#include <QDir>
#include <iomanip>
#include <cstring>


static QColor paletteColor(double t)
{
    t = std::max(0.0, std::min(1.0, t));
    struct Stop { double pos; int r, g, b; };
    static const Stop stops[] = {
                                  {0.00,   0,   0, 200},
                                  {0.25,   0, 180, 255},
                                  {0.50,   0, 220,   0},
                                  {0.75, 255, 255,   0},
                                  {1.00, 220,   0,   0},
                                  };
    int i = 0;
    for (; i < 3; ++i)
        if (t <= stops[i + 1].pos) break;
    const Stop& a = stops[i];
    const Stop& b = stops[i + 1];
    double lc = (t - a.pos) / (b.pos - a.pos);
    return QColor(
        static_cast<int>(a.r + lc * (b.r - a.r)),
        static_cast<int>(a.g + lc * (b.g - a.g)),
        static_cast<int>(a.b + lc * (b.b - a.b))
        );
}



GradientBar::GradientBar(double minTempK, double maxTempK, QWidget* parent)
    : QWidget(parent), m_minK(minTempK), m_maxK(maxTempK)
{
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    setMinimumWidth(75);
    setMaximumWidth(95);
}

QColor GradientBar::tempToColor(double t) { return paletteColor(t); }

void GradientBar::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    const int W = width();
    const int H = height();

    const int textH = 18;
    const int barX  = 8;
    const int barW  = 22;
    const int barY  = textH + 6;
    const int barH  = H - 2 * (textH + 6);
    if (barH <= 0) return;

    for (int py = 0; py < barH; ++py) {
        double t = 1.0 - static_cast<double>(py) / (barH - 1);
        p.setPen(tempToColor(t));
        p.drawLine(barX, barY + py, barX + barW - 1, barY + py);
    }

    p.setPen(palette().color(QPalette::Mid));
    p.drawRect(barX, barY, barW - 1, barH - 1);

    auto fmt = [](double k) {
        return QString::number(k, 'f', 1) + " °C";
    };

    QFont fnt = p.font();
    fnt.setPointSize(8);
    fnt.setBold(true);
    p.setFont(fnt);
    p.setPen(palette().color(QPalette::Text));

    p.drawText(QRect(0, barY - textH - 2, W, textH),
               Qt::AlignHCenter | Qt::AlignVCenter, fmt(m_maxK));
    p.drawText(QRect(0, barY + barH + 2, W, textH),
               Qt::AlignHCenter | Qt::AlignVCenter, fmt(m_minK));

    fnt.setBold(false);
    fnt.setPointSize(7);
    p.setFont(fnt);
    const int ticks = 4;
    for (int i = 1; i < ticks; ++i) {
        double frac = static_cast<double>(i) / ticks;
        int ty = barY + static_cast<int>(frac * barH);
        p.setPen(palette().color(QPalette::Mid));
        p.drawLine(barX + barW, ty, barX + barW + 4, ty);
        double tv = m_maxK - frac * (m_maxK - m_minK);
        p.setPen(palette().color(QPalette::Text));
        p.drawText(QRect(barX + barW + 6, ty - 8, W, 16),
                   Qt::AlignLeft | Qt::AlignVCenter,
                   QString::number(tv, 'f', 0));
    }
}

HeatMapCanvas::HeatMapCanvas(QWidget* parent)
    : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMinimumSize(300, 200);
    setAttribute(Qt::WA_OpaquePaintEvent);
}

QColor HeatMapCanvas::tempToColor(double t) { return paletteColor(t); }

double HeatMapCanvas::toPixX(double wx) const
{
    return m_viewOffX + (wx / m_plateWidth) * m_viewScaleX;
}

double HeatMapCanvas::toPixY(double wy) const
{
    return m_viewOffY + (1.0 - wy / m_plateHeight) * m_viewScaleY;
}

void HeatMapCanvas::setFrame(const DTO::HeatEquationStepResult& frame,
                             double minTemp, double maxTemp,
                             double plateWidth, double plateHeight)
{
    m_minTemp     = minTemp;
    m_maxTemp     = maxTemp;
    m_plateWidth  = plateWidth  > 0 ? plateWidth  : 1.0;
    m_plateHeight = plateHeight > 0 ? plateHeight : 1.0;

    const auto& pts   = frame.points;
    const auto& faces = frame.faces;

    m_triangles.clear();
    m_triangles.reserve(faces.size());

    for (const auto& f : faces) {
        size_t idx[3] = { f.v1_index, f.v2_index, f.v3_index };
        if (idx[0] >= pts.size() || idx[1] >= pts.size() || idx[2] >= pts.size())
            continue;
        TriData tri{};
        for (int k = 0; k < 3; ++k) {
            tri.x[k]    = pts[idx[k]].point.getX();
            tri.y[k]    = pts[idx[k]].point.getY();
            tri.temp[k] = pts[idx[k]].temp;
        }
        m_triangles.push_back(tri);
    }

    m_dirty = true;
    update();
}

void HeatMapCanvas::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    m_dirty = true;
}

void HeatMapCanvas::paintEvent(QPaintEvent*)
{
    if (m_dirty) renderToImage();

    QPainter p(this);
    if (!m_image.isNull())
        p.drawImage(0, 0, m_image);

    if (!m_triangles.empty())
        drawEdgesAndVertices(p);
}

void HeatMapCanvas::renderToImage()
{
    const int W = width();
    const int H = height();
    if (W <= 0 || H <= 0) return;

    m_image = QImage(W, H, QImage::Format_RGB32);
    m_image.fill(QApplication::palette().color(QPalette::Window).rgb());

    const double plateAspect = m_plateWidth / m_plateHeight;
    const double widgetAspect = static_cast<double>(W) / H;

    if (widgetAspect > plateAspect) {
        m_viewScaleY = H;
        m_viewScaleX = H * plateAspect;
        m_viewOffX = (W - m_viewScaleX) / 2.0;
        m_viewOffY = 0.0;
    } else {
        m_viewScaleX = W;
        m_viewScaleY = W / plateAspect;
        m_viewOffX = 0.0;
        m_viewOffY = (H - m_viewScaleY) / 2.0;
    }

    for (const auto& tri : m_triangles)
        rasterizeTriangle(tri);

    m_dirty = false;
}

void HeatMapCanvas::rasterizeTriangle(const TriData& tri)
{
    const int W = m_image.width();
    const int H = m_image.height();
    if (W <= 0 || H <= 0) return;

    double px[3], py[3];
    for (int k = 0; k < 3; ++k) {
        px[k] = toPixX(tri.x[k]);
        py[k] = toPixY(tri.y[k]);
    }

    int minX = std::max(0, static_cast<int>(std::floor(std::min({px[0], px[1], px[2]}))));
    int maxX = std::min(W - 1, static_cast<int>(std::ceil (std::max({px[0], px[1], px[2]}))));
    int minY = std::max(0, static_cast<int>(std::floor(std::min({py[0], py[1], py[2]}))));
    int maxY = std::min(H - 1, static_cast<int>(std::ceil (std::max({py[0], py[1], py[2]}))));

    if (minX > maxX || minY > maxY) return;

    const double denom = (py[1] - py[2]) * (px[0] - px[2]) +
                         (px[2] - px[1]) * (py[0] - py[2]);
    if (std::abs(denom) < 1e-9) return;
    const double invD = 1.0 / denom;

    const double tRange = (m_maxTemp - m_minTemp > 1e-12)
                              ? (m_maxTemp - m_minTemp) : 1.0;

    for (int iy = minY; iy <= maxY; ++iy) {
        QRgb* line = reinterpret_cast<QRgb*>(m_image.scanLine(iy));
        for (int ix = minX; ix <= maxX; ++ix) {
            const double fx = ix + 0.5;
            const double fy = iy + 0.5;

            double l0 = ((py[1] - py[2]) * (fx - px[2]) +
                         (px[2] - px[1]) * (fy - py[2])) * invD;
            double l1 = ((py[2] - py[0]) * (fx - px[2]) +
                         (px[0] - px[2]) * (fy - py[2])) * invD;
            double l2 = 1.0 - l0 - l1;

            constexpr double EPS = -1e-7;
            if (l0 < EPS || l1 < EPS || l2 < EPS) continue;

            double temp = l0 * tri.temp[0] + l1 * tri.temp[1] + l2 * tri.temp[2];
            double t    = (temp - m_minTemp) / tRange;
            line[ix]    = tempToColor(t).rgb();
        }
    }
}

void HeatMapCanvas::drawEdgesAndVertices(QPainter& p)
{
    const int W = width();
    const int H = height();
    if (W <= 0 || H <= 0) return;

    p.setRenderHint(QPainter::Antialiasing, false);
    QPen edgePen(QColor(0, 0, 0, 80), 0);
    p.setPen(edgePen);

    for (const auto& tri : m_triangles) {
        QPointF pts[3];
        for (int k = 0; k < 3; ++k)
            pts[k] = QPointF(toPixX(tri.x[k]), toPixY(tri.y[k]));

        p.drawLine(pts[0], pts[1]);
        p.drawLine(pts[1], pts[2]);
        p.drawLine(pts[2], pts[0]);
    }

    p.setRenderHint(QPainter::Antialiasing, true);
    const double tRange = (m_maxTemp - m_minTemp > 1e-12)
                              ? (m_maxTemp - m_minTemp) : 1.0;

    for (const auto& tri : m_triangles) {
        for (int k = 0; k < 3; ++k) {
            double t = (tri.temp[k] - m_minTemp) / tRange;
            QColor vc = tempToColor(t);
            p.setPen(QPen(Qt::black, 0.5));
            p.setBrush(vc);
            double cx = toPixX(tri.x[k]);
            double cy = toPixY(tri.y[k]);
            p.drawEllipse(QPointF(cx, cy), 2.0, 2.0);
        }
    }
    p.setBrush(Qt::NoBrush);
}


HeatMapPlayerWindow::HeatMapPlayerWindow(const DTO::AllDataResult& data,
                                         QWidget* parent)
    : QMainWindow(parent), m_data(data)
{
    m_frames  = data.steps_results();
    m_minTemp = data.min_t();
    m_maxTemp = data.max_t();

    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, &HeatMapPlayerWindow::onTimerTick);

    buildUI();

    setWindowTitle("Heat Map Player");
    resize(1000, 680);

    if (!m_frames.empty())
        showFrame(0);
}

void HeatMapPlayerWindow::buildUI()
{
    QWidget* innerCentral = new QWidget(this);
    QVBoxLayout* outerV = new QVBoxLayout(innerCentral);
    outerV->setContentsMargins(6, 6, 6, 6);
    outerV->setSpacing(4);

    QWidget* contentArea = new QWidget(innerCentral);
    QHBoxLayout* contentLayout = new QHBoxLayout(contentArea);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(6);

    m_canvas      = new HeatMapCanvas(contentArea);
    m_gradientBar = new GradientBar(m_minTemp, m_maxTemp, contentArea);

    contentLayout->addWidget(m_canvas, 1);
    contentLayout->addWidget(m_gradientBar, 0);

    QWidget* controlBar = new QWidget(innerCentral);
    controlBar->setFixedHeight(52);
    QHBoxLayout* ctrlLayout = new QHBoxLayout(controlBar);
    ctrlLayout->setContentsMargins(4, 4, 4, 4);
    ctrlLayout->setSpacing(8);

    m_lblTimeInfo = new QLabel("t = 0.0000 s   dt = 0.0000 s", controlBar);
    m_lblTimeInfo->setMinimumWidth(260);

    m_btnPlayPause = new QPushButton("▶  Play", controlBar);
    m_btnPlayPause->setMinimumWidth(90);
    connect(m_btnPlayPause, &QPushButton::clicked,
            this, &HeatMapPlayerWindow::onPlayPause);

    m_btnLastFrame = new QPushButton("⏭  Last", controlBar);
    m_btnLastFrame->setMinimumWidth(80);
    connect(m_btnLastFrame, &QPushButton::clicked,
            this, &HeatMapPlayerWindow::onShowLastFrame);

    QLabel* lblFps = new QLabel("FPS:", controlBar);
    m_spinFps = new QSpinBox(controlBar);
    m_spinFps->setRange(1, 120);
    m_spinFps->setValue(m_fps);
    m_spinFps->setToolTip("Кадров в секунду");
    connect(m_spinFps, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &HeatMapPlayerWindow::onFpsChanged);

    QLabel* lblStep = new QLabel("Шаг:", controlBar);
    m_spinStep = new QSpinBox(controlBar);
    m_spinStep->setRange(1, 100);
    m_spinStep->setValue(m_step);
    m_spinStep->setToolTip("Воспроизводить каждый N-й кадр");
    connect(m_spinStep, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &HeatMapPlayerWindow::onStepChanged);

    m_btnNext = new QPushButton("Далее →", controlBar);
    m_btnNext->setMinimumWidth(80);
    connect(m_btnNext, &QPushButton::clicked,
            this, &HeatMapPlayerWindow::onNextButtonClicked);

    ctrlLayout->addWidget(m_lblTimeInfo, 0, Qt::AlignVCenter);
    ctrlLayout->addStretch(1);
    ctrlLayout->addWidget(m_btnPlayPause);
    ctrlLayout->addWidget(m_btnLastFrame);
    ctrlLayout->addSpacing(12);
    ctrlLayout->addWidget(lblFps);
    ctrlLayout->addWidget(m_spinFps);
    ctrlLayout->addSpacing(6);
    ctrlLayout->addWidget(lblStep);
    ctrlLayout->addWidget(m_spinStep);
    ctrlLayout->addStretch(1);
    ctrlLayout->addWidget(m_btnNext, 0, Qt::AlignVCenter);

    outerV->addWidget(contentArea, 1);
    outerV->addWidget(controlBar, 0);

    statusBar()->setVisible(false);
    setCentralWidget(innerCentral);
}


void HeatMapPlayerWindow::showFrame(int frameIdx)
{
    if (m_frames.empty()) return;
    frameIdx = std::max(0, std::min(frameIdx, static_cast<int>(m_frames.size()) - 1));
    m_currentFrameIdx = frameIdx;

    const auto& stepRes = m_frames[frameIdx].result;

    static double plateW = 0.0, plateH = 0.0;
    if (plateW == 0.0 && !m_frames.empty()) {
        for (const auto& hp : m_frames[0].result.points) {
            plateW = std::max(plateW, hp.point.getX());
            plateH = std::max(plateH, hp.point.getY());
        }
        if (plateW == 0.0) plateW = 1.0;
        if (plateH == 0.0) plateH = 1.0;
    }

    m_canvas->setFrame(stepRes, m_minTemp, m_maxTemp, plateW, plateH);
    updateTimeLabel(frameIdx);
}

void HeatMapPlayerWindow::updateTimeLabel(int frameIdx)
{
    if (m_frames.empty()) return;

    const auto& f = m_frames[frameIdx];

    const bool isLast = (frameIdx == static_cast<int>(m_frames.size()) - 1);
    double curTime = isLast ? m_data.experiment_time() : f.curTime;
    double dt      = m_data.get_dt();

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(4)
        << "t = " << (curTime) << " s"
        << "   dt = " << dt << " s"
        << "   кадр " << f.frameNumber
        << " / " << (m_data.common_frames() - 1);
    m_lblTimeInfo->setText(QString::fromStdString(oss.str()));
}

void HeatMapPlayerWindow::updatePlayPauseButton()
{
    m_btnPlayPause->setText(m_isPlaying ? "⏸  Pause" : "▶  Play");
}

void HeatMapPlayerWindow::reachEnd()
{
    m_timer->stop();
    m_isPlaying = false;
    m_btnPlayPause->setEnabled(false);
    updatePlayPauseButton();
    showFrame(static_cast<int>(m_frames.size()) - 1);
}


void HeatMapPlayerWindow::onPlayPause()
{
    if (m_frames.empty()) return;

    m_btnPlayPause->setEnabled(true);

    m_isPlaying = !m_isPlaying;
    updatePlayPauseButton();

    if (m_isPlaying) {
        if (m_currentFrameIdx >= static_cast<int>(m_frames.size()) - 1)
            m_currentFrameIdx = 0;
        m_timer->start(1000 / m_fps);
    } else {
        m_timer->stop();
    }
}

void HeatMapPlayerWindow::onShowLastFrame()
{
    reachEnd();
}

void HeatMapPlayerWindow::onTimerTick()
{
    if (m_frames.empty()) { m_timer->stop(); return; }

    int next = m_currentFrameIdx + m_step;
    if (next >= static_cast<int>(m_frames.size())) {
        reachEnd();
        return;
    }
    showFrame(next);
}

void HeatMapPlayerWindow::onNextButtonClicked()
{

}
void HeatMapPlayerWindow::onFpsChanged(int fps)
{
    m_fps = std::max(1, fps);
    if (m_isPlaying)
        m_timer->setInterval(1000 / m_fps);
}

void HeatMapPlayerWindow::onStepChanged(int step)
{
    m_step = std::max(1, step);
}

void HeatMapPlayerWindow::resizeEvent(QResizeEvent* event)
{
    QMainWindow::resizeEvent(event);
}
