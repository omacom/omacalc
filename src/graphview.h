#pragma once

#include <QColor>
#include <QPointF>
#include <QQuickPaintedItem>
#include <QStringList>
#include <QVariantList>
#include <vector>

#include "expression.h"

// A pannable, zoomable plot of y = f(x) curves, painted in C++ because a
// curve is sampled once per pixel column on every frame. It can also shade
// the area under one curve between two limits, which is what the Integral
// mode shows next to its number.
class GraphView : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QStringList functions READ functions WRITE setFunctions NOTIFY functionsChanged)
    Q_PROPERTY(QVariantList colors READ colors WRITE setColors NOTIFY appearanceChanged)
    Q_PROPERTY(QColor backgroundColor MEMBER m_background WRITE setBackgroundColor NOTIFY appearanceChanged)
    Q_PROPERTY(QColor inkColor MEMBER m_ink WRITE setInkColor NOTIFY appearanceChanged)
    Q_PROPERTY(qreal fontPixelSize MEMBER m_fontPixelSize WRITE setFontPixelSize NOTIFY appearanceChanged)

    Q_PROPERTY(bool shadeEnabled MEMBER m_shadeEnabled WRITE setShadeEnabled NOTIFY shadeChanged)
    Q_PROPERTY(double shadeFrom MEMBER m_shadeFrom WRITE setShadeFrom NOTIFY shadeChanged)
    Q_PROPERTY(double shadeTo MEMBER m_shadeTo WRITE setShadeTo NOTIFY shadeChanged)

    // Points to mark on the plot, as {x, y, color}: the Solver's roots,
    // turning points and the point of tangency.
    // The curve at this index, if any, is drawn dashed: the Solver's tangent.
    Q_PROPERTY(int dashedCurve MEMBER m_dashedCurve WRITE setDashedCurve NOTIFY appearanceChanged)
    Q_PROPERTY(QVariantList markers MEMBER m_markers WRITE setMarkers NOTIFY markersChanged)

    Q_PROPERTY(bool hovering MEMBER m_hovering WRITE setHovering NOTIFY hoverChanged)
    Q_PROPERTY(QPointF hoverPoint MEMBER m_hoverPoint WRITE setHoverPoint NOTIFY hoverChanged)

    Q_PROPERTY(double centerX READ centerX NOTIFY viewChanged)
    Q_PROPERTY(double centerY READ centerY NOTIFY viewChanged)

public:
    explicit GraphView(QQuickItem *parent = nullptr);

    void paint(QPainter *painter) override;

    QStringList functions() const { return m_functions; }
    void setFunctions(const QStringList &functions);
    QVariantList colors() const { return m_colors; }
    void setColors(const QVariantList &colors);
    void setBackgroundColor(const QColor &color);
    void setInkColor(const QColor &color);
    void setFontPixelSize(qreal size);
    void setShadeEnabled(bool enabled);
    void setShadeFrom(double from);
    void setShadeTo(double to);
    void setMarkers(const QVariantList &markers);
    void setDashedCurve(int index);
    void setHovering(bool hovering);
    void setHoverPoint(const QPointF &point);
    double centerX() const { return m_centerX; }
    double centerY() const { return m_centerY; }

    // Moves the view by a drag of this many pixels.
    Q_INVOKABLE void pan(qreal dx, qreal dy);
    // Zooms by the factor (below 1 zooms in) keeping the point under the
    // pixel position still, the way maps behave under the mouse wheel.
    Q_INVOKABLE void zoomAt(qreal factor, qreal px, qreal py);
    Q_INVOKABLE void zoom(qreal factor);
    // Back to -10…10 across the width with equal units on both axes.
    Q_INVOKABLE void resetView();
    // Frames the range a…b and the first curve over it, for the integral.
    Q_INVOKABLE void showRange(double from, double to);

    double toWorldX(qreal px) const;
    double toWorldY(qreal py) const;
    qreal toPixelX(double x) const;
    qreal toPixelY(double y) const;

signals:
    void functionsChanged();
    void appearanceChanged();
    void shadeChanged();
    void markersChanged();
    void hoverChanged();
    void viewChanged();

private:
    void ensureScale();
    QColor colorFor(int index) const;
    void paintGrid(QPainter *painter);
    void paintShade(QPainter *painter);
    void paintCurve(QPainter *painter, const Expression &function, const QColor &color,
                    bool dashed = false);
    void paintHover(QPainter *painter);
    void paintMarkers(QPainter *painter);

    QStringList m_functions;
    std::vector<Expression> m_compiled;
    QVariantList m_colors;
    QColor m_background = QColor(QStringLiteral("#101010"));
    QColor m_ink = QColor(QStringLiteral("#eeeeee"));
    qreal m_fontPixelSize = 12;

    bool m_shadeEnabled = false;
    double m_shadeFrom = 0;
    double m_shadeTo = 0;

    QVariantList m_markers;
    int m_dashedCurve = -1;

    bool m_hovering = false;
    QPointF m_hoverPoint;

    // Until the user pans or zooms, the view follows the item's size: the
    // default -10…10, or the range last asked for by showRange().
    enum class Framing { Default, Range, User };
    void reframe();
    Framing m_framing = Framing::Default;
    double m_rangeFrom = 0;
    double m_rangeTo = 0;

    double m_centerX = 0;
    double m_centerY = 0;
    // World units per pixel. Zero until the item has a width to size from.
    double m_scaleX = 0;
    double m_scaleY = 0;
};
