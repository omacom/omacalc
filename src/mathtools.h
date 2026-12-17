#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>

// The typed-expression side of the calculator, for the Scientific and
// Integral modes. Each call returns a map QML can read directly: "ok",
// the number as "value", its display text as "text", and "error" when ok is
// false.
class MathTools : public QObject {
    Q_OBJECT

public:
    explicit MathTools(QObject *parent = nullptr);

    // Evaluates a line such as "sin(30) + 2^10"; "ans" refers to the given
    // previous answer, and each key of variables is a name the line may use.
    // A line "r = 2 + 3" is an assignment: the result then also carries the
    // name as "assign", for the caller to store.
    Q_INVOKABLE QVariantMap evaluate(const QString &text, bool degrees, double ans,
                                     const QVariantMap &variables = {}) const;

    // The Scientific mode's history, variables, ans and angle unit, kept
    // between launches.
    Q_INVOKABLE QVariantMap loadSession() const;
    Q_INVOKABLE void saveSession(const QVariantMap &session) const;

    // Roots and turning points of a function or an equation "lhs = rhs" in
    // [from, to]: "roots" and "extrema" are lists of {x, y, text, ...}.
    Q_INVOKABLE QVariantMap analyze(const QString &function, const QString &from,
                                    const QString &to) const;

    // f(a), f'(a) and f''(a), and the tangent at a as a function text that
    // the graph can draw.
    Q_INVOKABLE QVariantMap differentiate(const QString &function, const QString &at) const;

    // ∫ function dx from the lower to the upper limit. The limits are
    // expressions too, so "pi/2" and "-inf" work.
    Q_INVOKABLE QVariantMap integrate(const QString &function, const QString &from,
                                      const QString &to) const;

    // The error for a graph's function, or an empty string when it draws.
    Q_INVOKABLE QString checkFunction(const QString &function) const;

    static QString formatValue(double value);
    // The name an assignment line "name = …" sets, or an empty string.
    static QString assignedName(const QString &text, QString *expression = nullptr);
};
