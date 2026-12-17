#include "solver.h"

#include "expression.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {
constexpr double notANumber = std::numeric_limits<double>::quiet_NaN();

// Brent's method on a bracket where f changes sign.
double brent(const RealFunction &f, double a, double b, double fa, double fb) {
    double c = a, fc = fa, d = b - a, e = d;
    for (int iteration = 0; iteration < 200; ++iteration) {
        if ((fb > 0) == (fc > 0)) {
            c = a; fc = fa; d = b - a; e = d;
        }
        if (std::fabs(fc) < std::fabs(fb)) {
            a = b; b = c; c = a;
            fa = fb; fb = fc; fc = fa;
        }
        const double tolerance = 2 * std::numeric_limits<double>::epsilon() * std::fabs(b) + 1e-300;
        const double middle = 0.5 * (c - b);
        if (std::fabs(middle) <= tolerance || fb == 0)
            return b;
        if (std::fabs(e) >= tolerance && std::fabs(fa) > std::fabs(fb)) {
            // Inverse quadratic interpolation, or the secant when only two
            // points are distinct.
            const double s = fb / fa;
            double p, q;
            if (a == c) {
                p = 2 * middle * s;
                q = 1 - s;
            } else {
                const double qa = fa / fc, r = fb / fc;
                p = s * (2 * middle * qa * (qa - r) - (b - a) * (r - 1));
                q = (qa - 1) * (r - 1) * (s - 1);
            }
            if (p > 0)
                q = -q;
            p = std::fabs(p);
            if (2 * p < std::min(3 * middle * q - std::fabs(tolerance * q), std::fabs(e * q))) {
                e = d;
                d = p / q;
            } else {
                d = middle;
                e = d;
            }
        } else {
            d = middle;
            e = d;
        }
        a = b;
        fa = fb;
        b += std::fabs(d) > tolerance ? d : (middle > 0 ? tolerance : -tolerance);
        fb = f(b);
        if (!std::isfinite(fb))
            return notANumber;
    }
    return b;
}

// The x in [a, b] where g is smallest, for a g with one dip in there.
double goldenMinimum(const RealFunction &g, double a, double b) {
    const double ratio = 0.5 * (std::sqrt(5.0) - 1);
    double x1 = b - ratio * (b - a);
    double x2 = a + ratio * (b - a);
    double g1 = g(x1), g2 = g(x2);
    for (int iteration = 0; iteration < 200 && (b - a) > 1e-13 * (1 + std::fabs(a)); ++iteration) {
        if (g1 < g2) {
            b = x2; x2 = x1; g2 = g1;
            x1 = b - ratio * (b - a);
            g1 = g(x1);
        } else {
            a = x1; x1 = x2; g1 = g2;
            x2 = a + ratio * (b - a);
            g2 = g(x2);
        }
    }
    return g1 < g2 ? x1 : x2;
}

bool near(double a, double b, double span) {
    return std::fabs(a - b) <= 1e-9 * std::max(span, std::max(std::fabs(a), std::fabs(b)));
}

// Richardson extrapolation of a central difference whose error goes as h²,
// shrinking h by 1.4 each step and stopping once the error grows.
template <typename Difference>
double ridders(const Difference &difference, double h, double *errorEstimate) {
    constexpr int size = 10;
    constexpr double shrink = 1.4, shrink2 = shrink * shrink;
    double table[size][size];
    table[0][0] = difference(h);
    double best = table[0][0];
    double error = std::numeric_limits<double>::max();
    for (int i = 1; i < size; ++i) {
        h /= shrink;
        table[0][i] = difference(h);
        double factor = shrink2;
        for (int j = 1; j <= i; ++j) {
            table[j][i] = (table[j - 1][i] * factor - table[j - 1][i - 1]) / (factor - 1);
            factor *= shrink2;
            const double change = std::max(std::fabs(table[j][i] - table[j - 1][i]),
                                           std::fabs(table[j][i] - table[j - 1][i - 1]));
            if (change <= error) {
                error = change;
                best = table[j][i];
            }
        }
        if (std::fabs(table[i][i] - table[i - 1][i - 1]) >= 2 * error)
            break;
    }
    if (errorEstimate)
        *errorEstimate = error;
    return best;
}
}

FunctionAnalysis analyzeFunction(const RealFunction &f, double from, double to,
                                 int samples, int maxPoints) {
    FunctionAnalysis analysis;
    if (!(std::isfinite(from) && std::isfinite(to)) || from == to || samples < 2)
        return analysis;
    if (from > to)
        std::swap(from, to);
    const double span = to - from;

    std::vector<double> xs(samples + 1), ys(samples + 1);
    double scale = 0;
    for (int i = 0; i <= samples; ++i) {
        xs[i] = from + span * i / samples;
        ys[i] = f(xs[i]);
        if (std::isfinite(ys[i]))
            scale = std::max(scale, std::fabs(ys[i]));
    }

    const auto addRoot = [&](double x) {
        for (double root : analysis.roots) {
            if (near(root, x, span * 1e-3))
                return;
        }
        if (int(analysis.roots.size()) >= maxPoints) {
            analysis.truncated = true;
            return;
        }
        analysis.roots.push_back(x);
    };

    for (int i = 0; i <= samples; ++i) {
        if (ys[i] == 0) {
            addRoot(xs[i]);
            continue;
        }
        if (i == samples || !std::isfinite(ys[i]) || !std::isfinite(ys[i + 1]) || ys[i + 1] == 0
                || (ys[i] > 0) == (ys[i + 1] > 0))
            continue;
        const double root = brent(f, xs[i], xs[i + 1], ys[i], ys[i + 1]);
        const double value = f(root);
        // Across an asymptote the "root" is where the function blows up.
        if (std::isfinite(value)
                && std::fabs(value) <= 1e-6 * std::max(1.0, std::max(std::fabs(ys[i]), std::fabs(ys[i + 1]))))
            addRoot(root);
    }

    for (int i = 1; i < samples; ++i) {
        const double left = ys[i - 1], middle = ys[i], right = ys[i + 1];
        if (!std::isfinite(left) || !std::isfinite(middle) || !std::isfinite(right))
            continue;
        const bool maximum = middle > left && middle > right;
        const bool minimum = middle < left && middle < right;
        if (!maximum && !minimum)
            continue;
        const double sign = maximum ? -1 : 1;
        double x = goldenMinimum([&f, sign](double t) { return sign * f(t); },
                                 xs[i - 1], xs[i + 1]);
        // The curve is flat at a turning point, so its height pins x down to
        // only half the digits. Where the slope changes sign, the root of the
        // slope pins it down to nearly all of them.
        const RealFunction slope = [&f](double t) { return firstDerivative(f, t); };
        const double slopeLeft = slope(xs[i - 1]), slopeRight = slope(xs[i + 1]);
        if (std::isfinite(slopeLeft) && std::isfinite(slopeRight) && slopeLeft != 0 && slopeRight != 0
                && (slopeLeft > 0) != (slopeRight > 0)) {
            const double refined = brent(slope, xs[i - 1], xs[i + 1], slopeLeft, slopeRight);
            if (std::isfinite(refined) && sign * f(refined) <= sign * f(x) + 1e-12 * std::max(1.0, std::fabs(f(x))))
                x = refined;
        }
        const double y = f(x);
        if (!std::isfinite(y))
            continue;
        if (int(analysis.extrema.size()) >= maxPoints) {
            analysis.truncated = true;
            break;
        }
        analysis.extrema.push_back({x, y, maximum});
        // Touching the axis without crossing it is a root too.
        if (std::fabs(y) <= 1e-10 * std::max(1.0, scale))
            addRoot(x);
    }

    std::sort(analysis.roots.begin(), analysis.roots.end());
    return analysis;
}

double firstDerivative(const RealFunction &f, double x, double *errorEstimate) {
    const double h = 0.1 * std::max(1.0, std::fabs(x)) * 0.1;
    const double value = ridders([&f, x](double step) {
        return (f(x + step) - f(x - step)) / (2 * step);
    }, h, errorEstimate);
    return std::isfinite(value) ? value : notANumber;
}

double secondDerivative(const RealFunction &f, double x, double *errorEstimate) {
    const double h = 0.1 * std::max(1.0, std::fabs(x)) * 0.5;
    const double center = f(x);
    const double value = ridders([&f, x, center](double step) {
        return (f(x + step) - 2 * center + f(x - step)) / (step * step);
    }, h, errorEstimate);
    return std::isfinite(value) ? value : notANumber;
}

QString equationAsFunction(const QString &text) {
    const QString function = Expression::withoutAssignment(text);
    const int equals = function.indexOf(QLatin1Char('='));
    if (equals < 0)
        return function;
    return QStringLiteral("(%1) - (%2)").arg(function.left(equals), function.mid(equals + 1));
}
