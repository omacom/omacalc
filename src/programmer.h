#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>

// The Programmer mode: whole numbers of a fixed width (8, 16, 32 or 64 bits),
// signed (two's complement) or unsigned, typed in any base and shown in all
// four. Every operation wraps around at the width, as it does in a CPU
// register, so in 8 bits 127 + 1 is −128 signed and 255 + 1 is 0 unsigned.
//
// Operators, loosest first, as in C: | (or), ^ (xor), & (and), << >>
// (shl shr), + −, × ÷ % (mod), ** (power), and the unary − ~ (not).
// Numbers are read in the current base; 0x, 0b, 0o and 0d choose another,
// and _ or ' may separate digits.
class Programmer : public QObject {
    Q_OBJECT

public:
    explicit Programmer(QObject *parent = nullptr);

    struct Result {
        bool ok = false;
        quint64 bits = 0;  // The value's bits, masked to the width.
        QString error;
    };

    static Result evaluateText(const QString &text, int base, int width, bool isSigned);
    // Digits in the base: two's complement bits for hex, octal and binary,
    // the signed or unsigned value for decimal. Grouped puts a space every
    // four hex or binary digits, every three octal ones, and a thousands
    // separator in decimal.
    static QString format(quint64 bits, int base, int width, bool isSigned, bool grouped);

    // {ok, error, hex, dec, oct, bin, raw, bits}: the four bases grouped for
    // reading, raw as an unsigned decimal string for withBitFlipped(), and
    // bits as a list of 0 and 1 from the lowest bit up.
    Q_INVOKABLE QVariantMap evaluate(const QString &text, int base, int width, bool isSigned) const;
    // The entry text after flipping one bit of the value.
    Q_INVOKABLE QString withBitFlipped(const QString &raw, int bit, int base, int width,
                                       bool isSigned) const;
    // The entry text for a value given as raw bits, as when signedness
    // changes and the same bits read as another number.
    Q_INVOKABLE QString formatRaw(const QString &raw, int base, int width, bool isSigned) const;
    // The entry text rewritten for another base or width, or unchanged when
    // it does not evaluate.
    Q_INVOKABLE QString convertEntry(const QString &text, int fromBase, int toBase,
                                     int fromWidth, int toWidth, bool isSigned) const;
};
