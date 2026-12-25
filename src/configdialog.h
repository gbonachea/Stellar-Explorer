#pragma once
#include <QDialog>
#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QPushButton>
#include <QVariantMap>

// Equivalente a ConfigDialog en Python.
// Tres pestañas: General, Temas, Acerca de
class ConfigDialog : public QDialog
{
    Q_OBJECT
public:
    explicit ConfigDialog(QWidget *parent = nullptr);

    QPalette getDarkPalette()  const;
    QPalette getLightPalette() const;
    void applyTheme(const QString &theme);
    Q_INVOKABLE QVariantMap preferences() const;
    Q_INVOKABLE void savePreferences(const QVariantMap &values);
    Q_INVOKABLE void moveWindow();
    Q_INVOKABLE void cancel() { reject(); }

private slots:
    void chooseColor();
    void accept() override;

private:
    QColor m_selectedColor;
    // --- General ---
    QCheckBox   *m_showHidden;
    QCheckBox   *m_showThumbnails;
    QComboBox   *m_viewMode;
    QCheckBox   *m_autoExec;
    QLineEdit   *m_execExtensions;

    // --- Temas ---
    QComboBox   *m_fileIconTheme;
    QPushButton *m_accentColor;

};
