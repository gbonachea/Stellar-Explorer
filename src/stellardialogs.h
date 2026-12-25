#pragma once

#include <QDialog>
#include <QString>

class QLabel;
class QLineEdit;
class QProgressBar;
class QVBoxLayout;

// Ventana base con el mismo marco, fondo y controles que Stellar Explorer.
class StellarDialog : public QDialog
{
    Q_OBJECT
public:
    explicit StellarDialog(QWidget *parent, const QString &title,
                           const QString &icon = QStringLiteral(":/icons/stellar-folder.svg"));

    QVBoxLayout *contentLayout() const { return m_content; }
    bool usesStellarStyle() const { return m_stellar; }

protected:
    void paintEvent(QPaintEvent *event) override;
    bool eventFilter(QObject *object, QEvent *event) override;

private:
    bool m_stellar = false;
    QColor m_accent;
    QImage m_background;
    QVBoxLayout *m_root = nullptr;
    QVBoxLayout *m_content = nullptr;
};

class StellarProgressDialog : public StellarDialog
{
    Q_OBJECT
public:
    StellarProgressDialog(QWidget *parent, const QString &title, const QString &label,
                          int minimum, int maximum);

    void setValue(int value);
    void setLabelText(const QString &text);
    void setAutoClose(bool enabled) { m_autoClose = enabled; }
    bool wasCanceled() const { return m_canceled; }

private:
    QLabel *m_label;
    QProgressBar *m_bar;
    bool m_autoClose = true;
    bool m_canceled = false;
};

namespace StellarDialogs {

void information(QWidget *parent, const QString &title, const QString &text);
void warning(QWidget *parent, const QString &title, const QString &text);
void critical(QWidget *parent, const QString &title, const QString &text);

bool confirm(QWidget *parent, const QString &title, const QString &text,
             const QString &acceptText = QStringLiteral("Aceptar"),
             const QString &rejectText = QStringLiteral("Cancelar"),
             bool destructive = false);

QString getText(QWidget *parent, const QString &title, const QString &label,
                const QString &value = QString(),
                const QString &icon = QStringLiteral("rename"));

QString getOpenFileName(QWidget *parent, const QString &title, const QString &directory,
                        const QString &filter = QStringLiteral("Todos los archivos (*)"));

}
