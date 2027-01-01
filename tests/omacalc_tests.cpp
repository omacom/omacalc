#include <QtTest>
#include <QClipboard>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRect>
#include <QSettings>
#include <QVariant>
#include <cmath>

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

    void undoesAndRedoesCalculationSteps() {
        Backend calculator;
        QSignalSpy spy(&calculator, &Backend::calculationChanged);

        // Fresh calculator starts with empty stacks; undo/redo are safe no-ops.
        QVERIFY(!calculator.canUndo());
        QVERIFY(!calculator.canRedo());
        calculator.undo();
        calculator.redo();
        QCOMPARE(spy.count(), 0);
        QCOMPARE(calculator.display(), QStringLiteral("0"));
        QCOMPARE(calculator.expression(), QString());

        press(calculator, "1 2 + 3 =");
        QCOMPARE(calculator.display(), QStringLiteral("15"));
        QCOMPARE(calculator.expression(), QStringLiteral("12 + 3"));
        QVERIFY(calculator.canUndo());
        QVERIFY(!calculator.canRedo());

        // Undo '=' restores the pre-evaluation expression and entry.
        calculator.undo();
        QCOMPARE(calculator.display(), QStringLiteral("3"));
        QCOMPARE(calculator.expression(), QStringLiteral("12 +"));
        QVERIFY(calculator.canUndo());
        QVERIFY(calculator.canRedo());

        // Undo '3' restores the pending operator with previous operand displayed.
        calculator.undo();
        QCOMPARE(calculator.display(), QStringLiteral("12"));
        QCOMPARE(calculator.expression(), QStringLiteral("12 +"));

        // Undo '+' restores the first operand before the operator.
        calculator.undo();
        QCOMPARE(calculator.display(), QStringLiteral("12"));
        QCOMPARE(calculator.expression(), QString());

        // Undo '2' and '1' return to fresh zero.
        calculator.undo();
        QCOMPARE(calculator.display(), QStringLiteral("1"));
        calculator.undo();
        QCOMPARE(calculator.display(), QStringLiteral("0"));
        QVERIFY(!calculator.canUndo());
        QVERIFY(calculator.canRedo());

        // Redo all the way back to the evaluated result.
        calculator.redo();
        QCOMPARE(calculator.display(), QStringLiteral("1"));
        calculator.redo();
        QCOMPARE(calculator.display(), QStringLiteral("12"));
        calculator.redo();
        QCOMPARE(calculator.expression(), QStringLiteral("12 +"));
        calculator.redo();
        QCOMPARE(calculator.display(), QStringLiteral("3"));
        calculator.redo();
        QCOMPARE(calculator.display(), QStringLiteral("15"));
        QCOMPARE(calculator.expression(), QStringLiteral("12 + 3"));
        QVERIFY(calculator.canUndo());
        QVERIFY(!calculator.canRedo());

        // Redo on empty redo stack is a no-op.
        const int signalsBefore = spy.count();
        calculator.redo();
        QCOMPARE(spy.count(), signalsBefore);
    }

    void undoesAccidentalClearAndError() {
        Backend calculator;
        press(calculator, "4 2 × 3 + 7");
        QCOMPARE(calculator.display(), QStringLiteral("7"));
        QCOMPARE(calculator.expression(), QStringLiteral("42 × 3 +"));

        press(calculator, "clear");
        QCOMPARE(calculator.display(), QStringLiteral("0"));
        QCOMPARE(calculator.expression(), QString());

        // Undo recovers the full pending expression and current entry.
        calculator.undo();
        QCOMPARE(calculator.display(), QStringLiteral("7"));
        QCOMPARE(calculator.expression(), QStringLiteral("42 × 3 +"));
        press(calculator, "=");
        QCOMPARE(calculator.display(), QStringLiteral("133"));

        // Undo recovers from an Error state back to the pre-equals entry.
        press(calculator, "clear 1 ÷ 0 =");
        QCOMPARE(calculator.display(), QStringLiteral("Error"));
        QCOMPARE(calculator.expression(), QStringLiteral("1 ÷ 0"));

        calculator.undo();
        QCOMPARE(calculator.display(), QStringLiteral("0"));
        QCOMPARE(calculator.expression(), QStringLiteral("1 ÷"));
        press(calculator, "backspace 2 =");
        QCOMPARE(calculator.display(), QStringLiteral("0.5"));
    }

    void undoesAndRedoesPaste() {
        Backend calculator;
        QClipboard *clipboard = QGuiApplication::clipboard();

        press(calculator, "1 0 +");
        clipboard->setText(QStringLiteral("42.5"));
        calculator.pasteNumber();
        QCOMPARE(calculator.display(), QStringLiteral("42.5"));
        QCOMPARE(calculator.expression(), QStringLiteral("10 +"));

        calculator.undo();
        QCOMPARE(calculator.display(), QStringLiteral("10"));
        QCOMPARE(calculator.expression(), QStringLiteral("10 +"));
        QVERIFY(calculator.canRedo());

        calculator.redo();
        QCOMPARE(calculator.display(), QStringLiteral("42.5"));
        QCOMPARE(calculator.expression(), QStringLiteral("10 +"));
    }

    void newInputClearsRedoAndNoOpsPreserveStacks() {
        Backend calculator;
        QClipboard *clipboard = QGuiApplication::clipboard();

        // No-ops at fresh zero do not populate undo.
        press(calculator, "clear = backspace unknown");
        clipboard->setText(QStringLiteral("not a number"));
        calculator.pasteNumber();
        QVERIFY(!calculator.canUndo());
        QVERIFY(!calculator.canRedo());

        press(calculator, "1 . 5 + 2 =");
        QCOMPARE(calculator.display(), QStringLiteral("3.5"));

        // Repeated '=' after evaluation is a no-op.
        press(calculator, "=");
        calculator.undo();
        QCOMPARE(calculator.display(), QStringLiteral("2"));
        QCOMPARE(calculator.expression(), QStringLiteral("1.5 +"));
        QVERIFY(calculator.canRedo());

        // No-ops after undo do not push snapshots or clear the redo stack.
        press(calculator, "unknown");
        clipboard->setText(QStringLiteral("garbage"));
        calculator.pasteNumber();
        QVERIFY(calculator.canRedo());

        // Duplicate decimal point is a no-op and preserves redo.
        press(calculator, "clear 1 . 5");
        calculator.undo();
        QCOMPARE(calculator.display(), QStringLiteral("1."));
        QVERIFY(calculator.canRedo());
        press(calculator, ".");
        QCOMPARE(calculator.display(), QStringLiteral("1."));
        QVERIFY(calculator.canRedo());

        // A real change after undo clears the redo stack.
        press(calculator, "9");
        QCOMPARE(calculator.display(), QStringLiteral("1.9"));
        QVERIFY(!calculator.canRedo());
        QVERIFY(calculator.canUndo());
    }

    void preservesFullPrecisionAcrossUndo() {
        Backend calculator;
        press(calculator, "1 ÷ 3 = × 3 =");
        QCOMPARE(calculator.display(), QStringLiteral("1"));

        // Undo back to the '1 ÷ 3 =' result and chain again.
        calculator.undo();
        calculator.undo();
        calculator.undo();
        QCOMPARE(calculator.expression(), QStringLiteral("1 ÷ 3"));
        press(calculator, "× 3 =");
        QCOMPARE(calculator.display(), QStringLiteral("1"));
    }

    void capsUndoHistoryDepth() {
        Backend calculator;
        for (int i = 0; i < 150; ++i) {
            press(calculator, "1 clear");
        }
        QVERIFY(calculator.canUndo());

        int steps = 0;
        while (calculator.canUndo()) {
            calculator.undo();
            ++steps;
        }
        QCOMPARE(steps, 100);
        QVERIFY(!calculator.canUndo());
        QVERIFY(calculator.canRedo());

        // Redoing all capped steps works cleanly back to the latest state.
        int redoSteps = 0;
        while (calculator.canRedo()) {
            calculator.redo();
            ++redoSteps;
        }
        QCOMPARE(redoSteps, 100);
        QCOMPARE(calculator.display(), QStringLiteral("0"));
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

private:
    QTemporaryDir m_settingsDirectory;
};

QTEST_MAIN(OmacalcTest)
#include "omacalc_tests.moc"
