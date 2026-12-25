#include "destinationdialog.h"
#include "utils.h"

#include <QApplication>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QSettings>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWindow>

namespace {

class DestinationDialog : public QDialog
{
public:
    DestinationDialog(QWidget *parent, const QString &directory)
        : QDialog(parent, Qt::Dialog | Qt::FramelessWindowHint),
          m_accent(QSettings().value("accent_color", "#0078d7").toString()),
          m_background(tintedSvg(":/icons/stellar-background.svg", m_accent))
    {
        setWindowTitle("Mover a...");
        setAttribute(Qt::WA_TranslucentBackground);
        resize(720, 485);

        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(13, 10, 13, 13);
        layout->setSpacing(5);
        m_titleBar = new QWidget(this);
        m_titleBar->installEventFilter(this);
        auto *titleLayout = new QHBoxLayout(m_titleBar);
        titleLayout->setContentsMargins(6, 2, 3, 4);
        titleLayout->setSpacing(12);

        auto *icon = new QLabel(m_titleBar);
        icon->setPixmap(QIcon(":/icons/line/folder.svg").pixmap(26));
        icon->setAttribute(Qt::WA_TransparentForMouseEvents);
        titleLayout->addWidget(icon);

        auto *heading = new QWidget(m_titleBar);
        heading->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto *headingLayout = new QVBoxLayout(heading);
        headingLayout->setContentsMargins(0, 0, 0, 0);
        headingLayout->setSpacing(1);
        auto *title = new QLabel("Mover a...", heading);
        title->setObjectName("moveTitle");
        headingLayout->addWidget(title);
        auto *subtitle = new QLabel("Selecciona la carpeta de destino", heading);
        subtitle->setObjectName("moveSubtitle");
        headingLayout->addWidget(subtitle);
        titleLayout->addWidget(heading, 1);

        auto *close = new QToolButton(m_titleBar);
        close->setIcon(QIcon(":/icons/line/close.svg"));
        close->setToolTip("Cerrar");
        close->setAccessibleName("Cerrar");
        connect(close, &QToolButton::clicked, this, &QDialog::reject);
        titleLayout->addWidget(close);
        layout->addWidget(m_titleBar);

        m_picker = new QFileDialog(this);
        m_picker->setOptions(QFileDialog::DontUseNativeDialog | QFileDialog::ShowDirsOnly);
        m_picker->setWindowFlags(Qt::Widget);
        m_picker->setFileMode(QFileDialog::Directory);
        m_picker->setAcceptMode(QFileDialog::AcceptOpen);
        m_picker->setViewMode(QFileDialog::List);
        m_picker->setDirectory(directory);
        m_picker->setLabelText(QFileDialog::LookIn, "Ubicación:");
        m_picker->setLabelText(QFileDialog::FileName, "Carpeta:");
        m_picker->setLabelText(QFileDialog::FileType, "Tipo:");
        m_picker->setLabelText(QFileDialog::Accept, "Mover aquí");
        m_picker->setLabelText(QFileDialog::Reject, "Cancelar");
        if (auto *buttons = m_picker->findChild<QDialogButtonBox *>()) {
            for (auto *button : buttons->buttons()) {
                if (buttons->buttonRole(button) == QDialogButtonBox::AcceptRole)
                    button->setProperty("moveAccept", true);
            }
        }
        connect(m_picker, &QFileDialog::accepted, this, &QDialog::accept);
        connect(m_picker, &QFileDialog::rejected, this, &QDialog::reject);
        layout->addWidget(m_picker, 1);

        const auto tone = [this](const char *color) {
            return accentedColor(QColor(color), m_accent).name();
        };
        setStyleSheet(QStringLiteral(R"(
            QFileDialog { background: transparent; }
            QLabel { color: #f7f6ff; }
            QLabel#moveTitle { font-size: 22px; font-weight: bold; }
            QLabel#moveSubtitle { color: #cfcaed; font-size: 13px; }
            QListView, QTreeView {
                color: #f7f6ff; background: %2; alternate-background-color: %1;
                border: 1px solid %3; border-radius: 10px; padding: 4px;
                selection-background-color: %4; selection-color: white;
            }
            QListView::item, QTreeView::item { min-height: 26px; border-radius: 5px; }
            QListView::item:selected, QTreeView::item:selected { background: %4; color: white; }
            QHeaderView::section {
                color: #f7f6ff; background: %1; border: 0; padding: 5px;
            }
            QLineEdit, QComboBox, QPushButton, QToolButton {
                color: #f7f6ff; background: %1; border: 1px solid %3;
                border-radius: 8px; padding: 6px;
            }
            QComboBox { padding-right: 20px; }
            QPushButton { min-width: 88px; }
            QPushButton[moveAccept="true"], QPushButton:default, QPushButton:hover,
            QToolButton:hover { background: %4; }
            QPushButton:disabled, QToolButton:disabled { color: #a9a6be; }
            QLineEdit:focus, QComboBox:focus, QPushButton:focus { border-color: %5; }
        )").arg(tone("#303171"), tone("#19285d"), tone("#7168b7"),
                 tone("#643adb"), tone("#b3a2ff")));
    }

    QString selectedDirectory() const { return m_picker->selectedFiles().value(0); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        paintStellarFrame(painter, rect(), m_background, m_accent, 19);
    }

    bool eventFilter(QObject *object, QEvent *event) override
    {
        if (object == m_titleBar && event->type() == QEvent::MouseButtonPress
            && static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton && windowHandle()) {
            return windowHandle()->startSystemMove();
        }
        return QDialog::eventFilter(object, event);
    }

private:
    const QColor m_accent;
    const QImage m_background;
    QWidget *m_titleBar;
    QFileDialog *m_picker;
};

}

QString selectMoveDestination(QWidget *parent, const QString &directory)
{
    if (qApp->property("theme").toString() != "stellar") {
        return QFileDialog::getExistingDirectory(parent, "Seleccionar carpeta destino", directory);
    }
    DestinationDialog dialog(parent, directory);
    return dialog.exec() == QDialog::Accepted ? dialog.selectedDirectory() : QString();
}
