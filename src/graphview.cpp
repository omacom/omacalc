#include "graphview.h"

#include <QFont>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>

namespace {
QColor mix(const QColor &base, const QColor &tint, qreal amount) {
    return QColor::fromRgbF(base.redF() + (tint.redF() - base.redF()) * amount,
                            base.greenF() + (tint.greenF() - base.greenF()) * amount,
                            base.blueF() + (tint.blueF() - base.blueF()) * amount);
}

// The 1, 2, 5 × 10ⁿ step closest to the raw spacing, so grid labels stay
// round numbers at every zoom level.
double niceStep(double raw) {
    if (!(raw > 0) || !std::isfinite(raw))
        return 1;
    const double magnitude = std::pow(10.0, std::floor(std::log10(raw)));
    const double fraction = raw / magnitude;
    if (fraction < 1.5)
        return magnitude;
    if (fraction < 3.5)
        return 2 * magnitude;
    if (fraction < 7.5)
        return 5 * magnitude;
    return 10 * magnitude;
}

QString gridLabel(double value, double step) {
    if (std::fabs(value) < step * 1e-6)
        return QStringLiteral("0");
    QString text;
    if (std::fabs(value) >= 1e6 || step < 1e-4)
        text = QString::number(value, 'g', 4);
    else
        text = QString::number(value, 'f', std::max(0, int(-std::floor(std::log10(step)))));
    text.replace(QLatin1Char('-'), QStringLiteral("−"));
    return text;
}

QString readout(double value) {
    if (std::isnan(value))
        return QStringLiteral("—");
    if (std::fabs(value) < 1e-12)
        value = 0;
    QString text = QString::number(value, 'g', 6);
    text.replace(QLatin1Char('-'), QStringLiteral("−"));
    return text;
}

// Painting a line far outside the item makes QPainter slow and imprecise;
// a point a few screens away is as good as infinitely far.
qreal clampPixel(qreal value, qreal size) {
    return std::clamp(value, -4 * size, 5 * size);
}
}

GraphView::GraphView(QQuickItem *parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
    setOpaquePainting(true);
    connect(this, &QQuickItem::widthChanged, this, &GraphView::reframe);
    connect(this, &QQuickItem::heightChanged, this, &GraphView::reframe);
}

void GraphView::setFunctions(const QStringList &functions) {
    if (functions == m_functions)
        return;
    m_functions = functions;
    m_compiled.clear();
    for (const QString &function : functions)
        m_compiled.push_back(Expression::compile(Expression::withoutAssignment(function),
                                                 {QStringLiteral("x")}));
    emit functionsChanged();
    update();
}

void GraphView::setColors(const QVariantList &colors) {
    m_colors = colors;
    emit appearanceChanged();
    update();
}

void GraphView::setBackgroundColor(const QColor &color) {
    m_background = color;
    emit appearanceChanged();
    update();
}

void GraphView::setInkColor(const QColor &color) {
    m_ink = color;
    emit appearanceChanged();
    update();
}

void GraphView::setFontPixelSize(qreal size) {
    m_fontPixelSize = size;
    emit appearanceChanged();
    update();
}

void GraphView::setShadeEnabled(bool enabled) {
    m_shadeEnabled = enabled;
    emit shadeChanged();
    update();
}

void GraphView::setShadeFrom(double from) {
    m_shadeFrom = from;
    emit shadeChanged();
    update();
}

void GraphView::setShadeTo(double to) {
    m_shadeTo = to;
    emit shadeChanged();
    update();
}

void GraphView::setHovering(bool hovering) {
    if (m_hovering == hovering)
        return;
    m_hovering = hovering;
    emit hoverChanged();
    update();
}

void GraphView::setHoverPoint(const QPointF &point) {
    m_hoverPoint = point;
    emit hoverChanged();
    if (m_hovering)
        update();
}

void GraphView::reframe() {
    if (m_framing == Framing::Range)
        showRange(m_rangeFrom, m_rangeTo);
    else if (m_framing == Framing::Default)
        resetView();
    else
        update();
}

void GraphView::ensureScale() {
    if (m_scaleX > 0 && m_scaleY > 0)
        return;
    const double w = width() > 1 ? width() : 400;
    m_scaleX = m_scaleY = 20.0 / w;
}

double GraphView::toWorldX(qreal px) const { return m_centerX + (px - width() / 2) * m_scaleX; }
double GraphView::toWorldY(qreal py) const { return m_centerY - (py - height() / 2) * m_scaleY; }
qreal GraphView::toPixelX(double x) const { return width() / 2 + (x - m_centerX) / m_scaleX; }
qreal GraphView::toPixelY(double y) const { return height() / 2 - (y - m_centerY) / m_scaleY; }

void GraphView::pan(qreal dx, qreal dy) {
    ensureScale();
    m_framing = Framing::User;
    m_centerX -= dx * m_scaleX;
    m_centerY += dy * m_scaleY;
    emit viewChanged();
    update();
}

void GraphView::zoomAt(qreal factor, qreal px, qreal py) {
    ensureScale();
    const double nextX = m_scaleX * factor;
    const double nextY = m_scaleY * factor;
    // Stay where doubles still tell neighbouring pixels apart.
    if (nextX < 1e-12 || nextY < 1e-12 || nextX > 1e12 || nextY > 1e12)
        return;
    m_framing = Framing::User;
    const double worldX = toWorldX(px);
    const double worldY = toWorldY(py);
    m_scaleX = nextX;
    m_scaleY = nextY;
    m_centerX = worldX - (px - width() / 2) * m_scaleX;
    m_centerY = worldY + (py - height() / 2) * m_scaleY;
    emit viewChanged();
    update();
}

void GraphView::zoom(qreal factor) {
    zoomAt(factor, width() / 2, height() / 2);
}

void GraphView::resetView() {
    m_framing = Framing::Default;
    m_centerX = 0;
    m_centerY = 0;
    m_scaleX = m_scaleY = 0;
    ensureScale();
    emit viewChanged();
    update();
}

void GraphView::showRange(double from, double to) {
    m_framing = Framing::Range;
    m_rangeFrom = from;
    m_rangeTo = to;
    if (!std::isfinite(from))
        from = std::isfinite(to) ? to - 10 : -10;
    if (!std::isfinite(to))
        to = from + 10;
    if (from > to)
        std::swap(from, to);
    if (to - from < 1e-9) {
        from -= 1;
        to += 1;
    }
    const double w = width() > 1 ? width() : 400;
    const double h = height() > 1 ? height() : 300;
    const double span = (to - from) * 1.5;
    m_centerX = (from + to) / 2;
    m_scaleX = span / w;

    // Fit the curve over the range, always keeping the x axis in sight so
    // the shaded area reads as area.
    double low = 0;
    double high = 0;
    if (!m_compiled.empty() && m_compiled.front().isValid()) {
        std::vector<double> values;
        for (int i = 0; i <= 400; ++i) {
            const double y = m_compiled.front().evaluate(from + (to - from) * i / 400.0);
            if (std::isfinite(y))
                values.push_back(y);
        }
        // Ignore the tallest few percent, so a spike at an asymptote does
        // not squash the rest of the curve flat.
        if (!values.empty()) {
            std::sort(values.begin(), values.end());
            const size_t trim = values.size() / 40;
            low = std::min(low, values[trim]);
            high = std::max(high, values[values.size() - 1 - trim]);
        }
    }
    if (high - low < 1e-9) {
        low -= 1;
        high += 1;
    }
    m_centerY = (low + high) / 2;
    m_scaleY = (high - low) * 1.35 / h;
    emit viewChanged();
    update();
}

QColor GraphView::colorFor(int index) const {
    if (index < m_colors.size()) {
        const QColor color = m_colors.at(index).value<QColor>();
        if (color.isValid())
            return color;
    }
    return m_ink;
}

void GraphView::paint(QPainter *painter) {
    ensureScale();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->fillRect(QRectF(0, 0, width(), height()), m_background);
    paintGrid(painter);
    if (m_shadeEnabled)
        paintShade(painter);
    for (size_t i = 0; i < m_compiled.size(); ++i) {
        if (m_compiled[i].isValid())
            paintCurve(painter, m_compiled[i], colorFor(int(i)), int(i) == m_dashedCurve);
    }
    paintMarkers(painter);
    if (m_hovering)
        paintHover(painter);
}

void GraphView::setDashedCurve(int index) {
    if (index == m_dashedCurve)
        return;
    m_dashedCurve = index;
    emit appearanceChanged();
    update();
}

void GraphView::setMarkers(const QVariantList &markers) {
    if (markers == m_markers)
        return;
    m_markers = markers;
    emit markersChanged();
    update();
}

void GraphView::paintMarkers(QPainter *painter) {
    for (const QVariant &entry : std::as_const(m_markers)) {
        const QVariantMap marker = entry.toMap();
        const double x = marker.value(QStringLiteral("x")).toDouble();
        const double y = marker.value(QStringLiteral("y")).toDouble();
        if (!std::isfinite(x) || !std::isfinite(y))
            continue;
        const QPointF point(toPixelX(x), toPixelY(y));
        if (point.x() < -10 || point.x() > width() + 10 || point.y() < -10 || point.y() > height() + 10)
            continue;
        const QColor color(marker.value(QStringLiteral("color"), m_ink.name()).toString());
        painter->setPen(QPen(m_background, 2));
        painter->setBrush(color.isValid() ? color : m_ink);
        painter->drawEllipse(point, 5.5, 5.5);
    }
    painter->setBrush(Qt::NoBrush);
}

void GraphView::paintGrid(QPainter *painter) {
    const double w = width();
    const double h = height();
    const double stepX = niceStep(80 * m_scaleX);
    const double stepY = niceStep(64 * m_scaleY);

    const QColor minor = mix(m_background, m_ink, 0.05);
    const QColor major = mix(m_background, m_ink, 0.12);
    const QColor axis = mix(m_background, m_ink, 0.55);
    const QColor label = mix(m_background, m_ink, 0.6);

    const auto lines = [&](double step, const QColor &color) {
        painter->setPen(QPen(color, 1));
        for (double x = std::ceil(toWorldX(0) / step) * step; x <= toWorldX(w); x += step) {
            const qreal px = std::round(toPixelX(x)) + 0.5;
            painter->drawLine(QPointF(px, 0), QPointF(px, h));
        }
        for (double y = std::ceil(toWorldY(h) / step) * step; y <= toWorldY(0); y += step) {
            const qreal py = std::round(toPixelY(y)) + 0.5;
            painter->drawLine(QPointF(0, py), QPointF(w, py));
        }
    };
    // Equal scales share one step; independent ones draw each axis apart.
    if (std::fabs(stepX - stepY) < 1e-12 * stepX) {
        lines(stepX / 5, minor);
        lines(stepX, major);
    } else {
        painter->setPen(QPen(major, 1));
        for (double x = std::ceil(toWorldX(0) / stepX) * stepX; x <= toWorldX(w); x += stepX) {
            const qreal px = std::round(toPixelX(x)) + 0.5;
            painter->drawLine(QPointF(px, 0), QPointF(px, h));
        }
        for (double y = std::ceil(toWorldY(h) / stepY) * stepY; y <= toWorldY(0); y += stepY) {
            const qreal py = std::round(toPixelY(y)) + 0.5;
            painter->drawLine(QPointF(0, py), QPointF(w, py));
        }
    }

    const qreal axisX = toPixelX(0);
    const qreal axisY = toPixelY(0);
    painter->setPen(QPen(axis, 1.5));
    if (axisX >= 0 && axisX <= w)
        painter->drawLine(QPointF(axisX, 0), QPointF(axisX, h));
    if (axisY >= 0 && axisY <= h)
        painter->drawLine(QPointF(0, axisY), QPointF(w, axisY));

    QFont font(QStringLiteral("iA Writer Mono S"));
    font.setPixelSize(std::max(8, int(std::round(m_fontPixelSize))));
    painter->setFont(font);
    const QFontMetricsF metrics(font);
    painter->setPen(label);
    const qreal pad = 4;

    // Labels sit beside the axis, or along the edge when it is off screen.
    const qreal labelY = std::clamp(axisY + pad, pad, h - metrics.height() - pad);
    for (double x = std::ceil(toWorldX(0) / stepX) * stepX; x <= toWorldX(w); x += stepX) {
        if (std::fabs(x) < stepX * 1e-6)
            continue;
        const QString text = gridLabel(x, stepX);
        const qreal px = toPixelX(x);
        const qreal half = metrics.horizontalAdvance(text) / 2;
        // Skip labels cut off by the edge or crossing the y axis's labels.
        if (px - half < pad || px + half > w - pad || std::fabs(px - axisX) < half + pad)
            continue;
        painter->drawText(QRectF(px - 60, labelY, 120, metrics.height()),
                          Qt::AlignHCenter | Qt::AlignTop, text);
    }
    for (double y = std::ceil(toWorldY(h) / stepY) * stepY; y <= toWorldY(0); y += stepY) {
        if (std::fabs(y) < stepY * 1e-6)
            continue;
        const QString text = gridLabel(y, stepY);
        const qreal textWidth = metrics.horizontalAdvance(text);
        const qreal labelX = std::clamp(axisX - pad - textWidth, pad, w - textWidth - pad);
        const qreal py = toPixelY(y);
        if (py - metrics.height() / 2 < 0 || py + metrics.height() / 2 > h
                || std::fabs(py - axisY) < metrics.height())
            continue;
        painter->drawText(QRectF(labelX, py - metrics.height() / 2, textWidth + 1,
                                 metrics.height()),
                          Qt::AlignLeft | Qt::AlignVCenter, text);
    }
    if (axisX >= 0 && axisX <= w && axisY >= 0 && axisY <= h)
        painter->drawText(QPointF(axisX - pad - metrics.horizontalAdvance(QStringLiteral("0")),
                                  axisY + pad + metrics.ascent()),
                          QStringLiteral("0"));
}

void GraphView::paintShade(QPainter *painter) {
    if (m_compiled.empty() || !m_compiled.front().isValid())
        return;
    // Only the visible part of the range needs painting, which also makes
    // infinite limits finite.
    const double from = std::max(std::min(m_shadeFrom, m_shadeTo), toWorldX(-2));
    const double to = std::min(std::max(m_shadeFrom, m_shadeTo), toWorldX(width() + 2));
    if (!(to > from))
        return;

    const Expression &function = m_compiled.front();
    const QColor color = colorFor(0);
    QColor fill = color;
    fill.setAlphaF(0.28);
    const qreal baseline = clampPixel(toPixelY(0), height());
    const int samples = std::max(2, int((to - from) / m_scaleX));

    // One polygon per stretch where the function is defined, so a gap at an
    // asymptote does not get filled across.
    QPainterPath path;
    bool open = false;
    qreal lastX = 0;
    for (int i = 0; i <= samples; ++i) {
        const double x = from + (to - from) * i / samples;
        const double y = function.evaluate(x);
        const qreal px = toPixelX(x);
        if (!std::isfinite(y)) {
            if (open) {
                path.lineTo(lastX, baseline);
                path.closeSubpath();
                open = false;
            }
            continue;
        }
        const qreal py = clampPixel(toPixelY(y), height());
        if (!open) {
            path.moveTo(px, baseline);
            open = true;
        }
        path.lineTo(px, py);
        lastX = px;
    }
    if (open) {
        path.lineTo(lastX, baseline);
        path.closeSubpath();
    }
    painter->setPen(Qt::NoPen);
    painter->setBrush(fill);
    painter->drawPath(path);

    QColor edge = color;
    edge.setAlphaF(0.7);
    painter->setPen(QPen(edge, 1.25, Qt::DashLine));
    for (double limit : {m_shadeFrom, m_shadeTo}) {
        if (!std::isfinite(limit))
            continue;
        const qreal px = toPixelX(limit);
        painter->drawLine(QPointF(px, 0), QPointF(px, height()));
    }
    painter->setBrush(Qt::NoBrush);
}

void GraphView::paintCurve(QPainter *painter, const Expression &function, const QColor &color,
                           bool dashed) {
    const qreal w = width();
    const qreal h = height();
    QPainterPath path;
    bool drawing = false;
    qreal lastPy = 0;
    double lastY = 0;
    double lastX = 0;

    // Half-pixel steps keep steep curves like tan(x) smooth near the edge.
    for (qreal px = -1; px <= w + 1; px += 0.5) {
        const double x = toWorldX(px);
        const double y = function.evaluate(x);
        if (!std::isfinite(y)) {
            drawing = false;
            continue;
        }
        const qreal py = toPixelY(y);
        if (drawing && std::fabs(py - lastPy) > h) {
            // A jump taller than the view is either a steep stretch or an
            // asymptote. At an asymptote the midpoint is not between the
            // two ends, so the line breaks there instead of joining.
            const double middle = function.evaluate((x + lastX) / 2);
            const double lowY = std::min(y, lastY);
            const double highY = std::max(y, lastY);
            if (!std::isfinite(middle) || middle < lowY || middle > highY)
                drawing = false;
        }
        const QPointF point(px, clampPixel(py, h));
        if (drawing)
            path.lineTo(point);
        else
            path.moveTo(point);
        drawing = true;
        lastPy = py;
        lastY = y;
        lastX = x;
    }
    painter->setPen(QPen(color, dashed ? 1.75 : 2.5, dashed ? Qt::DashLine : Qt::SolidLine,
                         Qt::RoundCap, Qt::RoundJoin));
    painter->setBrush(Qt::NoBrush);
    painter->drawPath(path);
}

void GraphView::paintHover(QPainter *painter) {
    const double x = toWorldX(m_hoverPoint.x());
    const QColor line = mix(m_background, m_ink, 0.35);
    painter->setPen(QPen(line, 1, Qt::DotLine));
    painter->drawLine(QPointF(m_hoverPoint.x(), 0), QPointF(m_hoverPoint.x(), height()));

    QFont font(QStringLiteral("iA Writer Mono S"));
    font.setPixelSize(std::max(8, int(std::round(m_fontPixelSize))));
    painter->setFont(font);
    const QFontMetricsF metrics(font);

    // Each curve's value at the pointer, in a box in the corner rather than
    // next to the point, where it would hide the curve being read.
    QStringList rows;
    QList<QColor> rowColors;
    rows << QStringLiteral("x = %1").arg(readout(x));
    rowColors << m_ink;
    for (size_t i = 0; i < m_compiled.size(); ++i) {
        if (!m_compiled[i].isValid())
            continue;
        const double y = m_compiled[i].evaluate(x);
        const QColor color = colorFor(int(i));
        rows << QStringLiteral("y%1 = %2").arg(i + 1).arg(readout(y));
        rowColors << color;
        if (std::isfinite(y)) {
            const qreal py = toPixelY(y);
            if (py >= 0 && py <= height()) {
                painter->setPen(QPen(m_background, 2));
                painter->setBrush(color);
                painter->drawEllipse(QPointF(m_hoverPoint.x(), py), 5, 5);
            }
        }
    }

    qreal boxWidth = 0;
    for (const QString &row : rows)
        boxWidth = std::max(boxWidth, metrics.horizontalAdvance(row));
    const qreal pad = 8;
    const QRectF box(pad, pad, boxWidth + 2 * pad, rows.size() * metrics.height() + pad);
    QColor boxColor = mix(m_background, m_ink, 0.06);
    boxColor.setAlphaF(0.92);
    painter->setPen(QPen(mix(m_background, m_ink, 0.18), 1));
    painter->setBrush(boxColor);
    painter->drawRect(box);
    for (int i = 0; i < rows.size(); ++i) {
        painter->setPen(rowColors.at(i));
        painter->drawText(QPointF(box.left() + pad,
                                  box.top() + pad / 2 + metrics.ascent() + i * metrics.height()),
                          rows.at(i));
    }
    painter->setBrush(Qt::NoBrush);
}
