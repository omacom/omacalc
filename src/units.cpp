#include "units.h"

#include "backend.h"
#include "expression.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QGuiApplication>
#include <cmath>
#include <limits>
#include <vector>

namespace {
constexpr double pi = 3.14159265358979323846;

struct Unit {
    const char *id;
    const char *name;
    const char *symbol;
    double scale;       // Base units per one of this unit.
    double offset = 0;  // Base value at zero of this unit, for temperatures.
};

struct Category {
    const char *id;
    const char *name;
    std::vector<Unit> units;
};

const std::vector<Category> &catalog() {
    static const std::vector<Category> categories = {
        {"length", QT_TRANSLATE_NOOP("Units", "Length"), {
            {"nm", QT_TRANSLATE_NOOP("Units", "Nanometre"), "nm", 1e-9},
            {"um", QT_TRANSLATE_NOOP("Units", "Micrometre"), "µm", 1e-6},
            {"mm", QT_TRANSLATE_NOOP("Units", "Millimetre"), "mm", 1e-3},
            {"cm", QT_TRANSLATE_NOOP("Units", "Centimetre"), "cm", 1e-2},
            {"m", QT_TRANSLATE_NOOP("Units", "Metre"), "m", 1},
            {"km", QT_TRANSLATE_NOOP("Units", "Kilometre"), "km", 1e3},
            {"in", QT_TRANSLATE_NOOP("Units", "Inch"), "in", 0.0254},
            {"ft", QT_TRANSLATE_NOOP("Units", "Foot"), "ft", 0.3048},
            {"yd", QT_TRANSLATE_NOOP("Units", "Yard"), "yd", 0.9144},
            {"mi", QT_TRANSLATE_NOOP("Units", "Mile"), "mi", 1609.344},
            {"nmi", QT_TRANSLATE_NOOP("Units", "Nautical mile"), "nmi", 1852},
            {"au", QT_TRANSLATE_NOOP("Units", "Astronomical unit"), "au", 149597870700.0},
            {"ly", QT_TRANSLATE_NOOP("Units", "Light-year"), "ly", 9460730472580800.0},
        }},
        {"mass", QT_TRANSLATE_NOOP("Units", "Mass"), {
            {"mg", QT_TRANSLATE_NOOP("Units", "Milligram"), "mg", 1e-6},
            {"g", QT_TRANSLATE_NOOP("Units", "Gram"), "g", 1e-3},
            {"kg", QT_TRANSLATE_NOOP("Units", "Kilogram"), "kg", 1},
            {"t", QT_TRANSLATE_NOOP("Units", "Tonne"), "t", 1e3},
            {"ct", QT_TRANSLATE_NOOP("Units", "Carat"), "ct", 2e-4},
            {"oz", QT_TRANSLATE_NOOP("Units", "Ounce"), "oz", 0.028349523125},
            {"lb", QT_TRANSLATE_NOOP("Units", "Pound"), "lb", 0.45359237},
            {"st", QT_TRANSLATE_NOOP("Units", "Stone"), "st", 6.35029318},
            {"ton", QT_TRANSLATE_NOOP("Units", "US ton"), "ton", 907.18474},
        }},
        {"temperature", QT_TRANSLATE_NOOP("Units", "Temperature"), {
            {"c", QT_TRANSLATE_NOOP("Units", "Celsius"), "°C", 1, 273.15},
            {"f", QT_TRANSLATE_NOOP("Units", "Fahrenheit"), "°F", 5.0 / 9.0, 273.15 - 32 * 5.0 / 9.0},
            {"k", QT_TRANSLATE_NOOP("Units", "Kelvin"), "K", 1},
            {"r", QT_TRANSLATE_NOOP("Units", "Rankine"), "°R", 5.0 / 9.0},
        }},
        {"area", QT_TRANSLATE_NOOP("Units", "Area"), {
            {"mm2", QT_TRANSLATE_NOOP("Units", "Square millimetre"), "mm²", 1e-6},
            {"cm2", QT_TRANSLATE_NOOP("Units", "Square centimetre"), "cm²", 1e-4},
            {"m2", QT_TRANSLATE_NOOP("Units", "Square metre"), "m²", 1},
            {"ha", QT_TRANSLATE_NOOP("Units", "Hectare"), "ha", 1e4},
            {"km2", QT_TRANSLATE_NOOP("Units", "Square kilometre"), "km²", 1e6},
            {"in2", QT_TRANSLATE_NOOP("Units", "Square inch"), "in²", 0.00064516},
            {"ft2", QT_TRANSLATE_NOOP("Units", "Square foot"), "ft²", 0.09290304},
            {"yd2", QT_TRANSLATE_NOOP("Units", "Square yard"), "yd²", 0.83612736},
            {"ac", QT_TRANSLATE_NOOP("Units", "Acre"), "ac", 4046.8564224},
            {"mi2", QT_TRANSLATE_NOOP("Units", "Square mile"), "mi²", 2589988.110336},
        }},
        {"volume", QT_TRANSLATE_NOOP("Units", "Volume"), {
            {"ml", QT_TRANSLATE_NOOP("Units", "Millilitre"), "mL", 1e-6},
            {"l", QT_TRANSLATE_NOOP("Units", "Litre"), "L", 1e-3},
            {"m3", QT_TRANSLATE_NOOP("Units", "Cubic metre"), "m³", 1},
            {"tsp", QT_TRANSLATE_NOOP("Units", "Teaspoon (US)"), "tsp", 4.92892159375e-6},
            {"tbsp", QT_TRANSLATE_NOOP("Units", "Tablespoon (US)"), "tbsp", 1.478676478125e-5},
            {"floz", QT_TRANSLATE_NOOP("Units", "Fluid ounce (US)"), "fl oz", 2.95735295625e-5},
            {"cup", QT_TRANSLATE_NOOP("Units", "Cup (US)"), "cup", 2.365882365e-4},
            {"pt", QT_TRANSLATE_NOOP("Units", "Pint (US)"), "pt", 4.73176473e-4},
            {"qt", QT_TRANSLATE_NOOP("Units", "Quart (US)"), "qt", 9.46352946e-4},
            {"gal", QT_TRANSLATE_NOOP("Units", "Gallon (US)"), "gal", 3.785411784e-3},
            {"galuk", QT_TRANSLATE_NOOP("Units", "Gallon (UK)"), "gal UK", 4.54609e-3},
            {"in3", QT_TRANSLATE_NOOP("Units", "Cubic inch"), "in³", 1.6387064e-5},
            {"ft3", QT_TRANSLATE_NOOP("Units", "Cubic foot"), "ft³", 0.028316846592},
        }},
        {"speed", QT_TRANSLATE_NOOP("Units", "Speed"), {
            {"mps", QT_TRANSLATE_NOOP("Units", "Metres per second"), "m/s", 1},
            {"kmh", QT_TRANSLATE_NOOP("Units", "Kilometres per hour"), "km/h", 1 / 3.6},
            {"mph", QT_TRANSLATE_NOOP("Units", "Miles per hour"), "mph", 0.44704},
            {"fps", QT_TRANSLATE_NOOP("Units", "Feet per second"), "ft/s", 0.3048},
            {"kn", QT_TRANSLATE_NOOP("Units", "Knot"), "kn", 1852.0 / 3600.0},
            {"c", QT_TRANSLATE_NOOP("Units", "Speed of light"), "c", 299792458},
        }},
        {"time", QT_TRANSLATE_NOOP("Units", "Time"), {
            {"ns", QT_TRANSLATE_NOOP("Units", "Nanosecond"), "ns", 1e-9},
            {"us", QT_TRANSLATE_NOOP("Units", "Microsecond"), "µs", 1e-6},
            {"ms", QT_TRANSLATE_NOOP("Units", "Millisecond"), "ms", 1e-3},
            {"s", QT_TRANSLATE_NOOP("Units", "Second"), "s", 1},
            {"min", QT_TRANSLATE_NOOP("Units", "Minute"), "min", 60},
            {"h", QT_TRANSLATE_NOOP("Units", "Hour"), "h", 3600},
            {"d", QT_TRANSLATE_NOOP("Units", "Day"), "d", 86400},
            {"wk", QT_TRANSLATE_NOOP("Units", "Week"), "wk", 604800},
            {"mo", QT_TRANSLATE_NOOP("Units", "Month (average)"), "mo", 2629746},
            {"yr", QT_TRANSLATE_NOOP("Units", "Year (average)"), "yr", 31556952},
        }},
        {"data", QT_TRANSLATE_NOOP("Units", "Data"), {
            {"bit", QT_TRANSLATE_NOOP("Units", "Bit"), "bit", 0.125},
            {"b", QT_TRANSLATE_NOOP("Units", "Byte"), "B", 1},
            {"kb", QT_TRANSLATE_NOOP("Units", "Kilobyte"), "kB", 1e3},
            {"mb", QT_TRANSLATE_NOOP("Units", "Megabyte"), "MB", 1e6},
            {"gb", QT_TRANSLATE_NOOP("Units", "Gigabyte"), "GB", 1e9},
            {"tb", QT_TRANSLATE_NOOP("Units", "Terabyte"), "TB", 1e12},
            {"kib", QT_TRANSLATE_NOOP("Units", "Kibibyte"), "KiB", 1024.0},
            {"mib", QT_TRANSLATE_NOOP("Units", "Mebibyte"), "MiB", 1048576.0},
            {"gib", QT_TRANSLATE_NOOP("Units", "Gibibyte"), "GiB", 1073741824.0},
            {"tib", QT_TRANSLATE_NOOP("Units", "Tebibyte"), "TiB", 1099511627776.0},
            {"mbit", QT_TRANSLATE_NOOP("Units", "Megabit"), "Mbit", 125000},
            {"gbit", QT_TRANSLATE_NOOP("Units", "Gigabit"), "Gbit", 125000000},
        }},
        {"energy", QT_TRANSLATE_NOOP("Units", "Energy"), {
            {"j", QT_TRANSLATE_NOOP("Units", "Joule"), "J", 1},
            {"kj", QT_TRANSLATE_NOOP("Units", "Kilojoule"), "kJ", 1e3},
            {"cal", QT_TRANSLATE_NOOP("Units", "Calorie"), "cal", 4.184},
            {"kcal", QT_TRANSLATE_NOOP("Units", "Kilocalorie"), "kcal", 4184},
            {"wh", QT_TRANSLATE_NOOP("Units", "Watt-hour"), "Wh", 3600},
            {"kwh", QT_TRANSLATE_NOOP("Units", "Kilowatt-hour"), "kWh", 3.6e6},
            {"ev", QT_TRANSLATE_NOOP("Units", "Electronvolt"), "eV", 1.602176634e-19},
            {"btu", QT_TRANSLATE_NOOP("Units", "British thermal unit"), "BTU", 1055.05585262},
        }},
        {"power", QT_TRANSLATE_NOOP("Units", "Power"), {
            {"w", QT_TRANSLATE_NOOP("Units", "Watt"), "W", 1},
            {"kw", QT_TRANSLATE_NOOP("Units", "Kilowatt"), "kW", 1e3},
            {"mw", QT_TRANSLATE_NOOP("Units", "Megawatt"), "MW", 1e6},
            {"hp", QT_TRANSLATE_NOOP("Units", "Horsepower"), "hp", 745.69987158227022},
            {"ps", QT_TRANSLATE_NOOP("Units", "Metric horsepower"), "PS", 735.49875},
            {"btuh", QT_TRANSLATE_NOOP("Units", "BTU per hour"), "BTU/h", 0.29307107017},
        }},
        {"pressure", QT_TRANSLATE_NOOP("Units", "Pressure"), {
            {"pa", QT_TRANSLATE_NOOP("Units", "Pascal"), "Pa", 1},
            {"kpa", QT_TRANSLATE_NOOP("Units", "Kilopascal"), "kPa", 1e3},
            {"mpa", QT_TRANSLATE_NOOP("Units", "Megapascal"), "MPa", 1e6},
            {"bar", QT_TRANSLATE_NOOP("Units", "Bar"), "bar", 1e5},
            {"atm", QT_TRANSLATE_NOOP("Units", "Atmosphere"), "atm", 101325},
            {"psi", QT_TRANSLATE_NOOP("Units", "Pound per square inch"), "psi", 6894.757293168},
            {"mmhg", QT_TRANSLATE_NOOP("Units", "Millimetre of mercury"), "mmHg", 133.322387415},
            {"inhg", QT_TRANSLATE_NOOP("Units", "Inch of mercury"), "inHg", 3386.389},
        }},
        {"angle", QT_TRANSLATE_NOOP("Units", "Angle"), {
            {"deg", QT_TRANSLATE_NOOP("Units", "Degree"), "°", pi / 180},
            {"rad", QT_TRANSLATE_NOOP("Units", "Radian"), "rad", 1},
            {"grad", QT_TRANSLATE_NOOP("Units", "Gradian"), "grad", pi / 200},
            {"arcmin", QT_TRANSLATE_NOOP("Units", "Arcminute"), "′", pi / 10800},
            {"arcsec", QT_TRANSLATE_NOOP("Units", "Arcsecond"), "″", pi / 648000},
            {"turn", QT_TRANSLATE_NOOP("Units", "Turn"), "tr", 2 * pi},
        }},
    };
    return categories;
}

QString translated(const char *text) {
    return QCoreApplication::translate("Units", text);
}

const Category *findCategory(const QString &id) {
    for (const Category &category : catalog()) {
        if (id == QLatin1String(category.id))
            return &category;
    }
    return nullptr;
}

const Unit *findUnit(const Category &category, const QString &id) {
    for (const Unit &unit : category.units) {
        if (id == QLatin1String(unit.id))
            return &unit;
    }
    return nullptr;
}

// Twelve significant digits: enough for any real measurement, and it hides
// the float noise of a scale divided by another, like 2.5399999999999996.
QString plainNumber(double value) {
    if (std::fabs(value) < 1e-300)
        value = 0;
    return QString::number(value, 'g', 12);
}
}

UnitConverter::UnitConverter(QObject *parent) : QObject(parent) {}

QVariantList UnitConverter::categories() const {
    QVariantList list;
    for (const Category &category : catalog()) {
        QVariantMap entry;
        entry.insert(QStringLiteral("id"), QString::fromLatin1(category.id));
        entry.insert(QStringLiteral("name"), translated(category.name));
        list << entry;
    }
    return list;
}

QVariantList UnitConverter::units(const QString &categoryId) const {
    QVariantList list;
    const Category *category = findCategory(categoryId);
    if (!category)
        return list;
    for (const Unit &unit : category->units) {
        QVariantMap entry;
        entry.insert(QStringLiteral("id"), QString::fromLatin1(unit.id));
        entry.insert(QStringLiteral("name"), translated(unit.name));
        entry.insert(QStringLiteral("symbol"), QString::fromUtf8(unit.symbol));
        list << entry;
    }
    return list;
}

double UnitConverter::convertValue(const QString &categoryId, const QString &from,
                                   const QString &to, double value) {
    const Category *category = findCategory(categoryId);
    const Unit *source = category ? findUnit(*category, from) : nullptr;
    const Unit *target = category ? findUnit(*category, to) : nullptr;
    if (!source || !target)
        return std::numeric_limits<double>::quiet_NaN();
    if (source == target)
        return value;
    const double base = value * source->scale + source->offset;
    return (base - target->offset) / target->scale;
}

QVariantMap UnitConverter::convert(const QString &categoryId, const QString &from,
                                   const QString &valueText) const {
    QVariantMap result;
    result.insert(QStringLiteral("ok"), false);
    const Category *category = findCategory(categoryId);
    if (!category || !findUnit(*category, from))
        return result;

    const Expression expression = Expression::compile(valueText);
    if (!expression.isValid()) {
        result.insert(QStringLiteral("error"), expression.error());
        return result;
    }
    const double value = expression.evaluate();
    if (!std::isfinite(value)) {
        result.insert(QStringLiteral("error"), tr("Enter a finite number"));
        return result;
    }

    QVariantList rows;
    for (const Unit &unit : category->units) {
        const double converted = convertValue(categoryId, from, QString::fromLatin1(unit.id), value);
        const QString plain = plainNumber(converted);
        QString text = Backend::groupDigits(plain);
        text.replace(QLatin1Char('-'), QStringLiteral("−"));
        QVariantMap row;
        row.insert(QStringLiteral("id"), QString::fromLatin1(unit.id));
        row.insert(QStringLiteral("name"), translated(unit.name));
        row.insert(QStringLiteral("symbol"), QString::fromUtf8(unit.symbol));
        row.insert(QStringLiteral("text"), text);
        row.insert(QStringLiteral("plain"), plain);
        rows << row;
    }
    result.insert(QStringLiteral("ok"), true);
    result.insert(QStringLiteral("value"), value);
    result.insert(QStringLiteral("rows"), rows);
    return result;
}

void UnitConverter::copyText(const QString &text) const {
    if (QClipboard *clipboard = QGuiApplication::clipboard())
        clipboard->setText(text);
}
