#include "antiderivative.h"

#include "expression.h"

#include <QHash>
#include <QStringList>
#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <numeric>
#include <optional>
#include <vector>

namespace {
constexpr double pi = 3.14159265358979323846;
constexpr double euler = 2.71828182845904523536;
// Integration by parts and substitution call back in; this bounds how far.
constexpr int maxDepth = 6;

// A symbolic expression in x, kept in a normal form so that like terms
// meet: sums and products are flat lists, a difference is a sum with a
// factor of -1, a quotient is a power of -1, and e^u is exp(u).
struct Sym;
using S = std::shared_ptr<const Sym>;

struct Sym {
    enum Kind { Num, X, Add, Mul, Pow, Fn };
    Kind kind = Num;
    double value = 0;
    QString name;
    std::vector<S> args;
};

S make(Sym::Kind kind, std::vector<S> args = {}, const QString &name = QString()) {
    auto sym = std::make_shared<Sym>();
    sym->kind = kind;
    sym->args = std::move(args);
    sym->name = name;
    return sym;
}

S num(double value) {
    auto sym = std::make_shared<Sym>();
    sym->value = value;
    return sym;
}

S var() { return make(Sym::X); }

bool isNum(const S &s) { return s->kind == Sym::Num; }
bool isNum(const S &s, double value) {
    return isNum(s) && std::fabs(s->value - value) < 1e-12;
}
bool isFn(const S &s, const char *name) {
    return s->kind == Sym::Fn && s->name == QLatin1String(name);
}

bool hasX(const S &s) {
    if (s->kind == Sym::X)
        return true;
    for (const S &arg : s->args) {
        if (hasX(arg))
            return true;
    }
    return false;
}

// ---- Printing ------------------------------------------------------------
//
// The text is what the parser reads, so the curve can be drawn from it, and
// also what people read, so numbers come out as 1/3, pi/2 or sqrt(2)/2.

enum Level { Sum = 1, Negative, Product, Power, Atom };

struct Printed {
    QString text;
    int level;
};

QString wrap(const Printed &printed, int level) {
    return printed.level >= level ? printed.text
                                  : QStringLiteral("(%1)").arg(printed.text);
}

// p/q with a small denominator, when the number is one.
bool rational(double value, long long *p, long long *q, long long maxDenominator = 1000) {
    if (!std::isfinite(value) || std::fabs(value) > 1e12)
        return false;
    for (long long d = 1; d <= maxDenominator; ++d) {
        const double n = value * d;
        const double r = std::round(n);
        if (std::fabs(n - r) <= 1e-9 * std::max(1.0, std::fabs(n))) {
            *p = static_cast<long long>(r);
            *q = d;
            return true;
        }
    }
    return false;
}

Printed numberText(double value) {
    if (value < 0) {
        const Printed magnitude = numberText(-value);
        return {QLatin1Char('-') + wrap(magnitude, Product), Negative};
    }
    long long p = 0;
    long long q = 1;
    if (rational(value, &p, &q)) {
        if (q == 1)
            return {QString::number(p), Atom};
        return {QStringLiteral("%1/%2").arg(p).arg(q), Product};
    }
    if (rational(value / pi, &p, &q, 12)) {
        QString text = p == 1 ? QStringLiteral("pi") : QString::number(p) + QStringLiteral("pi");
        if (q != 1)
            text += QLatin1Char('/') + QString::number(q);
        return {text, p == 1 && q == 1 ? Atom : Product};
    }
    // √(p/q) = k·√m / d, with the square factors taken out of the root.
    if (rational(value * value, &p, &q, 100) && p < 1000000) {
        long long n = p * q;
        long long k = 1;
        for (long long f = 2; f * f <= n; ++f) {
            while (n % (f * f) == 0) {
                n /= f * f;
                k *= f;
            }
        }
        const long long common = std::gcd(k, q);
        k /= common;
        const long long d = q / common;
        QString text = (k == 1 ? QString() : QString::number(k))
            + QStringLiteral("sqrt(%1)").arg(n);
        if (d != 1)
            text += QLatin1Char('/') + QString::number(d);
        return {text, k == 1 && d == 1 ? Atom : Product};
    }
    return {QString::number(value, 'g', 12), Atom};
}

S power(const S &base, const S &exponent);
S product(const std::vector<S> &factors);

Printed show(const S &s);

bool negativeTerm(const S &s) {
    if (isNum(s))
        return s->value < 0;
    return s->kind == Sym::Mul && isNum(s->args.front()) && s->args.front()->value < 0;
}

Printed showSum(const S &s) {
    // 1 - x^2 rather than -x^2 + 1.
    std::vector<S> terms = s->args;
    const auto positive = std::find_if(terms.begin(), terms.end(),
                                       [](const S &term) { return !negativeTerm(term); });
    if (positive != terms.end())
        std::rotate(terms.begin(), positive, positive + 1);
    QString text;
    for (const S &term : terms) {
        if (negativeTerm(term)) {
            const Printed magnitude = show(product({num(-1), term}));
            text += (text.isEmpty() ? QStringLiteral("-") : QStringLiteral(" - "))
                + wrap(magnitude, Product);
        } else {
            const Printed printed = show(term);
            if (!text.isEmpty())
                text += QStringLiteral(" + ");
            text += wrap(printed, Negative);
        }
    }
    return {text, Sum};
}

// A factor next to a whole number reads as a product without a dot: 2x,
// 3sin(x), 2(x + 1).
bool juxtaposes(const QString &factor) {
    return !factor.isEmpty() && (factor.front().isLetter() || factor.front() == QLatin1Char('('));
}

Printed showProduct(const S &s) {
    double coefficient = 1;
    std::vector<S> numerator;
    std::vector<S> denominator;
    for (const S &factor : s->args) {
        if (isNum(factor))
            coefficient *= factor->value;
        else if (factor->kind == Sym::Pow && isNum(factor->args[1]) && factor->args[1]->value < 0)
            denominator.push_back(power(factor->args[0], num(-factor->args[1]->value)));
        else
            numerator.push_back(factor);
    }
    const bool negative = coefficient < 0;
    coefficient = std::fabs(coefficient);

    QStringList top;
    QStringList bottom;
    bool wholeCoefficient = false;
    long long p = 0;
    long long q = 1;
    if (rational(coefficient, &p, &q)) {
        if (p != 1 || numerator.empty()) {
            top << QString::number(p);
            wholeCoefficient = true;
        }
        if (q != 1)
            bottom << QString::number(q);
    } else if (coefficient != 1) {
        top << numberText(coefficient).text;
    }
    for (const S &factor : numerator)
        top << wrap(show(factor), Power);
    for (const S &factor : denominator)
        bottom << wrap(show(factor), Power);

    QString text;
    for (int i = 0; i < top.size(); ++i) {
        if (i == 0)
            text = top[i];
        else if (i == 1 && wholeCoefficient && juxtaposes(top[i]))
            text += top[i];
        else
            text += QStringLiteral("·") + top[i];
    }
    if (bottom.size() == 1)
        text += QLatin1Char('/') + bottom.front();
    else if (bottom.size() > 1)
        text += QStringLiteral("/(") + bottom.join(QStringLiteral("·")) + QLatin1Char(')');
    if (negative)
        return {QLatin1Char('-') + text, Negative};
    return {text, Product};
}

Printed show(const S &s) {
    switch (s->kind) {
    case Sym::Num:
        return numberText(s->value);
    case Sym::X:
        return {QStringLiteral("x"), Atom};
    case Sym::Add:
        return showSum(s);
    case Sym::Mul:
        return showProduct(s);
    case Sym::Pow: {
        const S &base = s->args[0];
        const S &exponent = s->args[1];
        if (isNum(exponent, 0.5))
            return {QStringLiteral("sqrt(%1)").arg(show(base).text), Atom};
        if (isNum(exponent, 1.0 / 3))
            return {QStringLiteral("cbrt(%1)").arg(show(base).text), Atom};
        if (isNum(exponent) && exponent->value < 0)
            return showProduct(make(Sym::Mul, {s}));
        const Printed top = show(exponent);
        return {wrap(show(base), Atom) + QLatin1Char('^')
                    + (top.level == Atom ? top.text : QStringLiteral("(%1)").arg(top.text)),
                Power};
    }
    case Sym::Fn: {
        if (s->name == QLatin1String("exp")) {
            const Printed top = show(s->args[0]);
            return {QStringLiteral("e^")
                        + (top.level == Atom ? top.text : QStringLiteral("(%1)").arg(top.text)),
                    Power};
        }
        if (s->name == QLatin1String("abs"))
            return {QStringLiteral("|%1|").arg(show(s->args[0]).text), Atom};
        if (s->name == QLatin1String("!"))
            return {wrap(show(s->args[0]), Atom) + QLatin1Char('!'), Atom};
        // ln|x|, as written on paper, which the parser reads too.
        if (s->args.size() == 1 && isFn(s->args[0], "abs"))
            return {s->name + show(s->args[0]).text, Atom};
        QStringList arguments;
        for (const S &arg : s->args)
            arguments << show(arg).text;
        return {s->name + QLatin1Char('(') + arguments.join(QStringLiteral(", ")) + QLatin1Char(')'),
                Atom};
    }
    }
    return {QString(), Atom};
}

QString key(const S &s) { return show(s).text; }

// ---- Building, with simplification --------------------------------------

S call(const QString &name, const S &argument) {
    if (name == QLatin1String("exp") && isNum(argument, 0))
        return num(1);
    if (name == QLatin1String("ln") && isFn(argument, "exp"))
        return argument->args[0];
    if (name == QLatin1String("ln") && isNum(argument, 1))
        return num(0);
    if (name == QLatin1String("abs") && isNum(argument))
        return num(std::fabs(argument->value));
    return make(Sym::Fn, {argument}, name);
}

S sum(const std::vector<S> &terms) {
    double constant = 0;
    std::vector<std::pair<double, S>> collected;
    QStringList keys;
    std::function<void(const S &)> collect = [&](const S &term) {
        if (term->kind == Sym::Add) {
            for (const S &inner : term->args)
                collect(inner);
            return;
        }
        if (isNum(term)) {
            constant += term->value;
            return;
        }
        double coefficient = 1;
        S rest = term;
        if (term->kind == Sym::Mul && isNum(term->args.front())) {
            coefficient = term->args.front()->value;
            std::vector<S> others(term->args.begin() + 1, term->args.end());
            rest = others.size() == 1 ? others.front() : make(Sym::Mul, others);
        }
        const QString k = key(rest);
        const int index = keys.indexOf(k);
        if (index < 0) {
            keys << k;
            collected.push_back({coefficient, rest});
        } else {
            collected[index].first += coefficient;
        }
    };
    for (const S &term : terms)
        collect(term);

    std::vector<S> out;
    for (const auto &[coefficient, rest] : collected) {
        if (std::fabs(coefficient) < 1e-13)
            continue;
        out.push_back(coefficient == 1 ? rest : product({num(coefficient), rest}));
    }
    if (std::fabs(constant) > 1e-13)
        out.push_back(num(constant));
    if (out.empty())
        return num(0);
    if (out.size() == 1)
        return out.front();
    return make(Sym::Add, out);
}

S product(const std::vector<S> &factors) {
    double coefficient = 1;
    std::vector<std::pair<S, S>> powers;
    QStringList keys;
    std::function<void(const S &)> collect = [&](const S &factor) {
        if (factor->kind == Sym::Mul) {
            for (const S &inner : factor->args)
                collect(inner);
            return;
        }
        if (isNum(factor)) {
            coefficient *= factor->value;
            return;
        }
        S base = factor;
        S exponent = num(1);
        if (factor->kind == Sym::Pow) {
            base = factor->args[0];
            exponent = factor->args[1];
        }
        const QString k = key(base);
        const int index = keys.indexOf(k);
        if (index < 0) {
            keys << k;
            powers.push_back({base, exponent});
        } else {
            powers[index].second = sum({powers[index].second, exponent});
        }
    };
    for (const S &factor : factors)
        collect(factor);
    if (coefficient == 0)
        return num(0);

    std::vector<S> rest;
    for (const auto &[base, exponent] : powers) {
        const S combined = power(base, exponent);
        const std::vector<S> parts = combined->kind == Sym::Mul ? combined->args
                                                                : std::vector<S>{combined};
        for (const S &part : parts) {
            if (isNum(part))
                coefficient *= part->value;
            else
                rest.push_back(part);
        }
    }
    if (coefficient == 0)
        return num(0);
    // Powers of x first, as in 2x·sin(x).
    std::stable_partition(rest.begin(), rest.end(), [](const S &factor) {
        return factor->kind == Sym::X
            || (factor->kind == Sym::Pow && factor->args[0]->kind == Sym::X);
    });
    if (rest.empty())
        return num(coefficient);
    // 3(x/2 - sin(2x)/4) reads better as 3x/2 - 3sin(2x)/4.
    if (rest.size() == 1 && rest.front()->kind == Sym::Add && coefficient != 1) {
        std::vector<S> terms;
        for (const S &term : rest.front()->args)
            terms.push_back(product({num(coefficient), term}));
        return sum(terms);
    }
    if (coefficient != 1)
        rest.insert(rest.begin(), num(coefficient));
    if (rest.size() == 1)
        return rest.front();
    return make(Sym::Mul, rest);
}

S power(const S &base, const S &exponent) {
    if (isNum(exponent, 0) || isNum(base, 1))
        return num(1);
    if (isNum(exponent, 1))
        return base;
    if (isNum(base) && std::fabs(base->value - euler) < 1e-15)
        return call(QStringLiteral("exp"), exponent);
    const bool whole = isNum(exponent) && exponent->value == std::round(exponent->value);
    if (isNum(base) && isNum(exponent)) {
        const double value = std::pow(base->value, exponent->value);
        long long p = 0;
        long long q = 1;
        if (std::isfinite(value)
                && ((whole && std::fabs(exponent->value) <= 64) || rational(value, &p, &q, 100)))
            return num(value);
    }
    if (base->kind == Sym::Pow && whole)
        return power(base->args[0], product({base->args[1], exponent}));
    if (isFn(base, "exp"))
        return call(QStringLiteral("exp"), product({base->args[0], exponent}));
    if (base->kind == Sym::Mul && whole) {
        std::vector<S> factors;
        for (const S &factor : base->args)
            factors.push_back(power(factor, exponent));
        return product(factors);
    }
    return make(Sym::Pow, {base, exponent});
}

S negate(const S &s) { return product({num(-1), s}); }
S inverse(const S &s) { return power(s, num(-1)); }
S squared(const S &s) { return power(s, num(2)); }
S lnAbs(const S &s) { return call(QStringLiteral("ln"), call(QStringLiteral("abs"), s)); }
S fn(const char *name, const S &argument) { return call(QLatin1String(name), argument); }

// ---- From the parser's tree ---------------------------------------------

S fromTerm(const Expression::Term &term) {
    using Term = Expression::Term;
    std::vector<S> a;
    for (const Term &argument : term.arguments)
        a.push_back(fromTerm(argument));
    switch (term.kind) {
    case Term::Number: return num(term.value);
    case Term::Variable: return var();
    case Term::Negate: return negate(a[0]);
    case Term::Add: return sum({a[0], a[1]});
    case Term::Subtract: return sum({a[0], negate(a[1])});
    case Term::Multiply: return product({a[0], a[1]});
    case Term::Divide: return product({a[0], inverse(a[1])});
    case Term::Power: return power(a[0], a[1]);
    case Term::Factorial: return make(Sym::Fn, a, QStringLiteral("!"));
    case Term::Call: break;
    }

    static const QHash<QString, QString> aliases = {
        {"tg", "tan"}, {"ctg", "cot"}, {"arcsin", "asin"}, {"arccos", "acos"},
        {"arctan", "atan"}, {"arctg", "atan"}, {"sgn", "sign"},
    };
    const QString name = aliases.value(term.function, term.function);
    if (a.size() == 1) {
        if (name == QLatin1String("sqrt"))
            return power(a[0], num(0.5));
        if (name == QLatin1String("cbrt"))
            return power(a[0], num(1.0 / 3));
        if (name == QLatin1String("lg"))
            return product({fn("ln", a[0]), inverse(fn("ln", num(10)))});
        if (name == QLatin1String("log2"))
            return product({fn("ln", a[0]), inverse(fn("ln", num(2)))});
        return call(name, a[0]);
    }
    if (name == QLatin1String("pow"))
        return power(a[0], a[1]);
    if (name == QLatin1String("root"))
        return power(a[0], inverse(a[1]));
    if (name == QLatin1String("log"))
        return product({fn("ln", a[0]), inverse(fn("ln", a[1]))});
    return make(Sym::Fn, a, name);
}

// ---- Numbers: evaluation through the parser -------------------------------

Expression compiled(const S &s) {
    return Expression::compile(key(s), {QStringLiteral("x")});
}

// The constant k with a = k·b, when the two differ only by a constant
// factor at every point sampled.
std::optional<double> constantRatio(const S &a, const S &b) {
    const Expression top = compiled(a);
    const Expression bottom = compiled(b);
    if (!top.isValid() || !bottom.isValid())
        return std::nullopt;
    static const double points[] = {0.31, 0.77, 1.29, 1.83, 2.41, -0.53, -1.17, 0.05, 3.7, -2.6};
    std::optional<double> ratio;
    int agreed = 0;
    for (double x : points) {
        const double p = top.evaluate(x);
        const double q = bottom.evaluate(x);
        if (!std::isfinite(p) || !std::isfinite(q) || std::fabs(q) < 1e-9)
            continue;
        const double r = p / q;
        if (!ratio)
            ratio = r;
        else if (std::fabs(r - *ratio) > 1e-8 * std::max(1.0, std::fabs(*ratio)))
            return std::nullopt;
        ++agreed;
    }
    if (agreed < 3 || !ratio || std::fabs(*ratio) < 1e-12)
        return std::nullopt;
    long long p = 0;
    long long q = 1;
    if (rational(*ratio, &p, &q, 100))
        return double(p) / double(q);
    return ratio;
}

// ---- Derivative -----------------------------------------------------------

S diff(const S &s) {
    if (!hasX(s))
        return num(0);
    switch (s->kind) {
    case Sym::Num: return num(0);
    case Sym::X: return num(1);
    case Sym::Add: {
        std::vector<S> terms;
        for (const S &term : s->args) {
            const S d = diff(term);
            if (!d)
                return nullptr;
            terms.push_back(d);
        }
        return sum(terms);
    }
    case Sym::Mul: {
        std::vector<S> terms;
        for (size_t i = 0; i < s->args.size(); ++i) {
            const S d = diff(s->args[i]);
            if (!d)
                return nullptr;
            std::vector<S> factors = s->args;
            factors[i] = d;
            terms.push_back(product(factors));
        }
        return sum(terms);
    }
    case Sym::Pow: {
        const S &base = s->args[0];
        const S &exponent = s->args[1];
        const S db = diff(base);
        const S de = diff(exponent);
        if (!db || !de)
            return nullptr;
        if (!hasX(exponent))
            return product({exponent, power(base, sum({exponent, num(-1)})), db});
        return product({s, sum({product({de, fn("ln", base)}),
                                product({exponent, db, inverse(base)})})});
    }
    case Sym::Fn: {
        if (s->args.size() != 1)
            return nullptr;
        const S &u = s->args[0];
        const S du = diff(u);
        if (!du)
            return nullptr;
        const QString &name = s->name;
        const S one = num(1);
        const S half = num(-0.5);
        S outer;
        if (name == QLatin1String("sin")) outer = fn("cos", u);
        else if (name == QLatin1String("cos")) outer = negate(fn("sin", u));
        else if (name == QLatin1String("tan")) outer = power(fn("cos", u), num(-2));
        else if (name == QLatin1String("cot")) outer = negate(power(fn("sin", u), num(-2)));
        else if (name == QLatin1String("sec")) outer = product({fn("sec", u), fn("tan", u)});
        else if (name == QLatin1String("csc")) outer = negate(product({fn("csc", u), fn("cot", u)}));
        else if (name == QLatin1String("asin")) outer = power(sum({one, negate(squared(u))}), half);
        else if (name == QLatin1String("acos")) outer = negate(power(sum({one, negate(squared(u))}), half));
        else if (name == QLatin1String("atan")) outer = inverse(sum({squared(u), one}));
        else if (name == QLatin1String("acot")) outer = negate(inverse(sum({squared(u), one})));
        else if (name == QLatin1String("sinh")) outer = fn("cosh", u);
        else if (name == QLatin1String("cosh")) outer = fn("sinh", u);
        else if (name == QLatin1String("tanh")) outer = power(fn("cosh", u), num(-2));
        else if (name == QLatin1String("asinh")) outer = power(sum({squared(u), one}), half);
        else if (name == QLatin1String("acosh")) outer = power(sum({squared(u), num(-1)}), half);
        else if (name == QLatin1String("atanh")) outer = inverse(sum({one, negate(squared(u))}));
        else if (name == QLatin1String("exp")) outer = s;
        else if (name == QLatin1String("ln")) outer = inverse(u);
        else if (name == QLatin1String("abs")) outer = fn("sign", u);
        else if (name == QLatin1String("sign") || name == QLatin1String("floor")
                 || name == QLatin1String("ceil") || name == QLatin1String("round"))
            return num(0);
        else
            return nullptr;
        return product({outer, du});
    }
    }
    return nullptr;
}

// ---- Polynomials ----------------------------------------------------------

using Poly = std::vector<double>;  // coefficients, constant first

void trim(Poly &p) {
    while (p.size() > 1 && p.back() == 0)
        p.pop_back();
}
int degree(const Poly &p) {
    return (p.size() == 1 && p[0] == 0) ? -1 : int(p.size()) - 1;
}
Poly polyAdd(const Poly &a, const Poly &b) {
    Poly r(std::max(a.size(), b.size()), 0.0);
    for (size_t i = 0; i < a.size(); ++i) r[i] += a[i];
    for (size_t i = 0; i < b.size(); ++i) r[i] += b[i];
    trim(r);
    return r;
}
Poly polyMul(const Poly &a, const Poly &b) {
    Poly r(a.size() + b.size() - 1, 0.0);
    for (size_t i = 0; i < a.size(); ++i)
        for (size_t j = 0; j < b.size(); ++j)
            r[i + j] += a[i] * b[j];
    trim(r);
    return r;
}
Poly polyScale(const Poly &a, double k) {
    Poly r = a;
    for (double &c : r) c *= k;
    trim(r);
    return r;
}
Poly polyDerivative(const Poly &p) {
    if (p.size() <= 1)
        return {0.0};
    Poly r(p.size() - 1);
    for (size_t i = 1; i < p.size(); ++i)
        r[i - 1] = p[i] * double(i);
    trim(r);
    return r;
}
Poly polyIntegral(const Poly &p) {
    Poly r(p.size() + 1, 0.0);
    for (size_t i = 0; i < p.size(); ++i)
        r[i + 1] = p[i] / double(i + 1);
    trim(r);
    return r;
}
double polyAt(const Poly &p, double x) {
    double value = 0;
    for (size_t i = p.size(); i-- > 0;)
        value = value * x + p[i];
    return value;
}
// Long division: n = quotient·d + remainder.
void polyDivide(Poly n, const Poly &d, Poly *quotient, Poly *remainder) {
    const int dn = degree(d);
    Poly q(std::max(1, degree(n) - dn + 1), 0.0);
    for (int i = degree(n); i >= dn && i >= 0; --i) {
        const double c = n[i] / d[dn];
        q[i - dn] = c;
        for (int j = 0; j <= dn; ++j)
            n[i - dn + j] -= c * d[j];
        n[i] = 0;
    }
    // Cancellation leaves dust like 1e-17 where a coefficient should be zero.
    double scale = 0;
    for (double c : n) scale = std::max(scale, std::fabs(c));
    for (double &c : n)
        if (std::fabs(c) < 1e-12 * std::max(1.0, scale)) c = 0;
    trim(n);
    trim(q);
    *quotient = q;
    *remainder = n;
}

std::optional<Poly> poly(const S &s) {
    switch (s->kind) {
    case Sym::Num: return Poly{s->value};
    case Sym::X: return Poly{0.0, 1.0};
    case Sym::Add: {
        Poly r{0.0};
        for (const S &term : s->args) {
            const auto p = poly(term);
            if (!p) return std::nullopt;
            r = polyAdd(r, *p);
        }
        return r;
    }
    case Sym::Mul: {
        Poly r{1.0};
        for (const S &factor : s->args) {
            const auto p = poly(factor);
            if (!p) return std::nullopt;
            r = polyMul(r, *p);
            if (r.size() > 41) return std::nullopt;
        }
        return r;
    }
    case Sym::Pow: {
        const S &exponent = s->args[1];
        if (!isNum(exponent) || exponent->value != std::round(exponent->value)
                || exponent->value < 0 || exponent->value > 20)
            return std::nullopt;
        const auto base = poly(s->args[0]);
        if (!base) return std::nullopt;
        Poly r{1.0};
        for (int i = 0; i < int(exponent->value); ++i)
            r = polyMul(r, *base);
        if (r.size() > 41) return std::nullopt;
        return r;
    }
    case Sym::Fn: return std::nullopt;
    }
    return std::nullopt;
}

S polySym(const Poly &p) {
    std::vector<S> terms;
    for (size_t k = p.size(); k-- > 0;) {
        if (p[k] != 0)
            terms.push_back(product({num(p[k]), power(var(), num(double(k)))}));
    }
    return sum(terms);
}

struct Linear {
    double a;
    double b;
};

std::optional<Linear> linear(const S &s) {
    const auto p = poly(s);
    if (!p || p->size() != 2 || (*p)[1] == 0)
        return std::nullopt;
    return Linear{(*p)[1], (*p)[0]};
}

// ---- Integration ----------------------------------------------------------

S integrate(const S &f, int depth);

// ∫ F(u) du for the functions with a textbook antiderivative.
S tableIntegral(const QString &name, const S &u) {
    const S one = num(1);
    const S half = num(0.5);
    const S u2 = squared(u);
    const auto uTimes = [&u, &name]() { return product({u, call(name, u)}); };
    if (name == QLatin1String("sin")) return negate(fn("cos", u));
    if (name == QLatin1String("cos")) return fn("sin", u);
    if (name == QLatin1String("tan")) return negate(lnAbs(fn("cos", u)));
    if (name == QLatin1String("cot")) return lnAbs(fn("sin", u));
    if (name == QLatin1String("sec")) return lnAbs(sum({fn("sec", u), fn("tan", u)}));
    if (name == QLatin1String("csc")) return negate(lnAbs(sum({fn("csc", u), fn("cot", u)})));
    if (name == QLatin1String("exp")) return fn("exp", u);
    if (name == QLatin1String("ln")) return sum({product({u, fn("ln", u)}), negate(u)});
    if (name == QLatin1String("asin"))
        return sum({uTimes(), power(sum({one, negate(u2)}), half)});
    if (name == QLatin1String("acos"))
        return sum({uTimes(), negate(power(sum({one, negate(u2)}), half))});
    if (name == QLatin1String("atan"))
        return sum({uTimes(), product({num(-0.5), fn("ln", sum({u2, one}))})});
    if (name == QLatin1String("acot"))
        return sum({uTimes(), product({half, fn("ln", sum({u2, one}))})});
    if (name == QLatin1String("sinh")) return fn("cosh", u);
    if (name == QLatin1String("cosh")) return fn("sinh", u);
    if (name == QLatin1String("tanh")) return fn("ln", fn("cosh", u));
    if (name == QLatin1String("asinh"))
        return sum({uTimes(), negate(power(sum({u2, one}), half))});
    if (name == QLatin1String("acosh"))
        return sum({uTimes(), negate(power(sum({u2, num(-1)}), half))});
    if (name == QLatin1String("atanh"))
        return sum({uTimes(), product({half, fn("ln", sum({one, negate(u2)}))})});
    if (name == QLatin1String("abs")) return product({half, u, fn("abs", u)});
    if (name == QLatin1String("sign")) return fn("abs", u);
    return nullptr;
}

// ∫ u^n du, with ln|u| for n = -1.
S powerIntegral(const S &u, const S &exponent) {
    if (isNum(exponent, -1))
        return lnAbs(u);
    const S raised = sum({exponent, num(1)});
    return product({power(u, raised), inverse(raised)});
}

// sin²u, sec²u and the like of u = ax + b, by the double-angle identities.
S squaredTrig(const QString &name, const S &u) {
    const S twice = product({num(2), u});
    const S half = num(0.5);
    const S quarter = num(0.25);
    if (name == QLatin1String("sin"))
        return sum({product({half, u}), product({num(-0.25), fn("sin", twice)})});
    if (name == QLatin1String("cos"))
        return sum({product({half, u}), product({quarter, fn("sin", twice)})});
    if (name == QLatin1String("tan")) return sum({fn("tan", u), negate(u)});
    if (name == QLatin1String("cot")) return sum({negate(fn("cot", u)), negate(u)});
    if (name == QLatin1String("sec")) return fn("tan", u);
    if (name == QLatin1String("csc")) return negate(fn("cot", u));
    if (name == QLatin1String("sinh"))
        return sum({product({quarter, fn("sinh", twice)}), product({num(-0.5), u})});
    if (name == QLatin1String("cosh"))
        return sum({product({quarter, fn("sinh", twice)}), product({half, u})});
    if (name == QLatin1String("tanh")) return sum({u, negate(fn("tanh", u))});
    return nullptr;
}

// ∫ sinⁿ(u) dx = −sinⁿ⁻¹(u)·cos(u)/(na) + (n−1)/n·∫ sinⁿ⁻²(u) dx, and the
// same for cosine with the signs turned, with u = ax + b.
S sineCosinePower(const QString &name, const S &u, int n, int depth) {
    const double a = linear(u)->a;
    const bool sine = name == QLatin1String("sin");
    const S lower = integrate(power(call(name, u), num(n - 2)), depth + 1);
    if (!lower)
        return nullptr;
    const S first = product({num((sine ? -1.0 : 1.0) / (n * a)),
                             power(call(name, u), num(n - 1)),
                             fn(sine ? "cos" : "sin", u)});
    return sum({first, product({num(double(n - 1) / n), lower})});
}

QString reciprocalTrig(const QString &name) {
    static const QHash<QString, QString> reciprocals = {
        {"sin", "csc"}, {"cos", "sec"}, {"tan", "cot"},
        {"cot", "tan"}, {"sec", "cos"}, {"csc", "sin"},
    };
    return reciprocals.value(name);
}

// ∫ (αx² + βx + γ)^(±1/2) dx, by completing the square.
S quadraticRoot(const Poly &p, double exponent) {
    const double alpha = p[2];
    const double beta = p[1];
    const double gamma = p[0];
    const S root = power(polySym(p), num(0.5));
    if (exponent < 0) {
        if (alpha < 0) {
            const double disc = beta * beta - 4 * alpha * gamma;
            if (disc <= 0)
                return nullptr;
            const double r = std::sqrt(disc);
            return product({num(1 / std::sqrt(-alpha)),
                            fn("asin", polySym({-beta / r, -2 * alpha / r}))});
        }
        const double s = std::sqrt(alpha);
        return product({num(1 / s),
                        lnAbs(sum({polySym({beta / (2 * s), s}), root}))});
    }
    // t = x + h, and αt² + k is what is under the root.
    const double h = beta / (2 * alpha);
    const double k = gamma - beta * beta / (4 * alpha);
    const S t = polySym({h, 1});
    const S first = product({num(0.5), t, root});
    if (alpha < 0) {
        if (k <= 0)
            return nullptr;
        return sum({first, product({num(k / (2 * std::sqrt(-alpha))),
                                    fn("asin", product({num(std::sqrt(-alpha / k)), t}))})});
    }
    const double s = std::sqrt(alpha);
    return sum({first, product({num(k / (2 * s)), lnAbs(sum({product({num(s), t}), root}))})});
}

// A ratio of polynomials, when the denominator is a power of a linear
// factor, a quadratic, or a product of distinct linear factors.
S integrateRational(const S &f) {
    const std::vector<S> factors = f->kind == Sym::Mul ? f->args : std::vector<S>{f};
    Poly numerator{1.0};
    std::vector<std::pair<Poly, int>> denominators;
    for (const S &factor : factors) {
        if (factor->kind == Sym::Pow && isNum(factor->args[1])) {
            const double e = factor->args[1]->value;
            if (e < 0 && e == std::round(e)) {
                const auto base = poly(factor->args[0]);
                if (!base || degree(*base) < 1)
                    return nullptr;
                denominators.push_back({*base, int(-e)});
                continue;
            }
        }
        const auto p = poly(factor);
        if (!p)
            return nullptr;
        numerator = polyMul(numerator, *p);
    }
    if (denominators.empty())
        return nullptr;

    Poly denominator{1.0};
    for (const auto &[base, times] : denominators)
        for (int i = 0; i < times; ++i)
            denominator = polyMul(denominator, base);

    Poly quotient;
    Poly remainder;
    polyDivide(numerator, denominator, &quotient, &remainder);
    std::vector<S> parts{polySym(polyIntegral(quotient))};
    if (degree(remainder) < 0)
        return sum(parts);

    if (denominators.size() == 1 && degree(denominators[0].first) == 1) {
        // r(x) / (ax + b)^n: write r in powers of u = ax + b.
        const double a = denominators[0].first[1];
        const double b = denominators[0].first[0];
        const int n = denominators[0].second;
        const S u = polySym(denominators[0].first);
        Poly inU{0.0};
        Poly xPower{1.0};
        for (size_t k = 0; k < remainder.size(); ++k) {
            inU = polyAdd(inU, polyScale(xPower, remainder[k]));
            xPower = polyMul(xPower, {-b / a, 1 / a});
        }
        for (size_t j = 0; j < inU.size(); ++j) {
            if (inU[j] == 0)
                continue;
            parts.push_back(product({num(inU[j] / a),
                                     powerIntegral(u, num(double(int(j) - n)))}));
        }
        return sum(parts);
    }

    if (degree(denominator) == 2) {
        const double alpha = denominator[2];
        const double beta = denominator[1];
        const double gamma = denominator[0];
        const double p = remainder.size() > 1 ? remainder[1] : 0;
        const double q = remainder[0];
        const double disc = beta * beta - 4 * alpha * gamma;
        const double scale = std::max({beta * beta, std::fabs(4 * alpha * gamma), 1e-300});
        // The part that is a multiple of D′ integrates to ln|D|.
        if (p != 0) {
            const S logarithm = disc < 0 && alpha > 0 ? fn("ln", polySym(denominator))
                                                      : lnAbs(polySym(denominator));
            parts.push_back(product({num(p / (2 * alpha)), logarithm}));
        }
        const double s = q - p * beta / (2 * alpha);
        if (s != 0) {
            if (std::fabs(disc) <= 1e-12 * scale) {
                const double h = -beta / (2 * alpha);
                parts.push_back(product({num(-s / alpha), inverse(polySym({-h, 1}))}));
            } else if (disc < 0) {
                const double r = std::sqrt(-disc);
                parts.push_back(product({num(2 * s / r),
                                         fn("atan", polySym({beta / r, 2 * alpha / r}))}));
            } else {
                const double r = std::sqrt(disc);
                const double x1 = (-beta + r) / (2 * alpha);
                const double x2 = (-beta - r) / (2 * alpha);
                parts.push_back(product({num(s / r), lnAbs(polySym({-x1, 1}))}));
                parts.push_back(product({num(-s / r), lnAbs(polySym({-x2, 1}))}));
            }
        }
        return sum(parts);
    }

    // Distinct linear factors: Σ r(xᵢ)/D′(xᵢ) · ln|x − xᵢ|.
    const Poly slope = polyDerivative(denominator);
    for (const auto &[base, times] : denominators) {
        if (degree(base) != 1 || times != 1)
            return nullptr;
        const double root = -base[0] / base[1];
        const double d = polyAt(slope, root);
        if (std::fabs(d) < 1e-12)
            return nullptr;
        parts.push_back(product({num(polyAt(remainder, root) / d), lnAbs(polySym({-root, 1}))}));
    }
    return sum(parts);
}

// ∫ f(g(x))·g′(x) dx = F(g(x)): one factor is a function of g, and the rest
// is a constant times g′.
S integrateBySubstitution(const std::vector<S> &factors) {
    for (size_t i = 0; i < factors.size(); ++i) {
        const S &h = factors[i];
        std::vector<S> others;
        for (size_t j = 0; j < factors.size(); ++j)
            if (j != i) others.push_back(factors[j]);
        const S rest = product(others);

        std::vector<std::pair<S, std::function<S(const S &)>>> candidates;
        // h itself as u: ∫ u du = u²/2.
        candidates.push_back({h, [](const S &u) { return product({num(0.5), squared(u)}); }});
        if (h->kind == Sym::Pow && !hasX(h->args[1])) {
            const S exponent = h->args[1];
            candidates.push_back({h->args[0], [exponent](const S &u) {
                                      return powerIntegral(u, exponent);
                                  }});
        }
        if (h->kind == Sym::Pow && !hasX(h->args[0])) {
            const S base = h->args[0];
            candidates.push_back({h->args[1], [base](const S &u) {
                                      return product({power(base, u), inverse(fn("ln", base))});
                                  }});
        }
        if (h->kind == Sym::Fn && h->args.size() == 1) {
            const QString name = h->name;
            if (tableIntegral(name, var()))
                candidates.push_back({h->args[0], [name](const S &u) {
                                          return tableIntegral(name, u);
                                      }});
        }

        for (const auto &[g, outer] : candidates) {
            if (!hasX(g) || g->kind == Sym::X)
                continue;
            const S dg = diff(g);
            if (!dg || !hasX(rest) != !hasX(dg))
                continue;
            const auto k = constantRatio(rest, dg);
            if (k)
                return product({num(*k), outer(g)});
        }
    }
    return nullptr;
}

bool isLinearIn(const S &s, const char *name) {
    return isFn(s, name) && linear(s->args[0]);
}

// e^(px + b) or c^(px + b), with its rate p.
std::optional<double> exponentialRate(const S &s) {
    if (isFn(s, "exp")) {
        if (const auto l = linear(s->args[0]))
            return l->a;
    } else if (s->kind == Sym::Pow && isNum(s->args[0]) && s->args[0]->value > 0) {
        if (const auto l = linear(s->args[1]))
            return l->a * std::log(s->args[0]->value);
    }
    return std::nullopt;
}

// ∫ e^(px)·sin(cx) and ∫ e^(px)·cos(cx), which come back to themselves
// after integrating by parts twice.
S integrateExpTrig(const std::vector<S> &factors) {
    if (factors.size() != 2)
        return nullptr;
    for (int i = 0; i < 2; ++i) {
        const S &e = factors[i];
        const S &t = factors[1 - i];
        const auto p = exponentialRate(e);
        if (!p || !(isLinearIn(t, "sin") || isLinearIn(t, "cos")))
            continue;
        const S &u = t->args[0];
        const double c = linear(u)->a;
        const double d = *p * *p + c * c;
        const bool sine = t->name == QLatin1String("sin");
        const S sinU = fn("sin", u);
        const S cosU = fn("cos", u);
        const S inner = sine ? sum({product({num(*p / d), sinU}), product({num(-c / d), cosU})})
                             : sum({product({num(*p / d), cosU}), product({num(c / d), sinU})});
        return product({e, inner});
    }
    return nullptr;
}

bool repeatedlyIntegrable(const S &s) {
    return exponentialRate(s) || isLinearIn(s, "sin") || isLinearIn(s, "cos")
        || isLinearIn(s, "sinh") || isLinearIn(s, "cosh");
}

bool inverseLike(const S &s) {
    static const char *names[] = {"ln", "atan", "asin", "acos", "acot",
                                  "asinh", "acosh", "atanh"};
    for (const char *name : names)
        if (isFn(s, name)) return true;
    return false;
}

// ∫ P(x)·g(x) with P a polynomial: tabular integration when g is e^x or a
// sine, and ∫ P·h = Q·h − ∫ Q·h′ when h is a logarithm or inverse function.
S integrateByParts(const std::vector<S> &factors, int depth) {
    for (size_t i = 0; i < factors.size(); ++i) {
        const S &g = factors[i];
        std::vector<S> others;
        for (size_t j = 0; j < factors.size(); ++j)
            if (j != i) others.push_back(factors[j]);
        const auto p = poly(product(others));
        if (!p || degree(*p) < 0)
            continue;

        if (repeatedlyIntegrable(g) && degree(*p) <= 12 && degree(*p) >= 1) {
            std::vector<S> terms;
            S antiderivative = g;
            Poly d = *p;
            double sign = 1;
            while (degree(d) >= 0) {
                antiderivative = integrate(antiderivative, depth + 1);
                if (!antiderivative)
                    return nullptr;
                terms.push_back(product({num(sign), polySym(d), antiderivative}));
                d = polyDerivative(d);
                sign = -sign;
            }
            return sum(terms);
        }

        if (inverseLike(g)) {
            const S q = polySym(polyIntegral(*p));
            const S dg = diff(g);
            if (!dg)
                continue;
            const S rest = integrate(product({q, dg}), depth + 1);
            if (rest)
                return sum({product({q, g}), negate(rest)});
        }
    }
    return nullptr;
}

S integratePower(const S &f, int depth) {
    const S &base = f->args[0];
    const S &exponent = f->args[1];
    if (!hasX(exponent)) {
        if (const auto l = linear(base))
            return product({num(1 / l->a), powerIntegral(base, exponent)});
        if (base->kind == Sym::Fn && isNum(exponent)) {
            const auto l = linear(base->args[0]);
            const double e = exponent->value;
            if (l && e == 2) {
                if (const S r = squaredTrig(base->name, base->args[0]))
                    return product({num(1 / l->a), r});
            }
            if (l && e >= 3 && e <= 12 && e == std::round(e)
                    && (base->name == QLatin1String("sin") || base->name == QLatin1String("cos"))) {
                if (const S r = sineCosinePower(base->name, base->args[0], int(e), depth))
                    return r;
            }
            const QString reciprocal = reciprocalTrig(base->name);
            if (!reciprocal.isEmpty() && e < 0 && e == std::round(e))
                return integrate(power(call(reciprocal, base->args[0]), num(-e)), depth + 1);
        }
        const auto p = poly(base);
        if (p && degree(*p) == 2 && (isNum(exponent, 0.5) || isNum(exponent, -0.5))) {
            if (const S r = quadraticRoot(*p, exponent->value))
                return r;
        }
        if (isNum(exponent) && exponent->value < 0) {
            if (const S r = integrateRational(f))
                return r;
        }
    } else if (!hasX(base)) {
        if (const auto l = linear(exponent))
            return product({f, inverse(fn("ln", base)), num(1 / l->a)});
    }
    if (const S r = integrateBySubstitution({f}))
        return r;
    if (const auto p = poly(f))
        return polySym(polyIntegral(*p));
    return nullptr;
}

S integrate(const S &f, int depth) {
    if (depth > maxDepth)
        return nullptr;
    if (!hasX(f))
        return product({f, var()});
    switch (f->kind) {
    case Sym::Num:
    case Sym::X:
        return product({num(0.5), squared(var())});
    case Sym::Add: {
        std::vector<S> terms;
        for (const S &term : f->args) {
            const S r = integrate(term, depth);
            if (!r)
                return nullptr;
            terms.push_back(r);
        }
        return sum(terms);
    }
    case Sym::Mul: {
        std::vector<S> constants;
        std::vector<S> varying;
        for (const S &factor : f->args)
            (hasX(factor) ? varying : constants).push_back(factor);
        if (!constants.empty()) {
            const S r = integrate(product(varying), depth);
            if (!r)
                return nullptr;
            constants.push_back(r);
            return product(constants);
        }
        if (const S r = integrateRational(f)) return r;
        if (const S r = integrateBySubstitution(varying)) return r;
        if (const S r = integrateExpTrig(varying)) return r;
        if (const S r = integrateByParts(varying, depth)) return r;
        if (const auto p = poly(f)) return polySym(polyIntegral(*p));
        return nullptr;
    }
    case Sym::Pow:
        return integratePower(f, depth);
    case Sym::Fn:
        if (f->args.size() == 1) {
            if (const auto l = linear(f->args[0])) {
                if (const S r = tableIntegral(f->name, f->args[0]))
                    return product({num(1 / l->a), r});
            }
        }
        if (const S r = integrateBySubstitution({f})) return r;
        if (const S r = integrateByParts({f}, depth)) return r;
        return nullptr;
    }
    return nullptr;
}

// F′ = f at points spread over a few scales. Each slope is taken twice,
// with steps h and h/2: where the two disagree the point sits next to a
// pole or a jump, as tan(x) does near π/2, and it proves nothing either way.
bool differentiatesTo(const Expression &F, const Expression &f) {
    int checked = 0;
    for (double scale : {1.0, 0.1, 10.0}) {
        for (int k = 0; k < 23; ++k) {
            const double x = (-4.87 + 0.43 * k) * scale;
            const double h = 1e-4 * std::max(1.0, std::fabs(x));
            const double value = f.evaluate(x);
            const double here = F.evaluate(x);
            const double samples[4] = {F.evaluate(x - h), F.evaluate(x - h / 2),
                                       F.evaluate(x + h / 2), F.evaluate(x + h)};
            if (!std::isfinite(value) || !std::isfinite(here)
                    || !std::all_of(samples, samples + 4, [](double v) { return std::isfinite(v); }))
                continue;
            const double wide = (samples[3] - samples[0]) / (2 * h);
            const double narrow = (samples[2] - samples[1]) / h;
            const double tolerance = 1e-6 * (1 + std::fabs(value))
                + 1e-13 * (1 + std::fabs(here)) / h;
            if (std::fabs(wide - narrow) > tolerance)
                continue;
            if (std::fabs((4 * narrow - wide) / 3 - value) > tolerance)
                return false;
            ++checked;
        }
    }
    return checked >= 4;
}
}

QString antiderivative(const QString &function) {
    const Expression f = Expression::compile(Expression::withoutAssignment(function),
                                             {QStringLiteral("x")});
    if (!f.isValid())
        return QString();
    const S F = integrate(fromTerm(f.term()), 0);
    if (!F)
        return QString();
    const QString text = key(F);
    const Expression check = Expression::compile(text, {QStringLiteral("x")});
    if (!check.isValid() || !differentiatesTo(check, f))
        return QString();
    return text;
}
