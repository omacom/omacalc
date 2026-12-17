#include "programmer.h"

#include "backend.h"

#include <QCoreApplication>
#include <QHash>
#include <QVariantList>
#include <limits>
#include <vector>

namespace {
QString tr(const char *text) {
    return QCoreApplication::translate("Programmer", text);
}

quint64 maskFor(int width) {
    return width >= 64 ? ~quint64(0) : (quint64(1) << width) - 1;
}

// The value as the register holds it: cut to the width, and for a signed
// width the top bit repeated upward so the 64-bit integer has the same sign.
quint64 normalize(quint64 value, int width, bool isSigned) {
    value &= maskFor(width);
    if (isSigned && width < 64 && (value >> (width - 1)) & 1)
        value |= ~maskFor(width);
    return value;
}

struct Token {
    enum Kind { End, Number, Or, Xor, And, ShiftLeft, ShiftRight, Plus, Minus, Times,
                Divide, Modulo, Power, Not, Open, Close };
    Kind kind = End;
    quint64 value = 0;
    QString text;
};

int digitValue(QChar c) {
    if (c >= QLatin1Char('0') && c <= QLatin1Char('9'))
        return c.unicode() - '0';
    const QChar lower = c.toLower();
    if (lower >= QLatin1Char('a') && lower <= QLatin1Char('f'))
        return lower.unicode() - 'a' + 10;
    return -1;
}

class Parser {
public:
    Parser(int base, int width, bool isSigned)
        : m_base(base), m_width(width), m_signed(isSigned) {}

    Programmer::Result run(const QString &text) {
        Programmer::Result result;
        if (!tokenize(text))
            return failed(result);
        if (m_tokens.size() == 1) {
            m_error = tr("Enter a number");
            return failed(result);
        }
        const quint64 value = parseOr();
        if (m_error.isEmpty() && peek().kind != Token::End)
            fail(unexpected(peek()));
        if (!m_error.isEmpty())
            return failed(result);
        result.ok = true;
        result.bits = value & maskFor(m_width);
        return result;
    }

private:
    Programmer::Result failed(Programmer::Result result) const {
        result.error = m_error;
        return result;
    }

    void fail(const QString &message) {
        if (m_error.isEmpty())
            m_error = message;
    }

    static QString unexpected(const Token &token) {
        if (token.kind == Token::End)
            return tr("The expression is incomplete");
        return tr("Unexpected “%1”").arg(token.text);
    }

    quint64 wrap(quint64 value) const { return normalize(value, m_width, m_signed); }
    bool negative(quint64 value) const { return m_signed && qint64(value) < 0; }

    // Digits from the current position in the given base, with _ and '
    // allowed between them.
    bool readDigits(const QString &text, int &i, int base, quint64 &value) {
        int digits = 0;
        value = 0;
        while (i < text.size()) {
            const QChar c = text.at(i);
            if (c == QLatin1Char('_') || c == QLatin1Char('\'')) {
                ++i;
                continue;
            }
            const int digit = digitValue(c);
            // A letter ends the number, so "5and3" reads as 5 and 3.
            if (digit < 0 || (digit >= base && !c.isDigit()))
                break;
            if (digit >= base) {
                m_error = tr("“%1” is not a digit in base %2").arg(c).arg(base);
                return false;
            }
            if (value > (std::numeric_limits<quint64>::max() - quint64(digit)) / quint64(base)) {
                m_error = tr("The number does not fit in 64 bits");
                return false;
            }
            value = value * quint64(base) + quint64(digit);
            ++digits;
            ++i;
        }
        if (digits == 0) {
            m_error = tr("A number is missing its digits");
            return false;
        }
        return true;
    }

    bool tokenize(const QString &source) {
        QString text = source;
        text.replace(QChar(0x00D7), QLatin1Char('*'));  // ×
        text.replace(QChar(0x00F7), QLatin1Char('/'));  // ÷
        text.replace(QChar(0x2212), QLatin1Char('-'));  // −
        text.replace(QChar(0x00AC), QLatin1Char('~'));  // ¬
        text.replace(QChar(0x2295), QLatin1Char('^'));  // ⊕

        int i = 0;
        while (i < text.size()) {
            const QChar c = text.at(i);
            if (c.isSpace()) {
                ++i;
                continue;
            }
            Token token;
            const auto twoChars = text.mid(i, 2);
            if (c.isDigit() || (m_base == 16 && digitValue(c) >= 0 && !startsKeyword(text, i))) {
                int base = m_base;
                const QChar prefix = i + 1 < text.size() ? text.at(i + 1).toLower() : QChar();
                if (c == QLatin1Char('0') && (prefix == QLatin1Char('x') || prefix == QLatin1Char('b')
                                              || prefix == QLatin1Char('o') || prefix == QLatin1Char('d'))
                        // In hex, 0b12 is a number, not a binary prefix.
                        && !(m_base == 16 && (prefix == QLatin1Char('b') || prefix == QLatin1Char('d')))) {
                    base = prefix == QLatin1Char('x') ? 16 : prefix == QLatin1Char('b') ? 2
                         : prefix == QLatin1Char('o') ? 8 : 10;
                    i += 2;
                }
                const int start = i;
                quint64 value = 0;
                if (!readDigits(text, i, base, value))
                    return false;
                token.kind = Token::Number;
                token.value = value;
                token.text = text.mid(start, i - start);
            } else if (c.isLetter()) {
                int end = i;
                while (end < text.size() && text.at(end).isLetter())
                    ++end;
                const QString word = text.mid(i, end - i).toLower();
                static const QHash<QString, Token::Kind> keywords = {
                    {"and", Token::And}, {"or", Token::Or}, {"xor", Token::Xor},
                    {"not", Token::Not}, {"shl", Token::ShiftLeft}, {"shr", Token::ShiftRight},
                    {"mod", Token::Modulo},
                };
                if (!keywords.contains(word)) {
                    m_error = tr("Unknown name “%1”").arg(word);
                    return false;
                }
                token.kind = keywords.value(word);
                token.text = word;
                i = end;
            } else if (twoChars == QStringLiteral("<<") || twoChars == QStringLiteral(">>")
                       || twoChars == QStringLiteral("**")) {
                token.kind = twoChars == QStringLiteral("<<") ? Token::ShiftLeft
                           : twoChars == QStringLiteral(">>") ? Token::ShiftRight : Token::Power;
                token.text = twoChars;
                i += 2;
            } else {
                token.text = QString(c);
                switch (c.unicode()) {
                case '|': token.kind = Token::Or; break;
                case '^': token.kind = Token::Xor; break;
                case '&': token.kind = Token::And; break;
                case '+': token.kind = Token::Plus; break;
                case '-': token.kind = Token::Minus; break;
                case '*': token.kind = Token::Times; break;
                case '/': token.kind = Token::Divide; break;
                case '%': token.kind = Token::Modulo; break;
                case '~': case '!': token.kind = Token::Not; break;
                case '(': token.kind = Token::Open; break;
                case ')': token.kind = Token::Close; break;
                default:
                    m_error = tr("Unexpected “%1”").arg(c);
                    return false;
                }
                ++i;
            }
            m_tokens.push_back(token);
        }
        m_tokens.push_back(Token());
        return true;
    }

    // In hex, "add" is a number but "and" is the operator.
    static bool startsKeyword(const QString &text, int i) {
        int end = i;
        while (end < text.size() && text.at(end).isLetterOrNumber())
            ++end;
        const QString word = text.mid(i, end - i).toLower();
        return word == QStringLiteral("and");
    }

    const Token &peek() const { return m_tokens[m_position]; }
    bool accept(Token::Kind kind) {
        if (peek().kind != kind)
            return false;
        ++m_position;
        return true;
    }

    quint64 parseOr() {
        quint64 left = parseXor();
        while (m_error.isEmpty() && accept(Token::Or))
            left = wrap(left | parseXor());
        return left;
    }

    quint64 parseXor() {
        quint64 left = parseAnd();
        while (m_error.isEmpty() && accept(Token::Xor))
            left = wrap(left ^ parseAnd());
        return left;
    }

    quint64 parseAnd() {
        quint64 left = parseShift();
        while (m_error.isEmpty() && accept(Token::And))
            left = wrap(left & parseShift());
        return left;
    }

    quint64 parseShift() {
        quint64 left = parseSum();
        while (m_error.isEmpty()) {
            const bool shiftLeft = accept(Token::ShiftLeft);
            if (!shiftLeft && !accept(Token::ShiftRight))
                break;
            const quint64 count = parseSum();
            if (negative(count)) {
                fail(tr("A shift cannot be negative"));
                break;
            }
            if (shiftLeft) {
                left = count >= 64 ? 0 : wrap(left << count);
            } else if (negative(left)) {
                // Arithmetic shift: a negative number stays negative.
                left = count >= 64 ? ~quint64(0) : wrap(quint64(qint64(left) >> count));
            } else {
                left = count >= 64 ? 0 : wrap((left & maskFor(m_width)) >> count);
            }
        }
        return left;
    }

    quint64 parseSum() {
        quint64 left = parseProduct();
        while (m_error.isEmpty()) {
            if (accept(Token::Plus))
                left = wrap(left + parseProduct());
            else if (accept(Token::Minus))
                left = wrap(left - parseProduct());
            else
                break;
        }
        return left;
    }

    quint64 parseProduct() {
        quint64 left = parseUnary();
        while (m_error.isEmpty()) {
            Token::Kind kind = peek().kind;
            if (kind != Token::Times && kind != Token::Divide && kind != Token::Modulo)
                break;
            ++m_position;
            const quint64 right = parseUnary();
            if (!m_error.isEmpty())
                break;
            if (kind == Token::Times) {
                left = wrap(left * right);
                continue;
            }
            if ((right & maskFor(m_width)) == 0) {
                fail(tr("Division by zero"));
                break;
            }
            if (m_signed) {
                const qint64 a = qint64(left), b = qint64(right);
                // The one signed division that overflows wraps, as in hardware.
                if (b == -1)
                    left = wrap(kind == Token::Divide ? quint64(0) - left : 0);
                else
                    left = wrap(quint64(kind == Token::Divide ? a / b : a % b));
            } else {
                const quint64 a = left & maskFor(m_width), b = right & maskFor(m_width);
                left = wrap(kind == Token::Divide ? a / b : a % b);
            }
        }
        return left;
    }

    quint64 parseUnary() {
        if (accept(Token::Minus))
            return wrap(quint64(0) - parseUnary());
        if (accept(Token::Plus))
            return parseUnary();
        if (accept(Token::Not))
            return wrap(~parseUnary());
        return parsePower();
    }

    quint64 parsePower() {
        quint64 base = parsePrimary();
        if (m_error.isEmpty() && accept(Token::Power)) {
            const quint64 exponent = parseUnary();
            if (negative(exponent)) {
                fail(tr("The exponent cannot be negative"));
                return 0;
            }
            quint64 result = 1;
            quint64 factor = base;
            quint64 remaining = exponent & maskFor(m_width);
            while (remaining) {
                if (remaining & 1)
                    result *= factor;
                factor *= factor;
                remaining >>= 1;
            }
            return wrap(result);
        }
        return base;
    }

    quint64 parsePrimary() {
        if (!m_error.isEmpty())
            return 0;
        const Token token = m_tokens[m_position++];
        switch (token.kind) {
        case Token::Number:
            return wrap(token.value);
        case Token::Open: {
            const quint64 inner = parseOr();
            if (m_error.isEmpty() && !accept(Token::Close))
                fail(tr("A closing parenthesis is missing"));
            return inner;
        }
        default:
            --m_position;
            fail(unexpected(token));
            return 0;
        }
    }

    int m_base;
    int m_width;
    bool m_signed;
    std::vector<Token> m_tokens;
    size_t m_position = 0;
    QString m_error;
};

int validWidth(int width) {
    return width == 8 || width == 16 || width == 32 ? width : 64;
}

int validBase(int base) {
    return base == 2 || base == 8 || base == 16 ? base : 10;
}
}

Programmer::Programmer(QObject *parent) : QObject(parent) {}

Programmer::Result Programmer::evaluateText(const QString &text, int base, int width, bool isSigned) {
    return Parser(validBase(base), validWidth(width), isSigned).run(text);
}

QString Programmer::format(quint64 bits, int base, int width, bool isSigned, bool grouped) {
    base = validBase(base);
    width = validWidth(width);
    const quint64 value = bits & maskFor(width);
    if (base == 10) {
        const quint64 normalized = normalize(value, width, isSigned);
        QString text = isSigned ? QString::number(qint64(normalized)) : QString::number(normalized);
        if (grouped) {
            text = Backend::groupDigits(text);
            text.replace(QLatin1Char('-'), QStringLiteral("−"));
        }
        return text;
    }
    QString text = QString::number(value, base).toUpper();
    if (!grouped)
        return text;
    const int group = base == 8 ? 3 : 4;
    // Binary is padded to whole nibbles so the groups line up with the bits.
    if (base == 2 && text.size() % group != 0)
        text = QString(group - text.size() % group, QLatin1Char('0')) + text;
    QString spaced;
    for (int i = 0; i < text.size(); ++i) {
        if (i > 0 && (text.size() - i) % group == 0)
            spaced += QLatin1Char(' ');
        spaced += text.at(i);
    }
    return spaced;
}

QVariantMap Programmer::evaluate(const QString &text, int base, int width, bool isSigned) const {
    QVariantMap result;
    width = validWidth(width);
    const Result value = evaluateText(text, base, width, isSigned);
    result.insert(QStringLiteral("ok"), value.ok);
    if (!value.ok) {
        result.insert(QStringLiteral("error"), value.error);
        return result;
    }
    result.insert(QStringLiteral("hex"), format(value.bits, 16, width, isSigned, true));
    result.insert(QStringLiteral("dec"), format(value.bits, 10, width, isSigned, true));
    result.insert(QStringLiteral("oct"), format(value.bits, 8, width, isSigned, true));
    result.insert(QStringLiteral("bin"), format(value.bits, 2, width, isSigned, true));
    result.insert(QStringLiteral("raw"), QString::number(value.bits));
    QVariantList bits;
    for (int i = 0; i < width; ++i)
        bits << int((value.bits >> i) & 1);
    result.insert(QStringLiteral("bits"), bits);
    return result;
}

QString Programmer::withBitFlipped(const QString &raw, int bit, int base, int width,
                                   bool isSigned) const {
    bool ok = false;
    quint64 value = raw.toULongLong(&ok);
    if (!ok)
        value = 0;
    if (bit >= 0 && bit < 64)
        value ^= quint64(1) << bit;
    return format(value, base, width, isSigned, false);
}

QString Programmer::formatRaw(const QString &raw, int base, int width, bool isSigned) const {
    return format(raw.toULongLong(), base, width, isSigned, false);
}

QString Programmer::convertEntry(const QString &text, int fromBase, int toBase, int fromWidth,
                                 int toWidth, bool isSigned) const {
    if (text.trimmed().isEmpty())
        return text;
    const Result value = evaluateText(text, fromBase, fromWidth, isSigned);
    if (!value.ok)
        return text;
    // Narrowing keeps the value's low bits; widening keeps the number
    // itself, so −1 in 8 bits stays −1 in 32 bits when signed.
    const quint64 bits = normalize(value.bits, validWidth(fromWidth), isSigned);
    return format(bits, toBase, toWidth, isSigned, false);
}
