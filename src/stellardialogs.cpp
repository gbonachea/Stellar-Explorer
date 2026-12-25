#include "stellardialogs.h"
#include "utils.h"

#include <QApplication>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QIcon>
#include <QImage>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWindow>

namespace {

bool stellarTheme()
{
    return qApp->property("theme").toString() == "stellar";
}

QString dialogStyleSheet(const QColor &accent)
{
    const auto tone = [&accent](const char *color) {
        return accentedColor(QColor(color), accent).name();
    };

    return QStringLiteral(R"(
        QLabel { color: #f7f6ff; font-size: 14px; }
        QLabel#stellarDialogTitle { font-size: 21px; font-weight: bold; }
        QLabel#stellarDialogBadge { color: white; font-size: 24px; font-weight: bold; }
        QPushButton {
            color: #f7f6ff; background: %1;
            border: 1px solid %2; border-radius: 8px;
            padding: 7px 18px; min-width: 82px;
        }
        QPushButton:hover { background: %3; border-color: %4; }
        QPushButton:default {
            background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 %3, stop:1 %5);
            border-color: %4;
        }
        QPushButton:disabled { color: #aaa7c1; }
        QToolButton {
            background: transparent; border: 0; border-radius: 8px; padding: 4px;
        }
        QToolButton:hover { background: %3; }
        QLineEdit, QComboBox, QTextEdit {
            color: #f7f6ff; background: %6; border: 1px solid %2;
            border-radius: 8px; padding: 7px 10px;
        }
        QLineEdit:focus, QComboBox:focus, QTextEdit:focus { border-color: %4; }
        QListWidget, QListView, QTreeView, QTreeWidget, QTableWidget {
            color: #f7f6ff; background: %6; alternate-background-color: %1;
            border: 1px solid %2; border-radius: 9px; padding: 4px;
            selection-background-color: %3; selection-color: white;
        }
        QListWidget::item, QListView::item, QTreeView::item, QTreeWidget::item {
            min-height: 26px; border-radius: 5px; padding: 3px;
        }
        QListWidget::item:selected, QListView::item:selected,
        QTreeView::item:selected, QTreeWidget::item:selected {
            background: %3; color: white;
        }
        QHeaderView::section {
            color: #f7f6ff; background: %1; border: 0; padding: 5px;
        }
        QProgressBar {
            color: #f7f6ff; background: %1; border: 1px solid %2;
            border-radius: 7px; min-height: 15px; text-align: center;
        }
        QProgressBar::chunk {
            background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 %3, stop:1 %5);
            border-radius: 6px;
        }
        QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
        QScrollBar::handle:vertical {
            background: %2; border-radius: 5px; min-height: 24px;
        }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
        QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
        QScrollBar::handle:horizontal {
            background: %2; border-radius: 5px; min-width: 24px;
        }
        QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }
        QFileDialog { background: transparent; }
    )").arg(tone("#303171"), tone("#7168b7"), tone("#643adb"),
             tone("#b3a2ff"), tone("#8b4df0"), tone("#19285d"));
}

QString standardButtonText(QMessageBox::StandardButton button)
{
    switch (button) {
    case QMessageBox::Ok:     return QStringLiteral("Aceptar");
    case QMessageBox::Cancel: return QStringLiteral("Cancelar");
    case QMessageBox::Yes:    return QStringLiteral("Sí");
    case QMessageBox::No:     return QStringLiteral("No");
    case QMessageBox::Close:  return QStringLiteral("Cerrar");
    case QMessageBox::Save:   return QStringLiteral("Guardar");
    case QMessageBox::Discard:return QStringLiteral("Descartar");
    default:                  return QStringLiteral("Aceptar");
    }
}

bool rejectStandardButton(QMessageBox::StandardButton button)
{
    return button == QMessageBox::Cancel || button == QMessageBox::No
        || button == QMessageBox::Close || button == QMessageBox::Abort;
}

class StellarMessageDialog : public StellarDialog
{
public:
    StellarMessageDialog(QWidget *parent, QMessageBox::Icon icon, const QString &title,
                         const QString &text,
                         const QList<QPair<QMessageBox::StandardButton, QString>> &buttons,
                         QMessageBox::StandardButton defaultButton)
        : StellarDialog(parent, title)
    {
        auto *row = new QHBoxLayout;
        row->setContentsMargins(4, 6, 4, 4);
        row->setSpacing(15);

        auto *badge = new QLabel(this);
        badge->setObjectName("stellarDialogBadge");
        badge->setAlignment(Qt::AlignCenter);
        badge->setFixedSize(44, 44);
        QString symbol = "i";
        QString color = "#643adb";
        if (icon == QMessageBox::Warning) {
            symbol = "!";
            color = "#c98c2b";
        } else if (icon == QMessageBox::Critical) {
            symbol = "×";
            color = "#c2455c";
        } else if (icon == QMessageBox::Question) {
            symbol = "?";
            color = "#643adb";
        }
        badge->setStyleSheet(QStringLiteral(
            "background: %1; border-radius: 22px;").arg(
                accentedColor(QColor(color), accentColor()).name()));
        badge->setText(symbol);
        row->addWidget(badge, 0, Qt::AlignTop);

        auto *body = new QLabel(text, this);
        body->setTextFormat(Qt::AutoText);
        body->setWordWrap(true);
        body->setTextInteractionFlags(Qt::TextSelectableByMouse);
        body->setMinimumWidth(350);
        body->setMaximumWidth(520);
        row->addWidget(body, 1);
        contentLayout()->addLayout(row);

        auto *buttonRow = new QHBoxLayout;
        buttonRow->setContentsMargins(4, 2, 4, 0);
        buttonRow->setSpacing(8);
        buttonRow->addStretch(1);
        for (const auto &entry : buttons) {
            auto *button = new QPushButton(entry.second, this);
            button->setCursor(Qt::PointingHandCursor);
            button->setDefault(entry.first == defaultButton);
            const auto standard = entry.first;
            connect(button, &QPushButton::clicked, this, [this, standard] {
                m_result = standard;
                if (rejectStandardButton(standard)) reject();
                else accept();
            });
            buttonRow->addWidget(button);
        }
        contentLayout()->addLayout(buttonRow);

        adjustSize();
        resize(qBound(440, sizeHint().width(), 640), sizeHint().height());
    }

    QMessageBox::StandardButton resultButton() const { return m_result; }

private:
    QColor accentColor() const
    {
        return QColor(QSettings().value("accent_color", "#0078d7").toString());
    }

    QMessageBox::StandardButton m_result = QMessageBox::NoButton;
};

QMessageBox::StandardButton showMessageDialog(
    QWidget *parent, QMessageBox::Icon icon, const QString &title, const QString &text,
    const QList<QPair<QMessageBox::StandardButton, QString>> &buttons,
    QMessageBox::StandardButton defaultButton)
{
    StellarMessageDialog dialog(parent, icon, title, text, buttons, defaultButton);
    dialog.exec();
    return dialog.resultButton();
}

class StellarInputDialog : public StellarDialog
{
public:
    StellarInputDialog(QWidget *parent, const QString &title, const QString &label,
                       const QString &value, const QString &icon)
        : StellarDialog(parent, title, QStringLiteral(":/icons/line/") + icon + ".svg")
    {
        auto *caption = new QLabel(label, this);
        contentLayout()->addWidget(caption);

        m_edit = new QLineEdit(value, this);
        m_edit->selectAll();
        contentLayout()->addWidget(m_edit);

        auto *buttonRow = new QHBoxLayout;
        buttonRow->setSpacing(8);
        buttonRow->addStretch(1);
        auto *cancel = new QPushButton(QStringLiteral("Cancelar"), this);
        auto *accept = new QPushButton(QStringLiteral("Aceptar"), this);
        cancel->setCursor(Qt::PointingHandCursor);
        accept->setCursor(Qt::PointingHandCursor);
        accept->setDefault(true);
        connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
        connect(accept, &QPushButton::clicked, this, &QDialog::accept);
        connect(m_edit, &QLineEdit::returnPressed, this, &QDialog::accept);
        buttonRow->addWidget(cancel);
        buttonRow->addWidget(accept);
        contentLayout()->addLayout(buttonRow);

        resize(460, sizeHint().height());
        m_edit->setFocus();
    }

    QString text() const { return m_edit->text(); }

private:
    QLineEdit *m_edit;
};

class StellarOpenFileDialog : public StellarDialog
{
public:
    StellarOpenFileDialog(QWidget *parent, const QString &title, const QString &directory,
                          const QString &filter)
        : StellarDialog(parent, title, QStringLiteral(":/icons/line/document.svg"))
    {
        m_picker = new QFileDialog(this);
        m_picker->setOptions(QFileDialog::DontUseNativeDialog);
        m_picker->setWindowFlags(Qt::Widget);
        m_picker->setFileMode(QFileDialog::ExistingFile);
        m_picker->setAcceptMode(QFileDialog::AcceptOpen);
        m_picker->setNameFilter(filter);
        m_picker->setDirectory(directory);
        m_picker->setLabelText(QFileDialog::LookIn, QStringLiteral("Ubicación:"));
        m_picker->setLabelText(QFileDialog::FileName, QStringLiteral("Archivo:"));
        m_picker->setLabelText(QFileDialog::FileType, QStringLiteral("Tipo:"));
        m_picker->setLabelText(QFileDialog::Accept, QStringLiteral("Seleccionar"));
        m_picker->setLabelText(QFileDialog::Reject, QStringLiteral("Cancelar"));
        connect(m_picker, &QFileDialog::accepted, this, &QDialog::accept);
        connect(m_picker, &QFileDialog::rejected, this, &QDialog::reject);
        contentLayout()->addWidget(m_picker, 1);
        resize(780, 540);
    }

    QString selectedFile() const { return m_picker->selectedFiles().value(0); }

private:
    QFileDialog *m_picker;
};

}

StellarDialog::StellarDialog(QWidget *parent, const QString &title, const QString &icon)
    : QDialog(parent)
{
    setWindowTitle(title);
    m_stellar = stellarTheme();
    m_accent = QColor(QSettings().value("accent_color", "#0078d7").toString());
    if (!m_accent.isValid()) m_accent = QColor("#0078d7");

    m_root = new QVBoxLayout(this);
    m_content = new QVBoxLayout;

    if (!m_stellar) {
        m_root->setContentsMargins(16, 16, 16, 16);
        m_content->setSpacing(10);
        m_root->addLayout(m_content, 1);
        return;
    }

    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setStyleSheet(dialogStyleSheet(m_accent));
    m_background = tintedSvg(":/icons/stellar-background.svg", m_accent);

    m_root->setContentsMargins(13, 10, 13, 13);
    m_root->setSpacing(6);

    auto *titleBar = new QWidget(this);
    titleBar->installEventFilter(this);
    auto *titleLayout = new QHBoxLayout(titleBar);
    titleLayout->setContentsMargins(6, 2, 3, 4);
    titleLayout->setSpacing(12);

    auto *iconLabel = new QLabel(titleBar);
    iconLabel->setPixmap(QIcon(icon).pixmap(26));
    iconLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    titleLayout->addWidget(iconLabel);

    auto *heading = new QLabel(title, titleBar);
    heading->setObjectName("stellarDialogTitle");
    heading->setAttribute(Qt::WA_TransparentForMouseEvents);
    titleLayout->addWidget(heading, 1);

    auto *close = new QToolButton(titleBar);
    close->setIcon(QIcon(":/icons/line/close.svg"));
    close->setIconSize(QSize(17, 17));
    close->setToolTip(QStringLiteral("Cerrar"));
    close->setAccessibleName(QStringLiteral("Cerrar"));
    close->setCursor(Qt::PointingHandCursor);
    connect(close, &QToolButton::clicked, this, &QDialog::reject);
    titleLayout->addWidget(close);
    m_root->addWidget(titleBar);

    m_content->setContentsMargins(4, 4, 4, 2);
    m_content->setSpacing(10);
    m_root->addLayout(m_content, 1);
}

void StellarDialog::paintEvent(QPaintEvent *event)
{
    if (!m_stellar) {
        QDialog::paintEvent(event);
        return;
    }
    QPainter painter(this);
    paintStellarFrame(painter, rect(), m_background, m_accent, 18);
}

bool StellarDialog::eventFilter(QObject *object, QEvent *event)
{
    if (m_stellar && event->type() == QEvent::MouseButtonPress
        && static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton
        && object->parent() == this && windowHandle()) {
        return windowHandle()->startSystemMove();
    }
    return QDialog::eventFilter(object, event);
}

StellarProgressDialog::StellarProgressDialog(QWidget *parent, const QString &title,
                                             const QString &label, int minimum, int maximum)
    : StellarDialog(parent, title, QStringLiteral(":/icons/line/refresh.svg"))
{
    m_label = new QLabel(label, this);
    m_label->setWordWrap(true);
    contentLayout()->addWidget(m_label);

    m_bar = new QProgressBar(this);
    m_bar->setRange(minimum, maximum);
    m_bar->setValue(minimum);
    contentLayout()->addWidget(m_bar);

    auto *buttonRow = new QHBoxLayout;
    buttonRow->addStretch(1);
    auto *cancel = new QPushButton(QStringLiteral("Cancelar"), this);
    cancel->setCursor(Qt::PointingHandCursor);
    connect(cancel, &QPushButton::clicked, this, [this] {
        m_canceled = true;
        reject();
    });
    buttonRow->addWidget(cancel);
    contentLayout()->addLayout(buttonRow);

    resize(500, sizeHint().height());
}

void StellarProgressDialog::setValue(int value)
{
    m_bar->setValue(value);
    if (m_autoClose && value >= m_bar->maximum())
        accept();
}

void StellarProgressDialog::setLabelText(const QString &text)
{
    m_label->setText(text);
}

namespace StellarDialogs {

void information(QWidget *parent, const QString &title, const QString &text)
{
    if (!stellarTheme()) {
        QMessageBox::information(parent, title, text);
        return;
    }
    showMessageDialog(parent, QMessageBox::Information, title, text,
        {{QMessageBox::Ok, standardButtonText(QMessageBox::Ok)}}, QMessageBox::Ok);
}

void warning(QWidget *parent, const QString &title, const QString &text)
{
    if (!stellarTheme()) {
        QMessageBox::warning(parent, title, text);
        return;
    }
    showMessageDialog(parent, QMessageBox::Warning, title, text,
        {{QMessageBox::Ok, standardButtonText(QMessageBox::Ok)}}, QMessageBox::Ok);
}

void critical(QWidget *parent, const QString &title, const QString &text)
{
    if (!stellarTheme()) {
        QMessageBox::critical(parent, title, text);
        return;
    }
    showMessageDialog(parent, QMessageBox::Critical, title, text,
        {{QMessageBox::Ok, standardButtonText(QMessageBox::Ok)}}, QMessageBox::Ok);
}

bool confirm(QWidget *parent, const QString &title, const QString &text,
             const QString &acceptText, const QString &rejectText, bool destructive)
{
    if (!stellarTheme())
        return QMessageBox::question(parent, title, text,
            QMessageBox::Yes | QMessageBox::No,
            destructive ? QMessageBox::No : QMessageBox::Yes) == QMessageBox::Yes;

    const auto answer = showMessageDialog(parent,
        destructive ? QMessageBox::Warning : QMessageBox::Question,
        title, text,
        {{QMessageBox::Yes, acceptText}, {QMessageBox::No, rejectText}},
        destructive ? QMessageBox::No : QMessageBox::Yes);
    return answer == QMessageBox::Yes;
}

QString getText(QWidget *parent, const QString &title, const QString &label,
                const QString &value, const QString &icon)
{
    if (!stellarTheme()) {
        bool ok = false;
        const QString text = QInputDialog::getText(parent, title, label,
            QLineEdit::Normal, value, &ok);
        return ok ? text : QString();
    }

    StellarInputDialog dialog(parent, title, label, value, icon);
    return dialog.exec() == QDialog::Accepted ? dialog.text() : QString();
}

QString getOpenFileName(QWidget *parent, const QString &title, const QString &directory,
                        const QString &filter)
{
    if (!stellarTheme())
        return QFileDialog::getOpenFileName(parent, title, directory, filter);

    StellarOpenFileDialog dialog(parent, title, directory, filter);
    return dialog.exec() == QDialog::Accepted ? dialog.selectedFile() : QString();
}

}
