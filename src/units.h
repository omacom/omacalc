#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

// The Units mode: converts a value in one unit to every other unit of the
// same kind. Each unit is a scale and an offset from the kind's base unit
// (metres, kilograms, kelvin, …), so temperatures convert like the rest.
// Everything is offline; there are no currencies, whose rates change.
class UnitConverter : public QObject {
    Q_OBJECT

public:
    explicit UnitConverter(QObject *parent = nullptr);

    // [{id, name}] in display order.
    Q_INVOKABLE QVariantList categories() const;
    // [{id, name, symbol}] for one category.
    Q_INVOKABLE QVariantList units(const QString &category) const;
    // The value, which may be an expression such as "6 * 12" or "1/3", in
    // every unit of the category:
    // {ok, error, rows: [{id, name, symbol, text, plain}]}. plain is the
    // number without separators, for the clipboard.
    Q_INVOKABLE QVariantMap convert(const QString &category, const QString &from,
                                    const QString &valueText) const;
    Q_INVOKABLE void copyText(const QString &text) const;

    // NaN for an unknown category or unit.
    static double convertValue(const QString &category, const QString &from,
                               const QString &to, double value);
};
