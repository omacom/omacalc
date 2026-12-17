#pragma once

#include <QString>
#include <QStringList>
#include <memory>
#include <vector>

// A typed math expression such as "2sin(x)^2 + ln|x|", compiled once into a
// tree and then evaluated many times. Graphing samples a curve hundreds of
// times per frame, so parsing must not happen per point.
class Expression {
public:
    struct Node;

    Expression();
    ~Expression();
    Expression(Expression &&) noexcept;
    Expression &operator=(Expression &&) noexcept;

    // Compiles text that may refer to the given variable names (for example
    // "x" for a graph or "ans" for the scientific line). With degrees set,
    // trigonometric functions take and give angles in degrees. On failure
    // the expression is invalid and error() says why.
    static Expression compile(const QString &text,
                              const QStringList &variables = {},
                              bool degrees = false);

    bool isValid() const { return m_root != nullptr; }
    QString error() const { return m_error; }
    // True when the expression refers to the variable at that index, so a
    // constant like "2 + 3" can be told apart from a curve.
    bool usesVariable(int index) const;

    // Variables are passed in the order given to compile(). Math errors come
    // back as NaN or infinity rather than failing.
    double evaluate(const double *variables = nullptr) const;
    double evaluate(double x) const { return evaluate(&x); }

    // A plain copy of the compiled tree, for code that reasons about the
    // expression's shape rather than its value, such as finding an
    // antiderivative. Degree scaling shows up as a multiplication.
    struct Term {
        enum Kind { Number, Variable, Negate, Add, Subtract, Multiply, Divide, Power,
                    Call, Factorial };
        Kind kind = Number;
        double value = 0;
        int variable = 0;
        // For a call: "sin", "abs", "log" with two arguments, and so on.
        QString function;
        std::vector<Term> arguments;
    };
    Term term() const;

    // Strips a leading "y =" or "f(x) =" so a graph accepts what people
    // write on paper.
    static QString withoutAssignment(const QString &text);

    // True for a function or constant name such as "sin" or "pi", which a
    // user variable may not take over.
    static bool isBuiltInName(const QString &name);

private:
    std::shared_ptr<Node> m_root;
    QString m_error;
    std::vector<bool> m_usedVariables;
};

// A definite integral worked out numerically.
struct IntegralResult {
    bool ok = false;
    double value = 0;
    double errorEstimate = 0;
    // False when the requested accuracy was not reached, as with a
    // singularity inside the range or an integral that diverges.
    bool converged = false;
    QString error;
};

// Adaptive Gauss–Kronrod (7, 15) quadrature, splitting the worst interval
// until the estimated error is small. Infinite bounds are mapped onto a
// finite range first, so ∫ e^(-x²) from -∞ to ∞ works.
IntegralResult integrate(const Expression &function, double from, double to,
                         double relativeTolerance = 1e-10,
                         int maxIntervals = 4000);
