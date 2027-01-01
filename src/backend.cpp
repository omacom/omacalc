#include "backend.h"

#include <QClipboard>
#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLocale>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QTextStream>
#include <QVariantMap>
#include <cmath>

namespace {
constexpr int maxHistoryEntries = 500;

const QString plusSign = QStringLiteral("+");
const QString minusSign = QStringLiteral("−");
const QString multiplySign = QStringLiteral("×");
const QString divideSign = QStringLiteral("÷");
const QString powerSign = QStringLiteral("^");

// A leading # is a bare hex color rather than a comment.
QString withoutTomlComment(const QString &text) {
    const QString value = text.trimmed();
    QChar quote;
    bool escaped = false;
    for (int i = 0; i < value.size(); ++i) {
        const QChar character = value.at(i);
        if (escaped) {
            escaped = false;
        } else if (quote == QLatin1Char('"') && character == QLatin1Char('\\')) {
            escaped = true;
        } else if (!quote.isNull() && character == quote) {
            quote = QChar();
        } else if (quote.isNull() && (character == QLatin1Char('"')
                                      || character == QLatin1Char('\''))) {
            quote = character;
        } else if (quote.isNull() && character == QLatin1Char('#') && i > 0) {
            return value.left(i).trimmed();
        }
    }
    return value.trimmed();
}

bool isOperator(const QString &token) {
    return token == plusSign || token == minusSign
        || token == multiplySign || token == divideSign
        || token == powerSign;
}

// Digits are entered raw, so "5." and "-" can linger while typing. Seal them
// into plain numbers before they join the expression.
QString sealNumber(const QString &entry) {
    QString sealed = entry;
    if (sealed.endsWith(QLatin1Char('.')))
        sealed.chop(1);
    if (sealed.isEmpty() || sealed == QStringLiteral("-"))
        return QStringLiteral("0");
    return sealed;
}

// A result, percent, or paste too large or small for plain digits arrives as
// 1e-07. It is a whole value: typing must not edit its exponent.
bool inExponentForm(const QString &entry) {
    return entry.contains(QLatin1Char('e'));
}

QString csvField(const QString &field) {
    const bool needsQuotes = field.contains(QLatin1Char(','))
        || field.contains(QLatin1Char('"'))
        || field.contains(QLatin1Char('\n'))
        || field.contains(QLatin1Char('\r'));
    if (!needsQuotes)
        return field;

    QString escaped = field;
    escaped.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    return QLatin1Char('"') + escaped + QLatin1Char('"');
}

QString localPathFromUrl(const QUrl &fileUrl) {
    if (!fileUrl.isValid())
        return {};
    if (fileUrl.isLocalFile())
        return fileUrl.toLocalFile();
    if (fileUrl.scheme().isEmpty())
        return fileUrl.toString(QUrl::PreferLocalFile);
    return {};
}

QString resolveExportPath(const QString &filePath, bool csvFormat) {
    if (filePath.isEmpty())
        return {};

    const QFileInfo info(filePath);
    const QString name = info.fileName();
    if (info.suffix().isEmpty() && !name.isEmpty() && !name.endsWith(QLatin1Char('.')))
        return filePath + (csvFormat ? QStringLiteral(".csv") : QStringLiteral(".txt"));
    return filePath;
}
}

Backend::Backend(QObject *parent, QLocale numberLocale)
    : QObject(parent), m_numberLocale(numberLocale) {
    // Older builds stored the compositor's size. On Hyprland 0.56 that size
    // was the tiled or maximized rectangle, and the maximized flag was set for
    // a normal window, so the next launch filled the screen. Drop both keys.
    discardSavedWindowGeometry();
    loadOmarchyTheme();
    watchOmarchyTheme();
    connect(&m_themeWatcher, &QFileSystemWatcher::fileChanged, this, [this]() {
        loadOmarchyTheme();
        watchOmarchyTheme();
    });
    connect(&m_themeWatcher, &QFileSystemWatcher::directoryChanged, this, [this]() {
        loadOmarchyTheme();
        watchOmarchyTheme();
    });
}

QString Backend::expression() const {
    if (m_errored || m_justEvaluated)
        return m_evaluatedExpression;
    return prettyExpression(m_tokens);
}

QString Backend::display() const {
    return displayNumber(plainDisplay());
}

// The display without thousands separators, which is what copy hands to other
// apps: a spreadsheet or terminal reads 1234567 more reliably than 1,234,567.
QString Backend::plainDisplay() const {
    if (m_errored)
        return tr("Error");
    if (!m_entry.isEmpty())
        return m_entry;
    if (m_justEvaluated)
        return m_result;
    return formatNumber(QLocale::c().toDouble(currentValue()));
}

// Operand tokens carry full round-trip precision when they come from a chained
// result; present every number at display precision instead.
QString Backend::prettyExpression(const QStringList &tokens) const {
    QStringList pretty;
    pretty.reserve(tokens.size());
    for (const QString &token : tokens)
        pretty << (isOperator(token)
                       ? token
                       : displayNumber(formatNumber(QLocale::c().toDouble(token))));
    return pretty.join(QLatin1Char(' '));
}

// The number the calculator is "at" right now: the entry being typed, or the
// operand the last operator was applied to, or the fresh-start zero.
QString Backend::currentValue() const {
    if (!m_entry.isEmpty())
        return sealNumber(m_entry);
    for (int i = m_tokens.size() - 1; i >= 0; --i) {
        if (!isOperator(m_tokens.at(i)))
            return m_tokens.at(i);
    }
    return QStringLiteral("0");
}

void Backend::pressKey(const QString &key) {
    if (key.size() == 1 && key.at(0).isDigit()) {
        pressDigit(key);
    } else if (key == QStringLiteral(".")) {
        pressDecimal();
    } else if (key == QStringLiteral("+")) {
        pressOperator(plusSign);
    } else if (key == QStringLiteral("-") || key == minusSign) {
        pressOperator(minusSign);
    } else if (key == QStringLiteral("*") || key == multiplySign) {
        pressOperator(multiplySign);
    } else if (key == QStringLiteral("/") || key == divideSign) {
        pressOperator(divideSign);
    } else if (key == QStringLiteral("^")) {
        pressOperator(powerSign);
    } else if (key == QStringLiteral("=")) {
        pressEquals();
    } else if (key == QStringLiteral("%")) {
        pressPercent();
    } else if (key == QStringLiteral("sign")) {
        pressToggleSign();
    } else if (key == QStringLiteral("backspace")) {
        pressBackspace();
    } else if (key == QStringLiteral("clear")) {
        pressClear();
    } else {
        return;
    }

    emit calculationChanged();
}

void Backend::pressDigit(const QString &digit) {
    if (m_errored)
        pressClear();
    if (m_justEvaluated) {
        // A digit after equals starts a new calculation rather than
        // appending to the result.
        pressClear();
    }
    if (inExponentForm(m_entry))
        m_entry.clear();

    if (m_entry == QStringLiteral("0")) {
        m_entry = digit;
        return;
    }
    if (m_entry == QStringLiteral("-0")) {
        m_entry = QStringLiteral("-") + digit;
        return;
    }

    // Fifteen significant digits is what the display format preserves; letting
    // the entry grow beyond that would silently round what was typed. The
    // zero in a leading "0." is not significant, so it does not count.
    int digits = 0;
    for (const QChar character : m_entry) {
        if (character.isDigit())
            ++digits;
    }
    if (m_entry.startsWith(QStringLiteral("0."))
            || m_entry.startsWith(QStringLiteral("-0.")))
        --digits;
    if (digits < 15)
        m_entry += digit;
}

void Backend::pressDecimal() {
    if (m_errored)
        pressClear();
    if (m_justEvaluated)
        pressClear();
    if (inExponentForm(m_entry))
        m_entry.clear();

    if (m_entry.isEmpty())
        m_entry = QStringLiteral("0.");
    else if (!m_entry.contains(QLatin1Char('.')))
        m_entry += QLatin1Char('.');
}

void Backend::pressOperator(const QString &pretty) {
    if (m_errored)
        return;

    if (m_justEvaluated) {
        // Chain from the exact result value, not its rounded display text, so
        // 1 ÷ 3 = × 3 comes back as 1. Seventeen significant digits round-trip
        // any double; the expression line re-rounds them for presentation.
        m_tokens = QStringList(QString::number(m_resultValue, 'g', 17));
        clearEvaluation();
    }

    if (!m_entry.isEmpty()) {
        m_tokens << sealNumber(m_entry) << pretty;
        m_entry.clear();
    } else if (m_tokens.isEmpty()) {
        m_tokens << QStringLiteral("0") << pretty;
    } else if (isOperator(m_tokens.last())) {
        m_tokens.last() = pretty;
    } else {
        m_tokens << pretty;
    }
}

void Backend::pressEquals() {
    if (m_errored || m_justEvaluated)
        return;

    QStringList finalTokens = m_tokens;
    if (!m_entry.isEmpty())
        finalTokens << sealNumber(m_entry);
    while (!finalTokens.isEmpty() && isOperator(finalTokens.last()))
        finalTokens.removeLast();
    if (finalTokens.isEmpty())
        return;

    m_evaluatedExpression = prettyExpression(finalTokens);
    bool ok = false;
    const double value = evaluateTokens(finalTokens, &ok);
    if (!ok) {
        m_errored = true;
    } else {
        m_resultValue = value;
        m_result = formatNumber(value);
        m_justEvaluated = true;
        recordHistory(m_evaluatedExpression, m_result);
    }
    m_tokens.clear();
    m_entry.clear();
}

// iOS-style percent: with a pending + or −, x% means x percent of the running
// total, so 200 + 10 % = gives 220. With ×, ÷, or ^ (or on its own) x% is
// simply x ÷ 100, so 200 × 10 % = gives 20.
void Backend::pressPercent() {
    if (m_errored)
        return;

    if (m_justEvaluated) {
        const double percent = m_resultValue / 100.0;
        clearEvaluation();
        m_entry = formatNumber(percent);
        return;
    }

    bool ok = false;
    const double value = QLocale::c().toDouble(currentValue(), &ok);
    if (!ok)
        return;

    double percent = value / 100.0;
    if (!m_tokens.isEmpty() && (m_tokens.last() == plusSign || m_tokens.last() == minusSign)) {
        QStringList leftSide = m_tokens;
        leftSide.removeLast();
        bool baseOk = false;
        const double base = evaluateTokens(leftSide, &baseOk);
        if (baseOk) {
            percent = base * value / 100.0;
            // 1e308 + 100 % overflows multiplying first; dividing first
            // would round a tiny percentage, so only fall back to it.
            if (!std::isfinite(percent))
                percent = base * (value / 100.0);
        }
    }
    if (!std::isfinite(percent)) {
        m_evaluatedExpression = prettyExpression(m_tokens + QStringList(currentValue()))
            + QStringLiteral(" %");
        m_errored = true;
        m_tokens.clear();
        m_entry.clear();
        return;
    }
    m_entry = formatNumber(percent);
}

void Backend::pressToggleSign() {
    if (m_errored)
        return;
    if (m_justEvaluated)
        beginEditingAfterResult();

    // With nothing typed yet, start a fresh negative operand instead of
    // dredging up the previous one: 4 + ± 2 enters -2, not -42.
    if (m_entry.isEmpty()) {
        m_entry = QStringLiteral("-0");
        return;
    }

    if (m_entry.startsWith(QLatin1Char('-')))
        m_entry.remove(0, 1);
    else
        m_entry.prepend(QLatin1Char('-'));
}

void Backend::pressBackspace() {
    if (m_errored) {
        pressClear();
        return;
    }
    if (m_justEvaluated)
        beginEditingAfterResult();
    if (inExponentForm(m_entry)) {
        m_entry = QStringLiteral("0");
        return;
    }

    m_entry.chop(1);
    if (m_entry == QStringLiteral("-"))
        m_entry.clear();
}

void Backend::pressClear() {
    m_tokens.clear();
    m_entry.clear();
    clearEvaluation();
    m_errored = false;
}

// Editing after equals picks up from the result's displayed digits, with the
// old expression cleared away so the new one grows from "42" rather than
// "42 × 3 + 7".
void Backend::beginEditingAfterResult() {
    m_entry = m_result;
    m_tokens.clear();
    clearEvaluation();
}

void Backend::recordHistory(const QString &expression, const QString &result) {
    while (m_history.size() >= maxHistoryEntries)
        m_history.removeFirst();
    m_history.append({expression, result});
}

void Backend::clearEvaluation() {
    m_result.clear();
    m_resultValue = 0;
    m_evaluatedExpression.clear();
    m_justEvaluated = false;
}

double Backend::evaluateTokens(const QStringList &tokens, bool *ok) {
    bool localOk = false;
    if (!ok)
        ok = &localOk;

    *ok = false;
    if (tokens.size() % 2 == 0)
        return 0;

    QList<double> values;
    QStringList operators;

    bool numberOk = false;
    values << QLocale::c().toDouble(tokens.first(), &numberOk);
    if (!numberOk)
        return 0;

    for (int i = 1; i + 1 < tokens.size(); i += 2) {
        const QString &op = tokens.at(i);
        const double operand = QLocale::c().toDouble(tokens.at(i + 1), &numberOk);
        if (!numberOk || !isOperator(op))
            return 0;
        operators << op;
        values << operand;
    }

    // Fold ^ right-to-left so 2 ^ 3 ^ 2 is 2^(3^2), not (2^3)^2. Then fold ×
    // and ÷ left-to-right, then + and −.
    for (int i = operators.size() - 1; i >= 0; --i) {
        if (operators.at(i) != powerSign)
            continue;

        const double base = values.at(i);
        const double exponent = values.at(i + 1);
        // A negative base with a fractional exponent has no real result.
        if (base < 0.0 && std::floor(exponent) != exponent)
            return 0;

        const double powered = std::pow(base, exponent);
        if (!std::isfinite(powered))
            return 0;

        values[i] = powered;
        values.removeAt(i + 1);
        operators.removeAt(i);
    }

    QList<double> additiveValues;
    QStringList additiveOperators;
    additiveValues << values.first();
    for (int i = 0; i < operators.size(); ++i) {
        const QString &op = operators.at(i);
        const double operand = values.at(i + 1);
        if (op == multiplySign) {
            additiveValues.last() *= operand;
        } else if (op == divideSign) {
            additiveValues.last() /= operand;
        } else {
            additiveOperators << op;
            additiveValues << operand;
        }
    }

    double total = additiveValues.first();
    for (int i = 0; i < additiveOperators.size(); ++i) {
        if (additiveOperators.at(i) == plusSign)
            total += additiveValues.at(i + 1);
        else
            total -= additiveValues.at(i + 1);
    }

    if (!std::isfinite(total))
        return 0;

    *ok = true;
    return total;
}

QString Backend::formatNumber(double value) {
    if (value == 0)
        value = 0;  // Collapse negative zero.

    // Fifteen significant digits keeps binary-float noise like
    // 0.1 + 0.2 = 0.30000000000000004 out of the display while showing
    // every integer the 15-digit entry limit can produce exactly; larger
    // magnitudes fall back to scientific notation.
    return QString::number(value, 'g', 15);
}

// Change only the separators so a trailing decimal point and typed fractional
// zeros survive exactly as entered.
QString Backend::displayNumber(const QString &number) const {
    const int start = number.startsWith(QLatin1Char('-')) ? 1 : 0;
    int end = start;
    while (end < number.size() && number.at(end).isDigit())
        ++end;
    QString formatted = number;
    if (end > start && end < number.size() && number.at(end) == QLatin1Char('.'))
        formatted.replace(end, 1, decimalPoint());
    const QString separator = m_numberLocale.groupSeparator();
    for (int i = end - 3; i > start; i -= 3)
        formatted.insert(i, separator);
    return formatted;
}

void Backend::copyResult() const {
    if (QClipboard *clipboard = QGuiApplication::clipboard())
        clipboard->setText(plainDisplay());
}

QString Backend::formatHistoryText() const {
    if (m_history.isEmpty())
        return {};

    QStringList lines;
    lines.reserve(m_history.size());
    for (const HistoryEntry &entry : m_history) {
        lines << entry.expression + QStringLiteral(" = ") + displayNumber(entry.result);
    }
    return lines.join(QLatin1Char('\n'));
}

QString Backend::formatHistoryCsv() const {
    if (m_history.isEmpty())
        return {};

    QStringList lines;
    lines.reserve(m_history.size() + 1);
    lines << QStringLiteral("expression,result");
    for (const HistoryEntry &entry : m_history) {
        lines << csvField(entry.expression) + QLatin1Char(',') + csvField(entry.result);
    }
    return lines.join(QStringLiteral("\r\n"));
}

bool Backend::copyHistory() const {
    if (m_history.isEmpty())
        return false;

    QClipboard *clipboard = QGuiApplication::clipboard();
    if (!clipboard)
        return false;

    clipboard->setText(formatHistoryText());
    return true;
}

bool Backend::exportTargetExists(const QUrl &fileUrl, bool csvFormat) const {
    if (m_history.isEmpty())
        return false;

    const QString resolvedPath = resolveExportPath(localPathFromUrl(fileUrl), csvFormat);
    if (resolvedPath.isEmpty())
        return false;

    const QFileInfo resolvedInfo(resolvedPath);
    if (resolvedInfo.isDir())
        return false;
    return resolvedInfo.exists() || resolvedInfo.isSymLink();
}

QString Backend::exportTargetFileName(const QUrl &fileUrl, bool csvFormat) const {
    const QString resolvedPath = resolveExportPath(localPathFromUrl(fileUrl), csvFormat);
    if (resolvedPath.isEmpty())
        return {};
    return QFileInfo(resolvedPath).fileName();
}

bool Backend::exportHistory(const QUrl &fileUrl, bool csvFormat) const {
    const QString resolvedPath = resolveExportPath(localPathFromUrl(fileUrl), csvFormat);
    return exportHistoryToPath(resolvedPath, csvFormat);
}

bool Backend::exportHistoryToPath(const QString &filePath, bool csvFormat) const {
    if (m_history.isEmpty() || filePath.isEmpty())
        return false;

    bool useCsv = csvFormat;
    if (filePath.endsWith(QStringLiteral(".csv"), Qt::CaseInsensitive))
        useCsv = true;
    else if (filePath.endsWith(QStringLiteral(".txt"), Qt::CaseInsensitive))
        useCsv = false;

    const QString content = useCsv
        ? formatHistoryCsv() + QStringLiteral("\r\n")
        : formatHistoryText() + QLatin1Char('\n');
    const QByteArray bytes = content.toUtf8();

    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    if (file.write(bytes) != bytes.size()) {
        file.cancelWriting();
        return false;
    }
    return file.commit();
}

// Paste replaces the current entry when the clipboard holds a number,
// tolerating surrounding whitespace, thousands separators, a decimal comma,
// and the typographic minus this calculator itself puts in expressions.
void Backend::pasteNumber() {
    const QClipboard *clipboard = QGuiApplication::clipboard();
    if (!clipboard)
        return;

    QString text = clipboard->text().trimmed();
    text.replace(minusSign, QStringLiteral("-"));
    // Prefer the ungrouped format copyResult() puts on the clipboard.
    bool ok = false;
    double value = text.toDouble(&ok);
    if (!ok) {
        const QString separator = m_numberLocale.groupSeparator();
        const QRegularExpression grouped(QStringLiteral("^[+-]?[0-9]{1,3}(?:%1[0-9]{3})+(?:%2[0-9]*)?$")
                                             .arg(QRegularExpression::escape(separator),
                                                  QRegularExpression::escape(decimalPoint())));
        QString local = text;
        if (!separator.isEmpty() && grouped.match(text).hasMatch())
            local.remove(separator);
        local.replace(QLatin1Char('e'), m_numberLocale.exponential(), Qt::CaseInsensitive);
        value = m_numberLocale.toDouble(local, &ok);
    }
    if (!ok) {
        text.remove(QLatin1Char(' '));
        value = QLocale::c().toDouble(text, &ok);
    }
    if (!ok) {
        text.replace(QLatin1Char(','), QLatin1Char('.'));
        value = QLocale::c().toDouble(text, &ok);
    }
    if (!ok || !std::isfinite(value))
        return;

    if (m_errored || m_justEvaluated)
        pressClear();
    m_entry = formatNumber(value);
    emit calculationChanged();
}

QVariantMap Backend::defaultWindowSize() const {
    qreal scale = m_textScale;
    if (!std::isfinite(scale) || scale <= 0)
        scale = 1.0;

    // 400×568 is the v0.2.2 design size. The minimum matches Main.qml, so a
    // text scale below 1 still opens at a usable calculator.
    QVariantMap size;
    size.insert(QStringLiteral("width"), qMax(300, qRound(400 * scale)));
    size.insert(QStringLiteral("height"), qMax(430, qRound(568 * scale)));
    return size;
}

void Backend::discardSavedWindowGeometry() {
    QSettings settings;
    const bool hadGeometry = settings.contains(QStringLiteral("window/geometry"));
    const bool hadMaximized = settings.contains(QStringLiteral("window/maximized"));
    if (!hadGeometry && !hadMaximized)
        return;

    settings.remove(QStringLiteral("window/geometry"));
    settings.remove(QStringLiteral("window/maximized"));
    settings.sync();
}

void Backend::setDarkMode(bool darkMode) {
    if (m_darkMode == darkMode)
        return;

    m_darkMode = darkMode;
    loadOmarchyTheme();
    emit darkModeChanged();
}

void Backend::setTextScale(qreal textScale) {
    if (qFuzzyCompare(m_textScale, textScale))
        return;

    m_textScale = textScale;
    emit textScaleChanged();
}

void Backend::loadOmarchyTheme() {
    const QString colorsPath = QDir::homePath()
        + QStringLiteral("/.local/state/omarchy/current/theme/colors.toml");
    QString themeMode;
    QString themeBackground;
    QString themeForeground;
    QString themeAccent;
    QString themeSelection;
    QFile file(colorsPath);
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&file);
        while (!in.atEnd()) {
            const QString line = in.readLine().trimmed();
            if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
                continue;

            const int equals = line.indexOf(QLatin1Char('='));
            if (equals < 0)
                continue;

            const QString key = line.left(equals).trimmed();
            QString value = withoutTomlComment(line.mid(equals + 1));
            if (value.size() >= 2
                    && ((value.front() == QLatin1Char('"') && value.back() == QLatin1Char('"'))
                        || (value.front() == QLatin1Char('\'') && value.back() == QLatin1Char('\''))))
                value = value.mid(1, value.size() - 2);

            if (key == QStringLiteral("mode"))
                themeMode = value;
            else if (key == QStringLiteral("background") && QColor(value).isValid())
                themeBackground = value;
            else if (key == QStringLiteral("foreground") && QColor(value).isValid())
                themeForeground = value;
            else if (key == QStringLiteral("accent") && QColor(value).isValid())
                themeAccent = value;
            else if (key == QStringLiteral("selection") && QColor(value).isValid())
                themeSelection = value;
        }
    }

    bool themeModeKnown = false;
    bool themeIsDark = m_darkMode;
    if (themeMode == QStringLiteral("dark")) {
        themeIsDark = true;
        themeModeKnown = true;
    } else if (themeMode == QStringLiteral("light")) {
        themeIsDark = false;
        themeModeKnown = true;
    } else {
        const QColor background(themeBackground);
        if (background.isValid()) {
            const double luminance = 0.299 * background.redF()
                + 0.587 * background.greenF() + 0.114 * background.blueF();
            themeIsDark = luminance < 0.5;
            themeModeKnown = true;
        }
    }
    if (themeModeKnown && themeIsDark != m_darkMode) {
        m_darkMode = themeIsDark;
        emit darkModeChanged();
    }

    m_themeBackground = themeBackground.isEmpty()
        ? (m_darkMode ? QStringLiteral("#101010") : QStringLiteral("#ffffff")) : themeBackground;
    m_themeForeground = themeForeground.isEmpty()
        ? (m_darkMode ? QStringLiteral("#eeeeee") : QStringLiteral("#222324")) : themeForeground;
    m_themeAccent = themeAccent.isEmpty()
        ? (m_darkMode ? QStringLiteral("#5584aa") : QStringLiteral("#2077b2")) : themeAccent;
    m_themeSelection = themeSelection.isEmpty()
        ? (m_darkMode ? QStringLiteral("#186a9a") : QStringLiteral("#2077b2")) : themeSelection;

    emit themeColorsChanged();
}

void Backend::watchOmarchyTheme() {
    const QStringList watched = m_themeWatcher.files() + m_themeWatcher.directories();
    if (!watched.isEmpty())
        m_themeWatcher.removePaths(watched);

    const QString currentDir = QDir::homePath()
        + QStringLiteral("/.local/state/omarchy/current");
    const QString themeDir = currentDir + QStringLiteral("/theme");
    const QString colorsPath = themeDir + QStringLiteral("/colors.toml");

    if (QDir(currentDir).exists())
        m_themeWatcher.addPath(currentDir);
    if (QDir(themeDir).exists())
        m_themeWatcher.addPath(themeDir);
    if (QFile::exists(colorsPath))
        m_themeWatcher.addPath(colorsPath);
}
