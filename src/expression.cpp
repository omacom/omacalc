#include "expression.h"

#include <QCoreApplication>
#include <QHash>
#include <QLocale>
#include <QRegularExpression>
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>

namespace {
constexpr double pi = 3.14159265358979323846;
constexpr double notANumber = std::numeric_limits<double>::quiet_NaN();
constexpr double infinity = std::numeric_limits<double>::infinity();

QString tr(const char *text) {
    return QCoreApplication::translate("Expression", text);
}

double cot(double x) { return 1.0 / std::tan(x); }
double sec(double x) { return 1.0 / std::cos(x); }
double csc(double x) { return 1.0 / std::sin(x); }
double acot(double x) { return x == 0 ? pi / 2 : std::atan(1.0 / x); }
double sign(double x) { return x > 0 ? 1.0 : (x < 0 ? -1.0 : 0.0); }
double log10Of(double x) { return std::log10(x); }
double logBase(double x, double base) { return std::log(x) / std::log(base); }
double root(double x, double n) {
    // An odd root of a negative number is real: root(-8, 3) is -2.
    if (x < 0 && std::floor(n) == n && std::fmod(std::fabs(n), 2.0) == 1.0)
        return -std::pow(-x, 1.0 / n);
    return std::pow(x, 1.0 / n);
}
double modulo(double a, double b) {
    const double r = std::fmod(a, b);
    return (r != 0 && ((r < 0) != (b < 0))) ? r + b : r;
}
double minOf(double a, double b) { return std::fmin(a, b); }
double maxOf(double a, double b) { return std::fmax(a, b); }
double factorial(double n) { return std::tgamma(n + 1.0); }

// Powers of a negative base with a fraction like 1/3 have no real value in
// std::pow, but x^(1/3) is expected to draw for negative x on a graph.
double power(double base, double exponent) {
    if (base < 0 && std::floor(exponent) != exponent) {
        for (int denominator = 3; denominator <= 15; denominator += 2) {
            const double numerator = exponent * denominator;
            if (std::fabs(numerator - std::round(numerator)) < 1e-9) {
                const double magnitude = std::pow(-base, exponent);
                return std::fmod(std::fabs(std::round(numerator)), 2.0) == 1.0
                    ? -magnitude : magnitude;
            }
        }
    }
    return std::pow(base, exponent);
}

enum class Trig { None, Angle, Inverse };

struct Function1 {
    double (*apply)(double);
    Trig trig;
};
struct Function2 {
    double (*apply)(double, double);
};

const QHash<QString, Function1> &unaryFunctions() {
    static const QHash<QString, Function1> functions = {
        {"sin", {static_cast<double (*)(double)>(std::sin), Trig::Angle}},
        {"cos", {static_cast<double (*)(double)>(std::cos), Trig::Angle}},
        {"tan", {static_cast<double (*)(double)>(std::tan), Trig::Angle}},
        {"tg", {static_cast<double (*)(double)>(std::tan), Trig::Angle}},
        {"cot", {cot, Trig::Angle}},
        {"ctg", {cot, Trig::Angle}},
        {"sec", {sec, Trig::Angle}},
        {"csc", {csc, Trig::Angle}},
        {"asin", {static_cast<double (*)(double)>(std::asin), Trig::Inverse}},
        {"acos", {static_cast<double (*)(double)>(std::acos), Trig::Inverse}},
        {"atan", {static_cast<double (*)(double)>(std::atan), Trig::Inverse}},
        {"acot", {acot, Trig::Inverse}},
        {"arcsin", {static_cast<double (*)(double)>(std::asin), Trig::Inverse}},
        {"arccos", {static_cast<double (*)(double)>(std::acos), Trig::Inverse}},
        {"arctan", {static_cast<double (*)(double)>(std::atan), Trig::Inverse}},
        {"arctg", {static_cast<double (*)(double)>(std::atan), Trig::Inverse}},
        {"sinh", {static_cast<double (*)(double)>(std::sinh), Trig::None}},
        {"cosh", {static_cast<double (*)(double)>(std::cosh), Trig::None}},
        {"tanh", {static_cast<double (*)(double)>(std::tanh), Trig::None}},
        {"asinh", {static_cast<double (*)(double)>(std::asinh), Trig::None}},
        {"acosh", {static_cast<double (*)(double)>(std::acosh), Trig::None}},
        {"atanh", {static_cast<double (*)(double)>(std::atanh), Trig::None}},
        {"sqrt", {static_cast<double (*)(double)>(std::sqrt), Trig::None}},
        {"cbrt", {static_cast<double (*)(double)>(std::cbrt), Trig::None}},
        {"abs", {static_cast<double (*)(double)>(std::fabs), Trig::None}},
        {"ln", {static_cast<double (*)(double)>(std::log), Trig::None}},
        {"lg", {log10Of, Trig::None}},
        {"log2", {static_cast<double (*)(double)>(std::log2), Trig::None}},
        {"exp", {static_cast<double (*)(double)>(std::exp), Trig::None}},
        {"floor", {static_cast<double (*)(double)>(std::floor), Trig::None}},
        {"ceil", {static_cast<double (*)(double)>(std::ceil), Trig::None}},
        {"round", {static_cast<double (*)(double)>(std::round), Trig::None}},
        {"sign", {sign, Trig::None}},
        {"sgn", {sign, Trig::None}},
        {"gamma", {static_cast<double (*)(double)>(std::tgamma), Trig::None}},
    };
    return functions;
}

const QHash<QString, Function2> &binaryFunctions() {
    static const QHash<QString, Function2> functions = {
        {"root", {root}},
        {"mod", {modulo}},
        {"min", {minOf}},
        {"max", {maxOf}},
        {"pow", {power}},
    };
    return functions;
}

const QHash<QString, double> &constants() {
    static const QHash<QString, double> values = {
        {"pi", pi}, {"e", 2.71828182845904523536}, {"tau", 2 * pi},
        {"inf", infinity}, {"infinity", infinity},
    };
    return values;
}

bool isFunctionName(const QString &name) {
    // log takes one argument (base 10) or two (number and base).
    return name == QStringLiteral("log") || unaryFunctions().contains(name)
        || binaryFunctions().contains(name);
}
}

struct Expression::Node {
    enum Kind { Number, Variable, Negate, Add, Subtract, Multiply, Divide, Power,
                Call1, Call2, Factorial };
    Kind kind = Number;
    double value = 0;
    int variable = 0;
    double argumentScale = 1;
    double resultScale = 1;
    double (*apply1)(double) = nullptr;
    double (*apply2)(double, double) = nullptr;
    // The function's name as typed, such as "sin" or "abs" for |x|.
    QString name;
    std::shared_ptr<Node> left;
    std::shared_ptr<Node> right;

    double evaluate(const double *variables) const {
        switch (kind) {
        case Number: return value;
        case Variable: return variables ? variables[variable] : notANumber;
        case Negate: return -left->evaluate(variables);
        case Add: return left->evaluate(variables) + right->evaluate(variables);
        case Subtract: return left->evaluate(variables) - right->evaluate(variables);
        case Multiply: return left->evaluate(variables) * right->evaluate(variables);
        case Divide: return left->evaluate(variables) / right->evaluate(variables);
        case Power: return power(left->evaluate(variables), right->evaluate(variables));
        case Call1: return apply1(left->evaluate(variables) * argumentScale) * resultScale;
        case Call2: return apply2(left->evaluate(variables), right->evaluate(variables));
        case Factorial: return factorial(left->evaluate(variables));
        }
        return notANumber;
    }
};

namespace {
using Node = Expression::Node;
using NodePtr = std::shared_ptr<Node>;

struct Token {
    enum Kind { End, Number, Name, Plus, Minus, Times, Divide, Caret, Open, Close,
                Comma, Bar, Bang };
    Kind kind = End;
    double value = 0;
    QString text;
};

NodePtr number(double value) {
    auto node = std::make_shared<Node>();
    node->value = value;
    return node;
}

NodePtr combine(Node::Kind kind, NodePtr left, NodePtr right = nullptr) {
    auto node = std::make_shared<Node>();
    node->kind = kind;
    node->left = std::move(left);
    node->right = std::move(right);
    return node;
}

class Parser {
public:
    Parser(const QStringList &variables, bool degrees)
        : m_variables(variables), m_degrees(degrees) {}

    NodePtr parse(const QString &text, QString *error) {
        if (!tokenize(text, error))
            return nullptr;
        if (m_tokens.size() == 1) {
            *error = tr("Enter an expression");
            return nullptr;
        }
        NodePtr root = parseSum();
        if (root && peek().kind != Token::End)
            fail(unexpected(peek()));
        if (!m_error.isEmpty()) {
            *error = m_error;
            return nullptr;
        }
        return root;
    }

    std::vector<bool> used() const { return m_used; }

private:
    bool tokenize(const QString &source, QString *error) {
        QString text = source;
        text.replace(QStringLiteral("**"), QStringLiteral("^"));
        text.replace(QChar(0x00D7), QLatin1Char('*'));   // ×
        text.replace(QChar(0x00B7), QLatin1Char('*'));   // ·
        text.replace(QChar(0x22C5), QLatin1Char('*'));   // ⋅
        text.replace(QChar(0x00F7), QLatin1Char('/'));   // ÷
        text.replace(QChar(0x2212), QLatin1Char('-'));   // −
        text.replace(QChar(0x2013), QLatin1Char('-'));   // –
        text.replace(QChar(0x03C0), QStringLiteral(" pi "));   // π
        text.replace(QChar(0x03C4), QStringLiteral(" tau "));  // τ
        text.replace(QChar(0x221E), QStringLiteral(" inf "));  // ∞
        text.replace(QChar(0x221A), QStringLiteral(" sqrt ")); // √
        text.replace(QChar(0x00B2), QStringLiteral("^2"));     // ²
        text.replace(QChar(0x00B3), QStringLiteral("^3"));     // ³
        m_used.assign(m_variables.size(), false);

        // For each open parenthesis, whether it holds a function's arguments,
        // where a comma separates them rather than marking a decimal.
        std::vector<bool> argumentLists;
        static const QRegularExpression grouped(
            QStringLiteral("\\d{1,3}(,\\d{3}){2,}(?!\\d)"));

        int i = 0;
        while (i < text.size()) {
            const QChar c = text.at(i);
            if (c.isSpace()) {
                ++i;
            } else if (c.isDigit() || (c == QLatin1Char('.') && i + 1 < text.size()
                                       && text.at(i + 1).isDigit())) {
                int end = i;
                QString digits;
                // A decimal comma, as typed in much of Europe and by the
                // numpad there: 2,5 is 2.5, while max(1,5) keeps two arguments.
                const bool commaIsDecimal = argumentLists.empty() || !argumentLists.back();
                // 1,234,567 is grouped thousands, as this calculator shows them.
                const QRegularExpressionMatch groups = commaIsDecimal
                    ? grouped.match(text, i, QRegularExpression::NormalMatch,
                                    QRegularExpression::AnchorAtOffsetMatchOption)
                    : QRegularExpressionMatch();
                if (groups.hasMatch()) {
                    digits = groups.captured(0);
                    digits.remove(QLatin1Char(','));
                    end = i + groups.capturedLength(0);
                } else {
                    while (end < text.size() && text.at(end).isDigit())
                        ++end;
                    digits = text.mid(i, end - i);
                }
                if (end + 1 < text.size() && text.at(end + 1).isDigit()
                        && (text.at(end) == QLatin1Char('.')
                            || (text.at(end) == QLatin1Char(',') && commaIsDecimal && !groups.hasMatch()))) {
                    digits += QLatin1Char('.');
                    ++end;
                    const int fraction = end;
                    while (end < text.size() && text.at(end).isDigit())
                        ++end;
                    digits += text.mid(fraction, end - fraction);
                } else if (end < text.size() && text.at(end) == QLatin1Char('.')) {
                    ++end;  // "2." is 2.
                }
                // 1e5 is scientific notation, but 2e on its own is 2 × e.
                if (end < text.size() && (text.at(end) == QLatin1Char('e')
                                          || text.at(end) == QLatin1Char('E'))) {
                    int exponent = end + 1;
                    if (exponent < text.size() && (text.at(exponent) == QLatin1Char('+')
                                                   || text.at(exponent) == QLatin1Char('-')))
                        ++exponent;
                    if (exponent < text.size() && text.at(exponent).isDigit()) {
                        const int start = end;
                        end = exponent;
                        while (end < text.size() && text.at(end).isDigit())
                            ++end;
                        digits += text.mid(start, end - start);
                    }
                }
                Token token;
                token.kind = Token::Number;
                token.value = QLocale::c().toDouble(digits);
                token.text = text.mid(i, end - i);
                m_tokens.push_back(token);
                i = end;
            } else if (c.isLetter() || c == QLatin1Char('_')) {
                int end = i;
                while (end < text.size() && (text.at(end).isLetterOrNumber()
                                             || text.at(end) == QLatin1Char('_')))
                    ++end;
                if (!splitName(text.mid(i, end - i).toLower(), error))
                    return false;
                i = end;
            } else {
                Token token;
                token.text = QString(c);
                switch (c.unicode()) {
                case '+': token.kind = Token::Plus; break;
                case '-': token.kind = Token::Minus; break;
                case '*': token.kind = Token::Times; break;
                case '/': token.kind = Token::Divide; break;
                case '^': token.kind = Token::Caret; break;
                case '(': case '[': case '{':
                    token.kind = Token::Open;
                    argumentLists.push_back(!m_tokens.empty() && m_tokens.back().kind == Token::Name
                                            && isFunctionName(m_tokens.back().text));
                    break;
                case ')': case ']': case '}':
                    token.kind = Token::Close;
                    if (!argumentLists.empty())
                        argumentLists.pop_back();
                    break;
                case ',': case ';': token.kind = Token::Comma; break;
                case '|': token.kind = Token::Bar; break;
                case '!': token.kind = Token::Bang; break;
                default:
                    *error = tr("Unexpected “%1”").arg(c);
                    return false;
                }
                m_tokens.push_back(token);
                ++i;
            }
        }
        m_tokens.push_back(Token());
        return true;
    }

    bool isKnownName(const QString &name) const {
        return isFunctionName(name) || constants().contains(name)
            || m_variables.contains(name);
    }

    // Letters run together, as in "xsinx" or "2pix", are split into the
    // longest known names from the left, the way they are read on paper.
    bool splitName(const QString &word, QString *error) {
        int start = 0;
        while (start < word.size()) {
            // Digits inside a run, as in "x2" or "sin2x", are a number.
            if (word.at(start).isDigit()) {
                int end = start;
                while (end < word.size() && word.at(end).isDigit())
                    ++end;
                Token token;
                token.kind = Token::Number;
                token.text = word.mid(start, end - start);
                token.value = QLocale::c().toDouble(token.text);
                m_tokens.push_back(token);
                start = end;
                continue;
            }
            int length = word.size() - start;
            while (length > 0 && !isKnownName(word.mid(start, length)))
                --length;
            if (length == 0) {
                *error = tr("Unknown name “%1”").arg(word);
                return false;
            }
            Token token;
            token.kind = Token::Name;
            token.text = word.mid(start, length);
            m_tokens.push_back(token);
            start += length;
        }
        return true;
    }

    const Token &peek() const { return m_tokens[m_position]; }
    Token next() { return m_tokens[m_position++]; }
    bool accept(Token::Kind kind) {
        if (peek().kind != kind)
            return false;
        ++m_position;
        return true;
    }

    NodePtr fail(const QString &message) {
        if (m_error.isEmpty())
            m_error = message;
        return nullptr;
    }

    static QString unexpected(const Token &token) {
        if (token.kind == Token::End)
            return tr("The expression is incomplete");
        return tr("Unexpected “%1”").arg(token.text);
    }

    bool startsFactor() const {
        const Token::Kind kind = peek().kind;
        return kind == Token::Number || kind == Token::Name || kind == Token::Open
            || (kind == Token::Bar && m_barDepth == 0);
    }

    NodePtr parseSum() {
        NodePtr left = parseProduct();
        while (left) {
            if (accept(Token::Plus))
                left = combine(Node::Add, left, parseProduct());
            else if (accept(Token::Minus))
                left = combine(Node::Subtract, left, parseProduct());
            else
                break;
            if (!left->right)
                return nullptr;
        }
        return left;
    }

    NodePtr parseProduct() {
        NodePtr left = parseUnary();
        while (left) {
            Node::Kind kind;
            if (accept(Token::Times))
                kind = Node::Multiply;
            else if (accept(Token::Divide))
                kind = Node::Divide;
            else if (startsFactor())
                kind = Node::Multiply;  // 2x, 3(x + 1), (x + 1)(x - 1)
            else
                break;
            NodePtr right = parseUnary();
            if (!right)
                return nullptr;
            left = combine(kind, left, right);
        }
        return left;
    }

    NodePtr parseUnary() {
        if (accept(Token::Minus)) {
            NodePtr operand = parseUnary();
            return operand ? combine(Node::Negate, operand) : nullptr;
        }
        if (accept(Token::Plus))
            return parseUnary();
        return parsePower();
    }

    // Right-associative and above unary minus, so -2^2 is -4 and 2^3^2 is 512.
    NodePtr parsePower() {
        NodePtr base = parsePostfix();
        if (base && accept(Token::Caret)) {
            NodePtr exponent = parseUnary();
            return exponent ? combine(Node::Power, base, exponent) : nullptr;
        }
        return base;
    }

    NodePtr parsePostfix() {
        NodePtr operand = parsePrimary();
        while (operand && accept(Token::Bang))
            operand = combine(Node::Factorial, operand);
        return operand;
    }

    NodePtr parsePrimary() {
        const Token token = next();
        switch (token.kind) {
        case Token::Number:
            return number(token.value);
        case Token::Open: {
            NodePtr inner = parseSum();
            if (!inner)
                return nullptr;
            if (!accept(Token::Close))
                return fail(tr("A closing parenthesis is missing"));
            return inner;
        }
        case Token::Bar: {
            ++m_barDepth;
            NodePtr inner = parseSum();
            --m_barDepth;
            if (!inner)
                return nullptr;
            if (!accept(Token::Bar))
                return fail(tr("A closing | is missing"));
            return call1(QStringLiteral("abs"), std::fabs, Trig::None, inner);
        }
        case Token::Name:
            return parseName(token.text);
        default:
            --m_position;
            return fail(unexpected(token));
        }
    }

    NodePtr call1(const QString &name, double (*apply)(double), Trig trig, NodePtr argument) {
        auto node = combine(Node::Call1, std::move(argument));
        node->apply1 = apply;
        node->name = name;
        if (m_degrees && trig == Trig::Angle)
            node->argumentScale = pi / 180.0;
        else if (m_degrees && trig == Trig::Inverse)
            node->resultScale = 180.0 / pi;
        return node;
    }

    NodePtr call2(const QString &name, double (*apply)(double, double), NodePtr a, NodePtr b) {
        auto node = combine(Node::Call2, std::move(a), std::move(b));
        node->apply2 = apply;
        node->name = name;
        return node;
    }

    NodePtr parseName(const QString &name) {
        const int variable = m_variables.indexOf(name);
        if (variable >= 0) {
            m_used[variable] = true;
            auto node = std::make_shared<Node>();
            node->kind = Node::Variable;
            node->variable = variable;
            return node;
        }
        if (constants().contains(name))
            return number(constants().value(name));

        // sin^2 x reads as (sin x)^2, as in textbooks.
        NodePtr exponent;
        if (accept(Token::Caret)) {
            exponent = parsePostfix();
            if (!exponent)
                return nullptr;
        }

        std::vector<NodePtr> arguments;
        if (accept(Token::Open)) {
            do {
                NodePtr argument = parseSum();
                if (!argument)
                    return nullptr;
                arguments.push_back(argument);
            } while (accept(Token::Comma));
            if (!accept(Token::Close))
                return fail(tr("A closing parenthesis is missing"));
        } else {
            // Without parentheses the argument runs to the next function or
            // operator, so "sin 2x" is sin(2x) and "sin x cos x" is a product.
            NodePtr argument = parsePower();
            while (argument && startsFactor() && peek().kind != Token::Bar
                   && !(peek().kind == Token::Name && isFunctionName(peek().text))) {
                NodePtr factor = parsePower();
                if (!factor)
                    return nullptr;
                argument = combine(Node::Multiply, argument, factor);
            }
            if (!argument)
                return nullptr;
            arguments.push_back(argument);
        }

        NodePtr result;
        if (name == QStringLiteral("log")) {
            if (arguments.size() == 1)
                result = call1(QStringLiteral("lg"), log10Of, Trig::None, arguments[0]);
            else if (arguments.size() == 2)
                result = call2(name, logBase, arguments[0], arguments[1]);
        } else if (unaryFunctions().contains(name)) {
            const Function1 function = unaryFunctions().value(name);
            if (arguments.size() == 1)
                result = call1(name, function.apply, function.trig, arguments[0]);
        } else if (binaryFunctions().contains(name)) {
            if (arguments.size() == 2)
                result = call2(name, binaryFunctions().value(name).apply, arguments[0], arguments[1]);
        }
        if (!result)
            return fail(tr("Wrong number of arguments for %1").arg(name));
        return exponent ? combine(Node::Power, result, exponent) : result;
    }

    QStringList m_variables;
    bool m_degrees;
    std::vector<Token> m_tokens;
    std::vector<bool> m_used;
    size_t m_position = 0;
    int m_barDepth = 0;
    QString m_error;
};
}

Expression::Expression() = default;
Expression::~Expression() = default;
Expression::Expression(Expression &&) noexcept = default;
Expression &Expression::operator=(Expression &&) noexcept = default;

Expression Expression::compile(const QString &text, const QStringList &variables,
                               bool degrees) {
    QStringList names;
    for (const QString &variable : variables)
        names << variable.toLower();
    Parser parser(names, degrees);
    Expression expression;
    expression.m_root = parser.parse(text, &expression.m_error);
    expression.m_usedVariables = parser.used();
    return expression;
}

bool Expression::usesVariable(int index) const {
    return index >= 0 && index < int(m_usedVariables.size()) && m_usedVariables[index];
}

double Expression::evaluate(const double *variables) const {
    return m_root ? m_root->evaluate(variables) : notANumber;
}

namespace {
Expression::Term termOf(const Node &node) {
    using Term = Expression::Term;
    Term term;
    const auto scaled = [](Term inner, double scale) {
        if (scale == 1)
            return inner;
        Term product;
        product.kind = Term::Multiply;
        Term factor;
        factor.value = scale;
        product.arguments = {std::move(inner), factor};
        return product;
    };
    switch (node.kind) {
    case Node::Number: term.value = node.value; return term;
    case Node::Variable: term.kind = Term::Variable; term.variable = node.variable; return term;
    case Node::Negate: term.kind = Term::Negate; break;
    case Node::Add: term.kind = Term::Add; break;
    case Node::Subtract: term.kind = Term::Subtract; break;
    case Node::Multiply: term.kind = Term::Multiply; break;
    case Node::Divide: term.kind = Term::Divide; break;
    case Node::Power: term.kind = Term::Power; break;
    case Node::Factorial: term.kind = Term::Factorial; break;
    case Node::Call1:
        term.kind = Term::Call;
        term.function = node.name;
        term.arguments.push_back(scaled(termOf(*node.left), node.argumentScale));
        return scaled(term, node.resultScale);
    case Node::Call2:
        term.kind = Term::Call;
        term.function = node.name;
        break;
    }
    if (node.left)
        term.arguments.push_back(termOf(*node.left));
    if (node.right)
        term.arguments.push_back(termOf(*node.right));
    return term;
}
}

Expression::Term Expression::term() const {
    return m_root ? termOf(*m_root) : Term();
}

bool Expression::isBuiltInName(const QString &name) {
    const QString lower = name.toLower();
    return isFunctionName(lower) || constants().contains(lower);
}

QString Expression::withoutAssignment(const QString &text) {
    const int equals = text.indexOf(QLatin1Char('='));
    if (equals < 0)
        return text;
    QString left = text.left(equals);
    left.remove(QLatin1Char(' '));
    left = left.toLower();
    if (left == QStringLiteral("y") || left == QStringLiteral("f(x)")
            || left == QStringLiteral("g(x)") || left == QStringLiteral("h(x)"))
        return text.mid(equals + 1);
    return text;
}

namespace {
// Gauss–Kronrod (7, 15) nodes and weights on [-1, 1], from QUADPACK.
constexpr double kronrodNodes[8] = {
    0.991455371120812639206854697526329, 0.949107912342758524526189684047851,
    0.864864423359769072789712788640926, 0.741531185599394439863864773280788,
    0.586087235467691130294144845693013, 0.405845151377397166906606412076961,
    0.207784955007898467600689403773245, 0.0};
constexpr double kronrodWeights[8] = {
    0.022935322010529224963732008058970, 0.063092092629978553290700663189204,
    0.104790010322250183839876322541518, 0.140653259715525918745189590510238,
    0.169004726639267902826583426598550, 0.190350578064785409913256402421014,
    0.204432940075298892414161999234649, 0.209482141084727828012999174891714};
constexpr double gaussWeights[4] = {
    0.129484966168869693270611432679082, 0.279705391489276667901467771423780,
    0.381830050505118944950369775488975, 0.417959183673469387755102040816327};

struct Interval {
    double from;
    double to;
    double value;
    double error;
    bool operator<(const Interval &other) const { return error < other.error; }
};

template <typename F>
Interval gaussKronrod(const F &f, double from, double to) {
    const double center = 0.5 * (from + to);
    const double half = 0.5 * (to - from);
    const double middle = f(center);
    double kronrod = kronrodWeights[7] * middle;
    double gauss = gaussWeights[3] * middle;
    for (int j = 0; j < 7; ++j) {
        const double offset = half * kronrodNodes[j];
        const double pair = f(center - offset) + f(center + offset);
        kronrod += kronrodWeights[j] * pair;
        if (j % 2 == 1)
            gauss += gaussWeights[j / 2] * pair;
    }
    kronrod *= half;
    gauss *= half;
    return {from, to, kronrod, std::fabs(kronrod - gauss)};
}

template <typename F>
IntegralResult adaptive(const F &f, double from, double to, double tolerance,
                        int maxIntervals) {
    std::priority_queue<Interval> intervals;
    intervals.push(gaussKronrod(f, from, to));
    double total = intervals.top().value;
    double error = intervals.top().error;

    IntegralResult result;
    while (int(intervals.size()) < maxIntervals) {
        if (std::isfinite(total) && error <= std::max(1e-14, tolerance * std::fabs(total))) {
            result.converged = true;
            break;
        }
        const Interval worst = intervals.top();
        const double middle = 0.5 * (worst.from + worst.to);
        // Past double precision the halves stop being smaller intervals.
        if (middle <= worst.from || middle >= worst.to)
            break;
        intervals.pop();
        const Interval left = gaussKronrod(f, worst.from, middle);
        const Interval right = gaussKronrod(f, middle, worst.to);
        intervals.push(left);
        intervals.push(right);

        // Sum again from scratch rather than updating: one NaN would
        // otherwise poison the running totals for good.
        total = 0;
        error = 0;
        auto copy = intervals;
        while (!copy.empty()) {
            total += copy.top().value;
            error += copy.top().error;
            copy.pop();
        }
    }

    if (!std::isfinite(total)) {
        result.error = QCoreApplication::translate(
            "Expression", "The integral diverges or the function is undefined in the range");
        return result;
    }
    result.ok = true;
    result.value = total;
    result.errorEstimate = error;
    return result;
}
}

IntegralResult integrate(const Expression &function, double from, double to,
                         double relativeTolerance, int maxIntervals) {
    IntegralResult result;
    if (!function.isValid()) {
        result.error = function.error();
        return result;
    }
    if (std::isnan(from) || std::isnan(to)) {
        result.error = QCoreApplication::translate("Expression", "The limits must be numbers");
        return result;
    }
    if (from == to) {
        result.ok = true;
        result.converged = true;
        return result;
    }
    if (from > to) {
        result = integrate(function, to, from, relativeTolerance, maxIntervals);
        result.value = -result.value;
        return result;
    }

    const auto f = [&function](double x) { return function.evaluate(x); };
    if (std::isinf(from) && std::isinf(to)) {
        // x = t / (1 - t²) maps (-1, 1) onto the whole line.
        return adaptive([&f](double t) {
            const double d = 1.0 - t * t;
            return f(t / d) * (1.0 + t * t) / (d * d);
        }, -1.0, 1.0, relativeTolerance, maxIntervals);
    }
    if (std::isinf(to)) {
        // x = a + t / (1 - t) maps [0, 1) onto [a, ∞).
        return adaptive([&f, from](double t) {
            const double d = 1.0 - t;
            return f(from + t / d) / (d * d);
        }, 0.0, 1.0, relativeTolerance, maxIntervals);
    }
    if (std::isinf(from)) {
        // x = b - (1 - t) / t maps (0, 1] onto (-∞, b].
        return adaptive([&f, to](double t) {
            return f(to - (1.0 - t) / t) / (t * t);
        }, 0.0, 1.0, relativeTolerance, maxIntervals);
    }
    return adaptive(f, from, to, relativeTolerance, maxIntervals);
}
