#include <QtTest>
#include <QClipboard>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickStyle>
#include <QRect>
#include <QSettings>
#include <QUrl>
#include <QVariant>
#include <cmath>
#include <memory>

#include "backend.h"
#include "systemtheme.h"
#include "translator.h"

namespace {
void press(Backend &calculator, const QString &keys) {
    const QStringList sequence = keys.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (const QString &key : sequence)
        calculator.pressKey(key);
}
}

class OmacalcTest : public QObject {
    Q_OBJECT

public:
    static void initMain() {
        // Tests that need a different numeric locale pass one to Backend.
        qputenv("LC_ALL", "C");
    }

private slots:
    void initTestCase() {
        QVERIFY(m_settingsDirectory.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope,
                           m_settingsDirectory.path());
    }

    void startsAtZero() {
        Backend calculator;
        QCOMPARE(calculator.display(), QStringLiteral("0"));
        QCOMPARE(calculator.expression(), QString());
    }

    void calculatesPowers() {
        Backend calculator;
        press(calculator, "2 ^ 2 =");
        QCOMPARE(calculator.display(), QStringLiteral("4"));

        press(calculator, "clear 2 × 3 ^ 2 =");
        QCOMPARE(calculator.display(), QStringLiteral("18"));

        press(calculator, "clear 2 ^ 3 × 2 =");
        QCOMPARE(calculator.display(), QStringLiteral("16"));

        press(calculator, "clear 2 ^ 3 ^ 2 =");
        QCOMPARE(calculator.display(), QStringLiteral("512"));

        press(calculator, "clear 2 ^ 0 =");
        QCOMPARE(calculator.display(), QStringLiteral("1"));

        press(calculator, "clear 2 ^ 3 = ^ 2 =");
        QCOMPARE(calculator.display(), QStringLiteral("64"));

        press(calculator, "clear 2 sign ^ 3 =");
        QCOMPARE(calculator.display(), QStringLiteral("-8"));

        press(calculator, "clear 0 ^ 0 =");
        QCOMPARE(calculator.display(), QStringLiteral("1"));

        press(calculator, "clear 0 ^ 1 sign =");
        QCOMPARE(calculator.display(), QStringLiteral("Error"));

        press(calculator, "clear 2 sign ^ 0 . 5 =");
        QCOMPARE(calculator.display(), QStringLiteral("Error"));
        press(calculator, "5");
        QCOMPARE(calculator.display(), QStringLiteral("5"));
    }

    void calculatesWithPrecedence() {
        Backend calculator;
        press(calculator, "4 2 × 3 + 7 =");
        QCOMPARE(calculator.display(), QStringLiteral("133"));
        QCOMPARE(calculator.expression(), QStringLiteral("42 × 3 + 7"));

        press(calculator, "clear 2 + 3 × 4 =");
        QCOMPARE(calculator.display(), QStringLiteral("14"));

        press(calculator, "clear 1 0 - 4 ÷ 2 =");
        QCOMPARE(calculator.display(), QStringLiteral("8"));
    }

    void showsEntryWhileTyping() {
        Backend calculator;
        press(calculator, "4 2 ×");
        QCOMPARE(calculator.display(), QStringLiteral("42"));
        QCOMPARE(calculator.expression(), QStringLiteral("42 ×"));

        press(calculator, "3");
        QCOMPARE(calculator.display(), QStringLiteral("3"));
    }

    void handlesDecimals() {
        Backend calculator;
        press(calculator, ". 5 + . 2 5 =");
        QCOMPARE(calculator.display(), QStringLiteral("0.75"));

        // Binary-float noise stays out of the display.
        press(calculator, "clear 0 . 1 + 0 . 2 =");
        QCOMPARE(calculator.display(), QStringLiteral("0.3"));

        // A second decimal point in one number is ignored.
        press(calculator, "clear 1 . 5 . 5");
        QCOMPARE(calculator.display(), QStringLiteral("1.55"));
    }

    void divisionByZeroErrors() {
        Backend calculator;
        press(calculator, "1 ÷ 0 =");
        QCOMPARE(calculator.display(), QStringLiteral("Error"));

        // Digits recover from an error without an explicit clear.
        press(calculator, "5");
        QCOMPARE(calculator.display(), QStringLiteral("5"));
    }

    void percentOfRunningTotal() {
        Backend calculator;

        // With a pending + or −, x% means x percent of the running total.
        press(calculator, "2 0 0 + 1 0 % =");
        QCOMPARE(calculator.display(), QStringLiteral("220"));

        press(calculator, "clear 2 0 0 - 1 0 % =");
        QCOMPARE(calculator.display(), QStringLiteral("180"));

        // With ×, ÷, or ^, or standalone, x% is simply x ÷ 100.
        press(calculator, "clear 2 0 0 × 1 0 % =");
        QCOMPARE(calculator.display(), QStringLiteral("20"));

        press(calculator, "clear 2 ^ 1 0 % =");
        QCOMPARE(calculator.display(), Backend::formatNumber(std::pow(2.0, 0.1)));

        press(calculator, "clear 5 0 %");
        QCOMPARE(calculator.display(), QStringLiteral("0.5"));

        // After equals, percent picks up from the result.
        press(calculator, "clear 4 0 + 1 0 = %");
        QCOMPARE(calculator.display(), QStringLiteral("0.5"));
    }

    void percentAndSign() {
        Backend calculator;
        press(calculator, "8 sign");
        QCOMPARE(calculator.display(), QStringLiteral("-8"));
        press(calculator, "sign");
        QCOMPARE(calculator.display(), QStringLiteral("8"));

        press(calculator, "clear 4 + 8 sign =");
        QCOMPARE(calculator.display(), QStringLiteral("-4"));
    }

    void signStartsNewOperand() {
        Backend calculator;

        // Sign with nothing typed starts a fresh negative operand rather than
        // negating the previous one: 4 + ± 2 = is 4 + (-2), not 4 + (-42).
        press(calculator, "4 + sign 2 =");
        QCOMPARE(calculator.display(), QStringLiteral("2"));
        QCOMPARE(calculator.expression(), QStringLiteral("4 + -2"));

        press(calculator, "clear sign");
        QCOMPARE(calculator.display(), QStringLiteral("-0"));
        press(calculator, "5");
        QCOMPARE(calculator.display(), QStringLiteral("-5"));
    }

    void chainsWithFullPrecision() {
        Backend calculator;

        // Chaining continues from the exact value, not the rounded display.
        press(calculator, "1 ÷ 3 = × 3 =");
        QCOMPARE(calculator.display(), QStringLiteral("1"));

        // Integers within the 15-digit entry limit survive exactly.
        press(calculator, "clear 9 9 9 9 9 9 9 9 9 9 9 9 9 9 =");
        QCOMPARE(calculator.display(), QStringLiteral("99,999,999,999,999"));
    }

    void capsEntryAtFifteenDigits() {
        Backend calculator;
        press(calculator, "1 2 3 4 5 6 7 8 9 1 2 3 4 5 6 7 8");
        QCOMPARE(calculator.display(), QStringLiteral("123,456,789,123,456"));

        // The decimal point does not count against the digit cap.
        press(calculator, "clear . 1 2 3 4 5 6 7 8 9 1 2 3 4 5 6 7");
        QCOMPARE(calculator.display(), QStringLiteral("0.123456789123456"));
    }

    void backspaceEdits() {
        Backend calculator;
        press(calculator, "1 2 3 backspace");
        QCOMPARE(calculator.display(), QStringLiteral("12"));

        press(calculator, "backspace backspace backspace");
        QCOMPARE(calculator.display(), QStringLiteral("0"));
    }

    void treatsExponentFormAsAWholeValue() {
        Backend calculator;

        // A digit after a tiny percent starts a new number rather than
        // extending the exponent of 1e-05 into 1e-055.
        press(calculator, ". 0 0 1 % 5");
        QCOMPARE(calculator.display(), QStringLiteral("5"));

        press(calculator, "clear . 0 0 1 % .");
        QCOMPARE(calculator.display(), QStringLiteral("0."));

        // Backspace on 1e+15 clears it rather than leaving 1e+1, which is 10.
        press(calculator, "clear 1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 × 1 0 = backspace");
        QCOMPARE(calculator.display(), QStringLiteral("0"));

        press(calculator, "clear . 0 0 1 % sign × 2 =");
        QCOMPARE(calculator.display(), QStringLiteral("-2e-05"));

        // A fresh number replaces only the operand, not the pending sum, and
        // a decimal point starts one too rather than landing after 1e-05.
        press(calculator, "clear 2 + . 0 0 1 % 5 =");
        QCOMPARE(calculator.display(), QStringLiteral("7"));
        press(calculator, "clear 2 + . 0 0 1 % . 5 =");
        QCOMPARE(calculator.display(), QStringLiteral("2.5"));

        // Backspace leaves a zero operand, not the 2 before it.
        press(calculator, "clear 2 + . 0 0 1 % backspace");
        QCOMPARE(calculator.display(), QStringLiteral("0"));
        QCOMPARE(calculator.expression(), QStringLiteral("2 +"));
    }

    void percentOfAHugeTotal() {
        Backend calculator;

        // 1e308 is near the largest double; taking 100 % of it must not
        // overflow on the way there.
        press(calculator, "1 0 ^ 3 0 8 = - 1 0 0 % =");
        QCOMPARE(calculator.display(), QStringLiteral("0"));

        // A percentage beyond any double is an error, not an "inf" entry.
        press(calculator, "clear 1 0 ^ 3 0 8 = + 1 0 0 0 %");
        QCOMPARE(calculator.display(), QStringLiteral("Error"));
        QCOMPARE(calculator.expression(), QStringLiteral("1e+308 + 1,000 %"));
    }

    void chainsFromResult() {
        Backend calculator;
        press(calculator, "6 × 7 = × 2 =");
        QCOMPARE(calculator.display(), QStringLiteral("84"));
        QCOMPARE(calculator.expression(), QStringLiteral("42 × 2"));

        // A digit after equals starts fresh instead of appending to the result.
        press(calculator, "9");
        QCOMPARE(calculator.display(), QStringLiteral("9"));
        QCOMPARE(calculator.expression(), QString());
    }

    void replacesDanglingOperator() {
        Backend calculator;
        press(calculator, "4 + × 2 =");
        QCOMPARE(calculator.display(), QStringLiteral("8"));

        // Equals with a trailing operator drops it.
        press(calculator, "clear 9 + =");
        QCOMPARE(calculator.display(), QStringLiteral("9"));
    }

    void pastesNumbers() {
        Backend calculator;
        QClipboard *clipboard = QGuiApplication::clipboard();

        clipboard->setText(QStringLiteral(" 42.5 "));
        calculator.pasteNumber();
        QCOMPARE(calculator.display(), QStringLiteral("42.5"));

        // A pasted number is a normal entry that calculates like any other.
        press(calculator, "+ . 5 =");
        QCOMPARE(calculator.display(), QStringLiteral("43"));

        // Decimal commas are welcome; garbage is ignored.
        clipboard->setText(QStringLiteral("1,5"));
        calculator.pasteNumber();
        QCOMPARE(calculator.display(), QStringLiteral("1.5"));

        clipboard->setText(QStringLiteral("not a number"));
        calculator.pasteNumber();
        QCOMPARE(calculator.display(), QStringLiteral("1.5"));

        // Thousands separators, as the display shows them, paste back in.
        clipboard->setText(QStringLiteral("1,234,567.89"));
        calculator.pasteNumber();
        QCOMPARE(calculator.display(), QStringLiteral("1,234,567.89"));

        clipboard->setText(QStringLiteral("−12,000"));
        calculator.pasteNumber();
        QCOMPARE(calculator.display(), QStringLiteral("-12,000"));
    }

    void groupsThousands() {
        Backend calculator;
        press(calculator, "1 2 3 4");
        QCOMPARE(calculator.display(), QStringLiteral("1,234"));

        // The fraction is not grouped, and a trailing point stays visible.
        press(calculator, ". 5 6 7 8");
        QCOMPARE(calculator.display(), QStringLiteral("1,234.5678"));

        press(calculator, "× 1 0 0 0 =");
        QCOMPARE(calculator.display(), QStringLiteral("1,234,567.8"));
        QCOMPARE(calculator.expression(), QStringLiteral("1,234.5678 × 1,000"));

        // Chaining and editing after a result work from the plain value.
        press(calculator, "+ 1 =");
        QCOMPARE(calculator.display(), QStringLiteral("1,234,568.8"));
        press(calculator, "backspace backspace");
        QCOMPARE(calculator.display(), QStringLiteral("1,234,568"));

        press(calculator, "clear 1 0 0 0 0 0 0 sign");
        QCOMPARE(calculator.display(), QStringLiteral("-1,000,000"));
    }

    void copiesWithoutSeparators() {
        Backend calculator;
        press(calculator, "1 2 3 4 5 6 7 . 5");
        calculator.copyResult();
        QCOMPARE(QGuiApplication::clipboard()->text(), QStringLiteral("1234567.5"));
    }

    void groupsDigits() {
        const Backend calculator(nullptr, QLocale(QStringLiteral("en_US")));
        QCOMPARE(calculator.displayNumber(QStringLiteral("0")), QStringLiteral("0"));
        QCOMPARE(calculator.displayNumber(QStringLiteral("999")), QStringLiteral("999"));
        QCOMPARE(calculator.displayNumber(QStringLiteral("1000")), QStringLiteral("1,000"));
        QCOMPARE(calculator.displayNumber(QStringLiteral("-100000")), QStringLiteral("-100,000"));
        QCOMPARE(calculator.displayNumber(QStringLiteral("0.123456")), QStringLiteral("0.123456"));
        QCOMPARE(calculator.displayNumber(QStringLiteral("1.5e+20")), QStringLiteral("1.5e+20"));
        QCOMPARE(calculator.displayNumber(QStringLiteral("Error")), QStringLiteral("Error"));
    }

    void usesNumericLocale() {
        Backend calculator(nullptr, QLocale(QStringLiteral("it_IT")));
        QCOMPARE(calculator.decimalPoint(), QStringLiteral(","));
        press(calculator, "1 2 3 4 .");
        QCOMPARE(calculator.display(), QStringLiteral("1.234,"));
        press(calculator, "5 6 0");
        QCOMPARE(calculator.display(), QStringLiteral("1.234,560"));
        press(calculator, "+ 1 =");
        QCOMPARE(calculator.expression(), QStringLiteral("1.234,56 + 1"));
        QCOMPARE(calculator.display(), QStringLiteral("1.235,56"));

        auto *clipboard = QGuiApplication::clipboard();
        clipboard->setText(QStringLiteral("1.234,56"));
        calculator.pasteNumber();
        QCOMPARE(calculator.display(), QStringLiteral("1.234,56"));
        clipboard->setText(QStringLiteral("1.234"));
        calculator.pasteNumber();
        QCOMPARE(calculator.display(), QStringLiteral("1,234"));
        calculator.copyResult();
        QCOMPARE(clipboard->text(), QStringLiteral("1.234"));
    }

    void pastesScientificNotationWithLocalizedDecimalPoint() {
        Backend calculator(nullptr, QLocale(QStringLiteral("ar_EG")));
        auto *clipboard = QGuiApplication::clipboard();
        clipboard->setText(QStringLiteral("1٫5e+20"));
        calculator.pasteNumber();
        QCOMPARE(calculator.display(), QStringLiteral("1٫5e+20"));
        calculator.copyResult();
        QCOMPARE(clipboard->text(), QStringLiteral("1.5e+20"));
    }

    void evaluatesTokens() {
        bool ok = false;
        QCOMPARE(Backend::evaluateTokens({"2", "+", "3", "×", "4"}, &ok), 14.0);
        QVERIFY(ok);

        QCOMPARE(Backend::evaluateTokens({"2", "^", "3"}, &ok), 8.0);
        QVERIFY(ok);

        QCOMPARE(Backend::evaluateTokens({"2", "^", "3", "^", "2"}, &ok), 512.0);
        QVERIFY(ok);

        Backend::evaluateTokens({"2", "+"}, &ok);
        QVERIFY(!ok);

        Backend::evaluateTokens({"1", "÷", "0"}, &ok);
        QVERIFY(!ok);
    }

    void opensAtTheDesignSizeForTheTextScale() {
        Backend calculator;
        calculator.setTextScale(1);
        QVariantMap size = calculator.defaultWindowSize();
        QCOMPARE(size.value(QStringLiteral("width")).toInt(), 400);
        QCOMPARE(size.value(QStringLiteral("height")).toInt(), 568);

        calculator.setTextScale(1.5);
        size = calculator.defaultWindowSize();
        QCOMPARE(size.value(QStringLiteral("width")).toInt(), 600);
        QCOMPARE(size.value(QStringLiteral("height")).toInt(), 852);

        // Below the design size the window stays at Main.qml's minimum.
        calculator.setTextScale(0.5);
        size = calculator.defaultWindowSize();
        QCOMPARE(size.value(QStringLiteral("width")).toInt(), 300);
        QCOMPARE(size.value(QStringLiteral("height")).toInt(), 430);

        calculator.setTextScale(qQNaN());
        size = calculator.defaultWindowSize();
        QCOMPARE(size.value(QStringLiteral("width")).toInt(), 400);
        QCOMPARE(size.value(QStringLiteral("height")).toInt(), 568);
    }

    void dropsASavedWindowRectangle() {
        QSettings written;
        written.setValue(QStringLiteral("window/geometry"), QRect(0, 0, 1896, 1030));
        written.setValue(QStringLiteral("window/maximized"), true);
        written.setValue(QStringLiteral("unrelated"), QStringLiteral("kept"));
        written.sync();

        Backend calculator;
        Q_UNUSED(calculator);

        QSettings stored;
        QVERIFY(!stored.contains(QStringLiteral("window/geometry")));
        QVERIFY(!stored.contains(QStringLiteral("window/maximized")));
        QCOMPARE(stored.value(QStringLiteral("unrelated")).toString(), QStringLiteral("kept"));
    }

    void normalizesThePortalTextScale() {
        bool known = false;
        QCOMPARE(SystemTheme::normalizedTextScale(QVariant(1.25), &known), 1.25);
        QVERIFY(known);

        known = false;
        QCOMPARE(SystemTheme::normalizedTextScale(QVariant(4.0), &known), 3.0);
        QVERIFY(known);

        known = false;
        QCOMPARE(SystemTheme::normalizedTextScale(QVariant(0.1), &known), 0.5);
        QVERIFY(known);

        known = false;
        QCOMPARE(SystemTheme::normalizedTextScale(QVariant(0.0), &known), 1.0);
        QVERIFY(!known);

        known = false;
        QCOMPARE(SystemTheme::normalizedTextScale(QVariant(QStringLiteral("nope")), &known), 1.0);
        QVERIFY(!known);
    }

    void readsThePortalTextScaleWithoutStalling() {
        QElapsedTimer timer;
        timer.start();
        SystemTheme theme;
        QVERIFY(timer.elapsed() < 2000);
        QVERIFY(theme.textScale() >= 0.5);
        QVERIFY(theme.textScale() <= 3.0);
    }

    void everyCatalogParses() {
        // A broken catalog loads as nothing, which shows English rather than failing.
        const QString catalogs = QFINDTESTDATA("../src/i18n");
        QVERIFY(!catalogs.isEmpty());
        const QStringList files = QDir(catalogs).entryList({QStringLiteral("*.json")});
        QVERIFY(!files.isEmpty());
        for (const QString &name : files) {
            QFile file(catalogs + QLatin1Char('/') + name);
            QVERIFY(file.open(QIODevice::ReadOnly));
            QJsonParseError error;
            const QJsonDocument catalog = QJsonDocument::fromJson(file.readAll(), &error);
            QVERIFY2(error.error == QJsonParseError::NoError && catalog.isObject(),
                     qPrintable(name + QStringLiteral(": ") + error.errorString()));
            for (const QJsonValue &value : catalog.object())
                QVERIFY2(value.isString() && !value.toString().isEmpty(), qPrintable(name));
        }
    }

    void showsErrorInTheOmarchyLanguage() {
        QTemporaryDir directory;
        QFile language(directory.filePath(QStringLiteral("language")));
        QVERIFY(language.open(QIODevice::WriteOnly));
        language.write("da\n");
        language.close();

        Translator translator(language.fileName(), QFINDTESTDATA("../src/i18n"));
        QCoreApplication::installTranslator(&translator);
        Backend calculator;
        press(calculator, "1 ÷ 0 =");
        const QString display = calculator.display();
        QCoreApplication::removeTranslator(&translator);
        QGuiApplication::setLayoutDirection(Qt::LeftToRight);
        QLocale::setDefault(QLocale::c());

        QCOMPARE(display, QStringLiteral("Fejl"));
    }

    void formatsNumbers() {
        QCOMPARE(Backend::formatNumber(133), QStringLiteral("133"));
        QCOMPARE(Backend::formatNumber(0.1 + 0.2), QStringLiteral("0.3"));
        QCOMPARE(Backend::formatNumber(-0.0), QStringLiteral("0"));
        QCOMPARE(Backend::formatNumber(1e15), QStringLiteral("1e+15"));
    }

    void loadsCurrentOmarchyTheme() {
        QTemporaryDir homeDirectory;
        QVERIFY(homeDirectory.isValid());

        const QByteArray originalHome = qgetenv("HOME");
        struct HomeRestorer {
            QByteArray value;
            ~HomeRestorer() { qputenv("HOME", value); }
        } restoreHome{originalHome};
        QVERIFY(qputenv("HOME", homeDirectory.path().toUtf8()));

        const QString themeDirectory = homeDirectory.path()
            + QStringLiteral("/.local/state/omarchy/current/theme");
        QVERIFY(QDir().mkpath(themeDirectory));

        QFile colorsFile(themeDirectory + QStringLiteral("/colors.toml"));
        QVERIFY(colorsFile.open(QIODevice::WriteOnly | QIODevice::Text));
        const QByteArray palette(
            "mode = \"light\" # a light theme\n"
            "accent = \"#112233\" # button accent\n"
            "selection = \"#445566\" # selection color\n"
            "background = \"#fefefe\" # canvas\n"
            "foreground = \"#101010\" # text\n");
        QCOMPARE(colorsFile.write(palette), qint64(palette.size()));
        colorsFile.close();

        Backend calculator;
        QCOMPARE(calculator.themeBackground(), QStringLiteral("#fefefe"));
        QCOMPARE(calculator.themeForeground(), QStringLiteral("#101010"));
        QCOMPARE(calculator.themeAccent(), QStringLiteral("#112233"));
        QCOMPARE(calculator.themeSelection(), QStringLiteral("#445566"));
        QVERIFY(!calculator.darkMode());

        QVERIFY(colorsFile.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
        const QByteArray invalidPalette(
            "mode = \"light\"\n"
            "background = \"not a color\" # invalid canvas\n"
            "foreground = #101010 # bare hex text\n");
        QCOMPARE(colorsFile.write(invalidPalette), qint64(invalidPalette.size()));
        colorsFile.close();

        Backend withInvalidColor;
        QCOMPARE(withInvalidColor.themeBackground(), QStringLiteral("#ffffff"));
        QCOMPARE(withInvalidColor.themeForeground(), QStringLiteral("#101010"));
        QCOMPARE(withInvalidColor.themeAccent(), QStringLiteral("#2077b2"));
        QCOMPARE(withInvalidColor.themeSelection(), QStringLiteral("#2077b2"));
        QVERIFY(!withInvalidColor.darkMode());
    }

    void emptyHistoryDoesNothing() {
        Backend calculator;
        QVERIFY(!calculator.hasHistory());
        QCOMPARE(calculator.formatHistoryText(), QString());
        QCOMPARE(calculator.formatHistoryCsv(), QString());

        QClipboard *clipboard = QGuiApplication::clipboard();
        clipboard->setText(QStringLiteral("existing clipboard"));
        QVERIFY(!calculator.copyHistory());
        QCOMPARE(clipboard->text(), QStringLiteral("existing clipboard"));

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString filePath = dir.filePath(QStringLiteral("history.txt"));
        QVERIFY(!calculator.exportHistory(QUrl::fromLocalFile(filePath)));
        QVERIFY(!QFile::exists(filePath));
    }

    void recordsHistoryAcrossClearAndChainsWithoutErrorsOrDuplicates() {
        Backend calculator(nullptr, QLocale(QStringLiteral("en_US")));

        // Pressing equals on a fresh calculator records nothing.
        press(calculator, "=");
        QVERIFY(!calculator.hasHistory());

        press(calculator, "6 × 7 = =");
        QVERIFY(calculator.hasHistory());

        // Chaining records the chained calculation as a second entry.
        press(calculator, "× 2 =");

        // Errored calculations are not recorded.
        press(calculator, "clear 1 ÷ 0 =");

        // Clear keeps existing session history intact.
        press(calculator, "clear 1 2 3 4 × 2 =");

        QCOMPARE(calculator.formatHistoryText(),
                 QStringLiteral("6 × 7 = 42\n"
                                "42 × 2 = 84\n"
                                "1,234 × 2 = 2,468"));

        QCOMPARE(calculator.formatHistoryCsv(),
                 QStringLiteral("expression,result\r\n"
                                "6 × 7,42\r\n"
                                "42 × 2,84\r\n"
                                "\"1,234 × 2\",2468"));
    }

    void formatsHistoryInNonUsLocale() {
        Backend calculator(nullptr, QLocale(QStringLiteral("it_IT")));
        press(calculator, "1 2 3 4 . 5 6 + 1 =");

        QCOMPARE(calculator.formatHistoryText(),
                 QStringLiteral("1.234,56 + 1 = 1.235,56"));
        QCOMPARE(calculator.formatHistoryCsv(),
                 QStringLiteral("expression,result\r\n"
                                "\"1.234,56 + 1\",1235.56"));
    }

    void copiesHistoryToClipboard() {
        Backend calculator(nullptr, QLocale(QStringLiteral("en_US")));
        press(calculator, "2 + 3 = clear 1 0 0 0 + 5 =");

        QVERIFY(calculator.copyHistory());
        QCOMPARE(QGuiApplication::clipboard()->text(),
                 QStringLiteral("2 + 3 = 5\n1,000 + 5 = 1,005"));
    }

    void exportsHistoryAsTextAndCsv() {
        Backend calculator(nullptr, QLocale(QStringLiteral("en_US")));
        press(calculator, "1 2 3 4 × 2 = clear 1 0 ÷ 4 =");

        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QString txtPath = dir.filePath(QStringLiteral("session.txt"));
        QVERIFY(calculator.exportHistory(QUrl::fromLocalFile(txtPath), true));
        QFile txtFile(txtPath);
        QVERIFY(txtFile.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(txtFile.readAll()),
                 QStringLiteral("1,234 × 2 = 2,468\n10 ÷ 4 = 2.5\n"));

        const QString csvPath = dir.filePath(QStringLiteral("session.CSV"));
        QVERIFY(calculator.exportHistory(QUrl::fromLocalFile(csvPath), false));
        QFile csvFile(csvPath);
        QVERIFY(csvFile.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(csvFile.readAll()),
                 QStringLiteral("expression,result\r\n\"1,234 × 2\",2468\r\n10 ÷ 4,2.5\r\n"));

        // Extensionless paths append .csv or .txt based on the selected filter.
        const QString noExtPath = dir.filePath(QStringLiteral("history"));
        const QUrl noExtUrl = QUrl::fromLocalFile(noExtPath);
        const QString expectedCsvPath = dir.filePath(QStringLiteral("history.csv"));
        const QString expectedTxtPath = dir.filePath(QStringLiteral("history.txt"));

        // An unrelated existing extensionless "history" file does not cause a
        // false overwrite check when the resolved target "history.txt" does not exist.
        QFile unrelatedFile(noExtPath);
        QVERIFY(unrelatedFile.open(QIODevice::WriteOnly));
        unrelatedFile.write("unrelated");
        unrelatedFile.close();
        QVERIFY(!calculator.exportTargetExists(noExtUrl, false));
        QVERIFY(!calculator.exportTargetExists(noExtUrl, true));

        QCOMPARE(calculator.exportTargetFileName(noExtUrl, true), QStringLiteral("history.csv"));
        QVERIFY(calculator.exportHistory(noExtUrl, true));
        QFile noExtCsvFile(expectedCsvPath);
        QVERIFY(noExtCsvFile.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(noExtCsvFile.readAll()),
                 QStringLiteral("expression,result\r\n\"1,234 × 2\",2468\r\n10 ÷ 4,2.5\r\n"));

        // Existing targets report true whether given extensionless or with explicit suffix.
        QVERIFY(calculator.exportTargetExists(noExtUrl, true));
        QVERIFY(calculator.exportTargetExists(QUrl::fromLocalFile(expectedCsvPath), true));

        QVERIFY(!calculator.exportTargetExists(noExtUrl, false));
        QCOMPARE(calculator.exportTargetFileName(noExtUrl, false), QStringLiteral("history.txt"));
        QVERIFY(calculator.exportHistory(noExtUrl, false));
        QFile noExtTxtFile(expectedTxtPath);
        QVERIFY(noExtTxtFile.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(noExtTxtFile.readAll()),
                 QStringLiteral("1,234 × 2 = 2,468\n10 ÷ 4 = 2.5\n"));
        QVERIFY(calculator.exportTargetExists(noExtUrl, false));
        QVERIFY(calculator.exportTargetExists(QUrl::fromLocalFile(expectedTxtPath), false));

        // Existing directories are not replaceable files and fail export cleanly.
        const QString dirTargetPath = dir.filePath(QStringLiteral("subdir.txt"));
        QVERIFY(QDir().mkpath(dirTargetPath));
        const QUrl dirTargetUrl = QUrl::fromLocalFile(dirTargetPath);
        QVERIFY(!calculator.exportTargetExists(dirTargetUrl, false));
        QVERIFY(!calculator.exportHistory(dirTargetUrl, false));

        // Broken symlinks are detected as existing targets so they aren't silently overwritten.
        const QString brokenLinkPath = dir.filePath(QStringLiteral("dangling.txt"));
        QVERIFY(QFile::link(QStringLiteral("/nonexistent/omacalc-target"), brokenLinkPath));
        QVERIFY(calculator.exportTargetExists(QUrl::fromLocalFile(brokenLinkPath), false));

        // Empty history never reports a target to overwrite.
        Backend emptyCalculator;
        QVERIFY(!emptyCalculator.exportTargetExists(noExtUrl, true));

        // Plain local path URLs (empty scheme) are also accepted.
        const QString plainPath = dir.filePath(QStringLiteral("plain.txt"));
        QVERIFY(calculator.exportHistory(QUrl(plainPath)));
        QVERIFY(QFile::exists(plainPath));

        // Invalid, empty, non-local, and unwritable paths fail cleanly.
        QVERIFY(!calculator.exportHistory(QUrl()));
        QVERIFY(!calculator.exportHistory(QUrl(QStringLiteral("https://example.com/history.txt"))));
        const QString missingDirPath = dir.filePath(QStringLiteral("no-such-dir/history.txt"));
        QVERIFY(!calculator.exportHistory(QUrl::fromLocalFile(missingDirPath)));
        QVERIFY(!QFile::exists(missingDirPath));
    }

    void capsSessionHistorySize() {
        Backend calculator;
        for (int i = 1; i <= 505; ++i) {
            calculator.pressKey(QStringLiteral("clear"));
            const QString digits = QString::number(i);
            for (const QChar digit : digits)
                calculator.pressKey(QString(digit));
            calculator.pressKey(QStringLiteral("="));
        }

        const QStringList lines = calculator.formatHistoryText().split(QLatin1Char('\n'));
        QCOMPARE(lines.size(), 500);
        QCOMPARE(lines.first(), QStringLiteral("6 = 6"));
        QCOMPARE(lines.last(), QStringLiteral("505 = 505"));
    }

    void loadsMainQmlWithoutErrors() {
        const QByteArray originalPlatformTheme = qgetenv("QT_QPA_PLATFORMTHEME");
        struct PlatformThemeRestorer {
            QByteArray value;
            ~PlatformThemeRestorer() {
                if (value.isNull())
                    qunsetenv("QT_QPA_PLATFORMTHEME");
                else
                    qputenv("QT_QPA_PLATFORMTHEME", value);
            }
        } restorePlatformTheme{originalPlatformTheme};
        QVERIFY(qputenv("QT_QPA_PLATFORMTHEME", "generic"));

        QQuickStyle::setStyle(QStringLiteral("Material"));

        Backend calculator;
        QQmlEngine engine;
        QStringList warnings;
        QObject::connect(&engine, &QQmlEngine::warnings, this,
                         [&warnings](const QList<QQmlError> &errors) {
            for (const QQmlError &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty(QStringLiteral("backend"), &calculator);

        const QString mainQml = QFINDTESTDATA("../src/Main.qml");
        QVERIFY(!mainQml.isEmpty());

        QQmlComponent component(&engine, QUrl::fromLocalFile(mainQml));
        QVERIFY2(component.status() == QQmlComponent::Ready,
                 qPrintable(component.errorString()));

        std::unique_ptr<QObject> root(component.create());
        QVERIFY2(root != nullptr, qPrintable(component.errorString()));
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join(QLatin1Char('\n'))));
    }

private:
    QTemporaryDir m_settingsDirectory;
};

QTEST_MAIN(OmacalcTest)
#include "omacalc_tests.moc"
