#pragma once

#include <QFileSystemWatcher>
#include <QList>
#include <QLocale>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString expression READ expression NOTIFY calculationChanged)
    Q_PROPERTY(QString display READ display NOTIFY calculationChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY calculationChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY calculationChanged)
    Q_PROPERTY(QString decimalPoint READ decimalPoint CONSTANT)
    Q_PROPERTY(bool darkMode READ darkMode WRITE setDarkMode NOTIFY darkModeChanged)
    Q_PROPERTY(qreal textScale READ textScale WRITE setTextScale NOTIFY textScaleChanged)
    Q_PROPERTY(QString themeBackground READ themeBackground NOTIFY themeColorsChanged)
    Q_PROPERTY(QString themeForeground READ themeForeground NOTIFY themeColorsChanged)
    Q_PROPERTY(QString themeAccent READ themeAccent NOTIFY themeColorsChanged)
    Q_PROPERTY(QString themeSelection READ themeSelection NOTIFY themeColorsChanged)

public:
    explicit Backend(QObject *parent = nullptr, QLocale numberLocale = QLocale::system());

    QString expression() const;
    QString display() const;
    bool canUndo() const { return !m_undoStack.isEmpty(); }
    bool canRedo() const { return !m_redoStack.isEmpty(); }
    QString decimalPoint() const { return m_numberLocale.decimalPoint(); }

    bool darkMode() const { return m_darkMode; }
    void setDarkMode(bool darkMode);
    qreal textScale() const { return m_textScale; }
    void setTextScale(qreal textScale);
    QString themeBackground() const { return m_themeBackground; }
    QString themeForeground() const { return m_themeForeground; }
    QString themeAccent() const { return m_themeAccent; }
    QString themeSelection() const { return m_themeSelection; }

    static double evaluateTokens(const QStringList &tokens, bool *ok);
    static QString formatNumber(double value);
    QString displayNumber(const QString &number) const;

    Q_INVOKABLE void pressKey(const QString &key);
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void copyResult() const;
    Q_INVOKABLE void pasteNumber();
    // Launch size for the current text scale. Not a live binding: the window
    // reads it once, and a later scale change waits until the next launch.
    Q_INVOKABLE QVariantMap defaultWindowSize() const;

signals:
    void calculationChanged();
    void darkModeChanged();
    void textScaleChanged();
    void themeColorsChanged();

private:
    struct State {
        QStringList tokens;
        QString entry;
        QString result;
        double resultValue = 0;
        QString evaluatedExpression;
        bool justEvaluated = false;
        bool errored = false;

        bool operator==(const State &other) const {
            return tokens == other.tokens
                && entry == other.entry
                && result == other.result
                && resultValue == other.resultValue
                && evaluatedExpression == other.evaluatedExpression
                && justEvaluated == other.justEvaluated
                && errored == other.errored;
        }
        bool operator!=(const State &other) const { return !(*this == other); }
    };

    static constexpr int maxUndoDepth = 100;

    void pressDigit(const QString &digit);
    void pressDecimal();
    void pressOperator(const QString &pretty);
    void pressEquals();
    void pressPercent();
    void pressToggleSign();
    void pressBackspace();
    void pressClear();

    QString plainDisplay() const;
    QString currentValue() const;
    State captureState() const;
    void restoreState(const State &state);
    void pushUndo(const State &state);
    void commitChange(const State &previous);
    void beginEditingAfterResult();
    void clearEvaluation();
    QString prettyExpression(const QStringList &tokens) const;
    void loadOmarchyTheme();
    void watchOmarchyTheme();
    void discardSavedWindowGeometry();

    QLocale m_numberLocale;
    QStringList m_tokens;
    QString m_entry;
    QString m_result;
    double m_resultValue = 0;
    QString m_evaluatedExpression;
    bool m_justEvaluated = false;
    bool m_errored = false;
    QList<State> m_undoStack;
    QList<State> m_redoStack;

    bool m_darkMode = true;
    qreal m_textScale = 1.0;
    QString m_themeBackground;
    QString m_themeForeground;
    QString m_themeAccent;
    QString m_themeSelection;
    QFileSystemWatcher m_themeWatcher;
};
