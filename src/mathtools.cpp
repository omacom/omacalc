#include "mathtools.h"

#include "antiderivative.h"
#include "backend.h"
#include "expression.h"
#include "solver.h"

#include <QJsonDocument>
#include <QRegularExpression>
#include <QSettings>
#include <cmath>

MathTools::MathTools(QObject *parent) : QObject(parent) {}

QString MathTools::formatValue(double value) {
    if (std::isinf(value))
        return value > 0 ? QStringLiteral("∞") : QStringLiteral("−∞");
    // Noise like sin(π) = 1.2e-16 is a zero for anyone reading the display.
    if (std::fabs(value) < 1e-14)
        value = 0;
    QString text = Backend::groupDigits(Backend::formatNumber(value));
    text.replace(QLatin1Char('-'), QStringLiteral("−"));
    return text;
}

QString MathTools::assignedName(const QString &text, QString *expression) {
    // Letters only: a digit inside a name already means multiplication, so
    // "x2" is x × 2 and could never be read back as a variable.
    static const QRegularExpression assignment(
        QStringLiteral("^\\s*([\\p{L}_]+)\\s*=(.*)$"),
        QRegularExpression::UseUnicodePropertiesOption | QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch match = assignment.match(text);
    if (!match.hasMatch())
        return QString();
    if (expression)
        *expression = match.captured(2);
    return match.captured(1).toLower();
}

QVariantMap MathTools::evaluate(const QString &text, bool degrees, double ans,
                                const QVariantMap &variables) const {
    QVariantMap result;
    result.insert(QStringLiteral("ok"), false);

    QString body = text;
    const QString name = assignedName(text, &body);
    if (!name.isEmpty() && (name == QStringLiteral("ans") || Expression::isBuiltInName(name))) {
        result.insert(QStringLiteral("error"), tr("“%1” is a built-in name").arg(name));
        return result;
    }

    QStringList names{QStringLiteral("ans")};
    std::vector<double> values{ans};
    for (auto it = variables.constBegin(); it != variables.constEnd(); ++it) {
        const QString variable = it.key().toLower();
        if (variable == QStringLiteral("ans") || names.contains(variable))
            continue;
        names << variable;
        values.push_back(it.value().toDouble());
    }

    const Expression expression = Expression::compile(body, names, degrees);
    if (!expression.isValid()) {
        result.insert(QStringLiteral("error"), expression.error());
        return result;
    }
    const double value = expression.evaluate(values.data());
    if (std::isnan(value)) {
        result.insert(QStringLiteral("error"), tr("Undefined"));
        return result;
    }
    result.insert(QStringLiteral("ok"), true);
    result.insert(QStringLiteral("value"), value);
    result.insert(QStringLiteral("text"), formatValue(value));
    if (!name.isEmpty())
        result.insert(QStringLiteral("assign"), name);
    return result;
}

QVariantMap MathTools::loadSession() const {
    const QSettings settings;
    const QByteArray json = settings.value(QStringLiteral("scientific/session")).toByteArray();
    return QJsonDocument::fromJson(json).toVariant().toMap();
}

void MathTools::saveSession(const QVariantMap &session) const {
    QSettings settings;
    settings.setValue(QStringLiteral("scientific/session"),
                      QJsonDocument::fromVariant(session).toJson(QJsonDocument::Compact));
}

namespace {
QString exactNumber(double value) {
    return QString::number(value, 'g', 17);
}

// For numbers found numerically, which are good to only so many digits:
// showing all fifteen would put noise like 5.99999999999997 on screen.
QString approximate(double value, int digits, double zeroBelow = 1e-14) {
    if (!std::isfinite(value))
        return QStringLiteral("—");
    if (std::fabs(value) < zeroBelow)
        value = 0;
    return MathTools::formatValue(QString::number(value, 'g', digits).toDouble());
}
}

QVariantMap MathTools::analyze(const QString &function, const QString &from,
                               const QString &to) const {
    QVariantMap result;
    result.insert(QStringLiteral("ok"), false);
    const QString text = equationAsFunction(function);
    result.insert(QStringLiteral("function"), text);

    const Expression expression = Expression::compile(text, {QStringLiteral("x")});
    if (!expression.isValid()) {
        result.insert(QStringLiteral("error"), expression.error());
        return result;
    }
    const Expression lower = Expression::compile(from);
    const Expression upper = Expression::compile(to);
    if (!lower.isValid() || !upper.isValid()) {
        result.insert(QStringLiteral("error"),
                      tr("Range: %1").arg(lower.isValid() ? upper.error() : lower.error()));
        return result;
    }
    double a = lower.evaluate();
    double b = upper.evaluate();
    if (!std::isfinite(a) || !std::isfinite(b) || a == b) {
        result.insert(QStringLiteral("error"), tr("The range must be two different finite numbers"));
        return result;
    }
    if (a > b)
        std::swap(a, b);
    result.insert(QStringLiteral("from"), a);
    result.insert(QStringLiteral("to"), b);

    const FunctionAnalysis analysis = analyzeFunction(
        [&expression](double x) { return expression.evaluate(x); }, a, b);

    QVariantList roots;
    for (double x : analysis.roots) {
        QVariantMap root;
        root.insert(QStringLiteral("x"), x);
        root.insert(QStringLiteral("y"), 0.0);
        root.insert(QStringLiteral("text"), formatValue(x));
        root.insert(QStringLiteral("exact"), exactNumber(std::fabs(x) < 1e-14 ? 0.0 : x));
        roots << root;
    }
    QVariantList extrema;
    for (const Extremum &extremum : analysis.extrema) {
        QVariantMap point;
        point.insert(QStringLiteral("x"), extremum.x);
        point.insert(QStringLiteral("y"), extremum.y);
        point.insert(QStringLiteral("maximum"), extremum.maximum);
        // A turning point comes from a numerical slope, good to about ten
        // digits; its height is known better.
        point.insert(QStringLiteral("xText"), approximate(extremum.x, 10, 1e-9 * std::max(1.0, b - a)));
        point.insert(QStringLiteral("yText"), approximate(extremum.y, 12));
        extrema << point;
    }
    result.insert(QStringLiteral("ok"), true);
    result.insert(QStringLiteral("roots"), roots);
    result.insert(QStringLiteral("extrema"), extrema);
    result.insert(QStringLiteral("truncated"), analysis.truncated);
    return result;
}

QVariantMap MathTools::differentiate(const QString &function, const QString &at) const {
    QVariantMap result;
    result.insert(QStringLiteral("ok"), false);
    const Expression expression =
        Expression::compile(equationAsFunction(function), {QStringLiteral("x")});
    if (!expression.isValid()) {
        result.insert(QStringLiteral("error"), expression.error());
        return result;
    }
    const Expression point = Expression::compile(at);
    if (!point.isValid()) {
        result.insert(QStringLiteral("error"), tr("Point: %1").arg(point.error()));
        return result;
    }
    const double x = point.evaluate();
    const auto f = [&expression](double t) { return expression.evaluate(t); };
    const double y = f(x);
    if (!std::isfinite(x) || !std::isfinite(y)) {
        result.insert(QStringLiteral("error"), tr("The function is undefined at this point"));
        return result;
    }
    const double slope = firstDerivative(f, x);
    const double curvature = secondDerivative(f, x);
    const auto text = [](double value) {
        return std::isfinite(value) ? formatValue(value) : QStringLiteral("—");
    };
    // Scaled to the function's size, so the slope of a flat point reads 0.
    const double tiny = 1e-9 * std::max(1.0, std::fabs(y));

    result.insert(QStringLiteral("ok"), true);
    result.insert(QStringLiteral("x"), x);
    result.insert(QStringLiteral("y"), y);
    result.insert(QStringLiteral("slope"), slope);
    result.insert(QStringLiteral("curvature"), curvature);
    result.insert(QStringLiteral("xText"), text(x));
    result.insert(QStringLiteral("yText"), text(y));
    result.insert(QStringLiteral("slopeText"), approximate(slope, 10, tiny));
    result.insert(QStringLiteral("curvatureText"), approximate(curvature, 7, tiny * 1e3));
    if (std::isfinite(slope)) {
        result.insert(QStringLiteral("tangent"),
                      QStringLiteral("(%1) + (%2)*(x - (%3))")
                          .arg(exactNumber(y), exactNumber(slope), exactNumber(x)));
    }
    return result;
}

QVariantMap MathTools::integrate(const QString &function, const QString &from,
                                 const QString &to) const {
    QVariantMap result;
    result.insert(QStringLiteral("ok"), false);

    const Expression integrand = Expression::compile(
        Expression::withoutAssignment(function), {QStringLiteral("x")});
    if (!integrand.isValid()) {
        result.insert(QStringLiteral("error"), integrand.error());
        return result;
    }
    const QString antiderivativeText = ::antiderivative(function);
    if (!antiderivativeText.isEmpty())
        result.insert(QStringLiteral("antiderivative"), antiderivativeText);

    const Expression lower = Expression::compile(from);
    const Expression upper = Expression::compile(to);
    if (!lower.isValid() || !upper.isValid()) {
        result.insert(QStringLiteral("error"),
                      tr("Limits: %1").arg(lower.isValid() ? upper.error() : lower.error()));
        return result;
    }
    const double a = lower.evaluate();
    const double b = upper.evaluate();
    result.insert(QStringLiteral("from"), a);
    result.insert(QStringLiteral("to"), b);

    const IntegralResult integral = ::integrate(integrand, a, b);
    if (!integral.ok) {
        result.insert(QStringLiteral("error"), integral.error);
        return result;
    }
    result.insert(QStringLiteral("ok"), true);
    result.insert(QStringLiteral("value"), integral.value);
    result.insert(QStringLiteral("text"), formatValue(integral.value));
    result.insert(QStringLiteral("errorEstimate"), integral.errorEstimate);
    result.insert(QStringLiteral("converged"), integral.converged);
    return result;
}

QString MathTools::checkFunction(const QString &function) const {
    if (function.trimmed().isEmpty())
        return QString();
    const Expression expression = Expression::compile(
        Expression::withoutAssignment(function), {QStringLiteral("x")});
    return expression.isValid() ? QString() : expression.error();
}
