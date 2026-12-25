#include "configdialog.h"
#include "quickexplorer.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTabWidget>
#include <QGroupBox>
#include <QLabel>
#include <QDialogButtonBox>
#include <QSettings>
#include <QColorDialog>
#include <QApplication>
#include <QFile>
#include <QDir>
#include <QCoreApplication>
#include <QQmlContext>
#include <QQuickWidget>
#include <QWindow>

static const QString APP_NAME = "Stellar Explorer";

ConfigDialog::ConfigDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle("Configuración");
    if (qApp->property("theme").toString() == "stellar") {
        setWindowFlag(Qt::FramelessWindowHint);
        setAttribute(Qt::WA_TranslucentBackground);
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        auto *view = new QQuickWidget(this);
        QSurfaceFormat format = view->format();
        format.setAlphaBufferSize(8);
        view->setFormat(format);
        view->setClearColor(Qt::transparent);
        view->setResizeMode(QQuickWidget::SizeRootObjectToView);
        ExplorerFrame::installThemeImages(view->engine());
        view->rootContext()->setContextProperty("settingsDialog", this);
        view->setSource(QUrl("qrc:/qml/Settings.qml"));
        if (view->status() == QQuickWidget::Ready) {
            layout->addWidget(view);
            resize(625, 525);
            view->setFocus();
            return;
        }
        delete view;
        delete layout;
        setWindowFlag(Qt::FramelessWindowHint, false);
        setAttribute(Qt::WA_TranslucentBackground, false);
    }
    setMinimumWidth(420);

    QVBoxLayout *layout = new QVBoxLayout(this);
    QTabWidget  *tabs   = new QTabWidget(this);
    layout->addWidget(tabs);

    const QVariantMap values = preferences();

    // ----------------------------------------------------------------
    // Pestaña General
    // ----------------------------------------------------------------
    QWidget     *generalTab    = new QWidget(this);
    QVBoxLayout *generalLayout = new QVBoxLayout(generalTab);

    // Grupo Visualización
    QGroupBox   *groupView   = new QGroupBox("Visualización", generalTab);
    QVBoxLayout *groupLayout = new QVBoxLayout(groupView);

    m_showHidden = new QCheckBox("Mostrar archivos ocultos", groupView);
    m_showHidden->setChecked(values.value("show_hidden").toBool());
    groupLayout->addWidget(m_showHidden);

    m_showThumbnails = new QCheckBox("Mostrar miniaturas de imágenes", groupView);
    m_showThumbnails->setChecked(values.value("show_thumbnails").toBool());
    groupLayout->addWidget(m_showThumbnails);

    QHBoxLayout *viewLayout = new QHBoxLayout();
    viewLayout->addWidget(new QLabel("Tipo de vista:", groupView));
    m_viewMode = new QComboBox(groupView);
    m_viewMode->addItems({"Lista", "Iconos", "Iconos grandes"});
    m_viewMode->setCurrentText(values.value("view_mode").toString());
    viewLayout->addWidget(m_viewMode);
    groupLayout->addLayout(viewLayout);

    groupView->setLayout(groupLayout);
    generalLayout->addWidget(groupView);

    // Grupo Permisos
    QGroupBox   *groupPerms  = new QGroupBox("Permisos", generalTab);
    QVBoxLayout *permsLayout = new QVBoxLayout(groupPerms);

    m_autoExec = new QCheckBox(
        "Dar permisos de ejecución automáticamente a scripts", groupPerms);
    m_autoExec->setToolTip("Aplicar chmod +x automáticamente a archivos .sh, .py, etc.");
    m_autoExec->setChecked(values.value("auto_exec").toBool());
    permsLayout->addWidget(m_autoExec);

    QHBoxLayout *execLayout = new QHBoxLayout();
    execLayout->addWidget(new QLabel("Extensiones ejecutables:", groupPerms));
    m_execExtensions = new QLineEdit(groupPerms);
    m_execExtensions->setPlaceholderText("sh py bash pl rb");
    m_execExtensions->setText(values.value("exec_extensions").toString());
    execLayout->addWidget(m_execExtensions);
    permsLayout->addLayout(execLayout);

    groupPerms->setLayout(permsLayout);
    generalLayout->addWidget(groupPerms);
    generalLayout->addStretch();

    tabs->addTab(generalTab, "General");

    // ----------------------------------------------------------------
    // Pestaña Temas
    // ----------------------------------------------------------------
    QWidget     *themesTab    = new QWidget(this);
    QVBoxLayout *themesLayout = new QVBoxLayout(themesTab);

    QGroupBox   *groupThemes       = new QGroupBox("Color de acento", themesTab);
    QVBoxLayout *themesGroupLayout = new QVBoxLayout(groupThemes);

    QHBoxLayout *colorLayout = new QHBoxLayout();
    colorLayout->addWidget(new QLabel("Elegir color:", groupThemes));
    m_accentColor = new QPushButton(groupThemes);
    m_accentColor->setFixedWidth(100);
    m_selectedColor = QColor(values.value("accent_color").toString());
    m_accentColor->setStyleSheet(QString("background-color: %1;").arg(m_selectedColor.name()));
    connect(m_accentColor, &QPushButton::clicked, this, &ConfigDialog::chooseColor);
    colorLayout->addWidget(m_accentColor);
    themesGroupLayout->addLayout(colorLayout);

    groupThemes->setLayout(themesGroupLayout);
    themesLayout->addWidget(groupThemes);

    auto *iconsGroup = new QGroupBox("Iconos de archivos y carpetas", themesTab);
    auto *iconsLayout = new QHBoxLayout(iconsGroup);
    m_fileIconTheme = new QComboBox(iconsGroup);
    m_fileIconTheme->addItem("Estelar", false);
    m_fileIconTheme->addItem("Del sistema", true);
    m_fileIconTheme->setCurrentIndex(m_fileIconTheme->findData(values.value("system_file_icons")));
    iconsLayout->addWidget(m_fileIconTheme);
    themesLayout->addWidget(iconsGroup);
    themesLayout->addStretch();

    tabs->addTab(themesTab, "Temas");

    // ----------------------------------------------------------------
    // Pestaña Acerca de
    // ----------------------------------------------------------------
    QWidget     *aboutTab    = new QWidget(this);
    QVBoxLayout *aboutLayout = new QVBoxLayout(aboutTab);

    QLabel *logoLabel = new QLabel(aboutTab);
    logoLabel->setPixmap(QIcon(":/icons/about.png").pixmap(64, 64));
    logoLabel->setAlignment(Qt::AlignCenter);
    aboutLayout->addWidget(logoLabel);

    QLabel *infoText = new QLabel(
        QString("<h2>%1</h2>"
                "<p>Gestor de archivos para Linux en C++ (Qt %2)</p>"
                "<p>Versión 2.0</p>"
                "<p>© 2026</p>"
                "<p><a href='https://github.com/gbonachea/Stellar-Explorer'>GitHub</a></p>")
        .arg(APP_NAME, QString::fromLatin1(QT_VERSION_STR)), aboutTab);
    infoText->setOpenExternalLinks(true);
    infoText->setAlignment(Qt::AlignCenter);
    aboutLayout->addWidget(infoText);
    aboutLayout->addStretch();

    tabs->addTab(aboutTab, "Acerca de...");

    // ----------------------------------------------------------------
    // Botones OK / Cancelar
    // ----------------------------------------------------------------
    QDialogButtonBox *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &ConfigDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}

void ConfigDialog::chooseColor()
{
    const QColor color = QColorDialog::getColor(m_selectedColor, this, "Elegir color de acento");
    if (color.isValid()) {
        m_selectedColor = color;
        m_accentColor->setStyleSheet(
            QString("background-color: %1;").arg(color.name()));
    }
}

void ConfigDialog::accept()
{
    savePreferences({
        {"show_hidden", m_showHidden->isChecked()},
        {"show_thumbnails", m_showThumbnails->isChecked()},
        {"view_mode", m_viewMode->currentText()},
        {"auto_exec", m_autoExec->isChecked()},
        {"exec_extensions", m_execExtensions->text()},
        {"accent_color", m_selectedColor.name()},
        {"system_file_icons", m_fileIconTheme->currentData()}
    });
}

QVariantMap ConfigDialog::preferences() const
{
    QSettings settings;
    return {
        {"show_hidden", settings.value("show_hidden", false).toBool()},
        {"show_thumbnails", settings.value("show_thumbnails", true).toBool()},
        {"view_mode", settings.value("view_mode", "Iconos grandes").toString()},
        {"auto_exec", settings.value("auto_exec", false).toBool()},
        {"exec_extensions", settings.value("exec_extensions", "sh py bash pl rb").toString()},
        {"accent_color", settings.value("accent_color", "#0078D7").toString()},
        {"system_file_icons", settings.value("system_file_icons",
            qApp->property("theme").toString() != "stellar").toBool()},
        {"qt_version", QString::fromLatin1(qVersion())}
    };
}

void ConfigDialog::savePreferences(const QVariantMap &values)
{
    QSettings settings;
    for (const auto &key : {"show_hidden", "show_thumbnails", "view_mode",
                           "auto_exec", "exec_extensions", "accent_color", "system_file_icons"}) {
        if (values.contains(key))
            settings.setValue(key, values.value(key));
    }
    QDialog::accept();
}

void ConfigDialog::moveWindow()
{
    if (windowHandle()) windowHandle()->startSystemMove();
}

void ConfigDialog::applyTheme(const QString &theme)
{
    QApplication *app = qobject_cast<QApplication*>(QCoreApplication::instance());
    if (!app) return;

    // Cargar themes.css
    QString cssFile = QDir(QCoreApplication::applicationDirPath()).filePath("themes.css");
    if (theme == "Estelar") cssFile = ":/stellar.qss";
    else if (!QFile::exists(cssFile)) cssFile = ":/themes.css";
    QString css;
    QFile f(cssFile);
    if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        css = QString::fromUtf8(f.readAll());
        f.close();
    }

    auto isDarkSystem = [&]() -> bool {
        return QApplication::palette().window().color().lightness() < 128;
    };

    if (theme == "Estelar" || theme == "Oscuro" || (theme == "Sistema" && isDarkSystem())) {
        app->setProperty("theme", theme == "Estelar" ? "stellar" : "dark");
        app->setStyleSheet(css);
        app->setPalette(getDarkPalette());
    } else {
        app->setProperty("theme", "light");
        app->setStyleSheet(css);
        app->setPalette(getLightPalette());
    }
    app->processEvents();
}

QPalette ConfigDialog::getDarkPalette() const
{
    QPalette p;
    p.setColor(QPalette::Window,          QColor(53, 53, 53));
    p.setColor(QPalette::WindowText,      QColor(255, 255, 255));
    p.setColor(QPalette::Base,            QColor(42, 42, 42));
    p.setColor(QPalette::AlternateBase,   QColor(66, 66, 66));
    p.setColor(QPalette::ToolTipBase,     QColor(63, 63, 63));
    p.setColor(QPalette::ToolTipText,     QColor(255, 255, 255));
    p.setColor(QPalette::Text,            QColor(255, 255, 255));
    p.setColor(QPalette::Button,          QColor(53, 53, 53));
    p.setColor(QPalette::ButtonText,      QColor(255, 255, 255));
    p.setColor(QPalette::Link,            QColor(42, 130, 218));
    p.setColor(QPalette::Highlight,       QColor(42, 130, 218));
    p.setColor(QPalette::HighlightedText, QColor(255, 255, 255));
    return p;
}

QPalette ConfigDialog::getLightPalette() const
{
    QPalette p;
    p.setColor(QPalette::Window,          QColor(240, 240, 240));
    p.setColor(QPalette::WindowText,      QColor(0, 0, 0));
    p.setColor(QPalette::Base,            QColor(255, 255, 255));
    p.setColor(QPalette::AlternateBase,   QColor(245, 245, 245));
    p.setColor(QPalette::ToolTipBase,     QColor(240, 240, 240));
    p.setColor(QPalette::ToolTipText,     QColor(0, 0, 0));
    p.setColor(QPalette::Text,            QColor(0, 0, 0));
    p.setColor(QPalette::Button,          QColor(240, 240, 240));
    p.setColor(QPalette::ButtonText,      QColor(0, 0, 0));
    p.setColor(QPalette::Link,            QColor(0, 120, 215));
    p.setColor(QPalette::Highlight,       QColor(0, 120, 215));
    p.setColor(QPalette::HighlightedText, QColor(255, 255, 255));
    return p;
}
