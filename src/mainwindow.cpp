#include "mainwindow.h"
#include "configdialog.h"
#include "utils.h"

#include <QStyle>

#include <QToolBar>
#include <QLabel>
#include <QToolButton>
#include <QVBoxLayout>
#include <QMouseEvent>
#include <QWindow>
#include <QTabBar>
#include <QSizeGrip>
#include <QStandardPaths>
#include <QStatusBar>
#include <QShortcut>
#include <QKeySequence>
#include <QSettings>
#include <QDir>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QApplication>
#include <QWidget>
#include <QHBoxLayout>

namespace {

QIcon tabIcon(const QString &path)
{
    if (path == QStandardPaths::writableLocation(QStandardPaths::DownloadLocation))
        return QIcon(":/icons/line/download.svg");
    if (path == QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
        return QIcon(":/icons/line/document.svg");
    return QIcon(":/icons/stellar-folder.svg");
}

}

MainWindow::MainWindow(const QString &startPath, QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle("Stellar Explorer");
    setWindowIcon(QIcon(":/icons/StellarExplorer.png"));
    const bool stellar = qApp->property("theme").toString() == "stellar";
    if (stellar)
        setWindowFlag(Qt::FramelessWindowHint);

    // Restaurar geometría
    QSettings settings;
    QByteArray geometry = settings.value("window_geometry").toByteArray();
    if (!geometry.isEmpty())
        restoreGeometry(geometry);
    else
        resize(1100, 700);

    // Pestañas
    m_tabs = new QTabWidget(this);
    m_tabs->setTabsClosable(true);
    connect(m_tabs, &QTabWidget::tabCloseRequested, this, &MainWindow::closeTab);
    setCentralWidget(m_tabs);

    // Barra de herramientas
    auto *brand = new QWidget(m_tabs);
    brand->setObjectName("brand");
    auto *brandLayout = new QHBoxLayout(brand);
    brandLayout->setContentsMargins(24, 0, 28, 0);
    auto *badge = new QLabel(brand);
    badge->setPixmap(QIcon(":/icons/stellar-folder.svg").pixmap(36));
    brandLayout->addWidget(badge);
    auto *title = new QLabel("Stellar Explorer", brand);
    brandLayout->addWidget(title);
    if (stellar) {
        brand->installEventFilter(this);
        m_tabs->installEventFilter(this);
        m_tabs->tabBar()->installEventFilter(this);
        m_tabs->setIconSize(QSize(27, 27));
        brand->setCursor(Qt::OpenHandCursor);
        title->setAttribute(Qt::WA_TransparentForMouseEvents);
        badge->setAttribute(Qt::WA_TransparentForMouseEvents);
        brand->setFixedHeight(54);
        auto *controls = new QWidget(m_tabs);
        auto *controlsLayout = new QHBoxLayout(controls);
        controlsLayout->setContentsMargins(6, 0, 12, 0);
        auto addControl = [controls, controlsLayout](const QString &text, const QString &label) {
            auto *button = new QToolButton(controls);
            button->setText(text);
            button->setToolTip(label);
            button->setAccessibleName(label);
            button->setProperty("windowControl", true);
            controlsLayout->addWidget(button);
            return button;
        };
        connect(addControl("−", "Minimizar"), &QToolButton::clicked, this, &MainWindow::showMinimized);
        connect(addControl("□", "Maximizar o restaurar"), &QToolButton::clicked, this, [this] {
            isMaximized() ? showNormal() : showMaximized();
        });
        connect(addControl("×", "Cerrar"), &QToolButton::clicked, this, &MainWindow::close);
        m_tabs->setCornerWidget(controls);
    }
    m_tabs->setCornerWidget(brand, Qt::TopLeftCorner);
    auto *plus = new QToolButton(m_tabs);
    plus->setText("+");
    plus->setObjectName("newTabButton");
    plus->setToolTip("Nueva pestaña");
    connect(plus, &QToolButton::clicked, this, &MainWindow::newTabHere);
    if (stellar) {
        auto positionPlus = [this, plus] {
            auto *bar = m_tabs->tabBar();
            plus->move(bar->geometry().right() + 6, 7);
            plus->setVisible(plus->geometry().right() < m_tabs->cornerWidget()->geometry().left());
            plus->raise();
        };
        connect(m_tabs->tabBar(), &QTabBar::currentChanged, this, positionPlus);
        QMetaObject::invokeMethod(this, [this, positionPlus] {
            if (windowHandle())
                connect(windowHandle(), &QWindow::widthChanged, this, positionPlus, Qt::QueuedConnection);
            positionPlus();
        }, Qt::QueuedConnection);
    } else {
        m_tabs->setCornerWidget(plus);
    }
    QToolBar *tb = new QToolBar(this);
    connect(m_tabs, &QTabWidget::currentChanged, this, [this, tb] {
        if (auto *tab = currentTab()) {
            static_cast<QVBoxLayout *>(tab->layout())->insertWidget(0, tb);
            tb->show();
            m_address->setText(tab->currentPath());
        }
    });
    tb->setIconSize(QSize(20, 20));

    m_actBack    = tb->addAction((stellar ? QIcon(":/icons/line/back.svg") : iconWithFallback(":/icons/atras.png",        "go-previous",        QStyle::SP_ArrowBack)),     "Atrás");
    m_actForward = tb->addAction((stellar ? QIcon(":/icons/line/forward.svg") : iconWithFallback(":/icons/adelante.png",     "go-next",            QStyle::SP_ArrowForward)),  "Adelante");
    m_actUp      = tb->addAction((stellar ? QIcon(":/icons/line/up.svg") : iconWithFallback(":/icons/arriba.png",       "go-up",              QStyle::SP_ArrowUp)),       "Arriba");
    tb->addSeparator();

    // Barra de dirección
    m_address = new QLineEdit(this);
    m_address->setPlaceholderText("Ruta… Enter para ir");
    connect(m_address, &QLineEdit::returnPressed, this, &MainWindow::goAddress);
    QWidget *addrw = new QWidget(this);
    QHBoxLayout *addrLayout = new QHBoxLayout(addrw);
    addrLayout->setContentsMargins(0, 0, 0, 0);
    addrLayout->addWidget(m_address);
    tb->addWidget(addrw);
    tb->addSeparator();

    m_actNewTab    = tb->addAction((stellar ? QIcon(":/icons/line/plus.svg") : iconWithFallback(":/icons/new_tab.png",    "tab-new",            QStyle::SP_FileIcon)),            "Nueva pestaña");
    m_actNewFolder = tb->addAction((stellar ? QIcon(":/icons/line/folder.svg") : iconWithFallback(":/icons/new_folde.png",  "folder-new",         QStyle::SP_FileDialogNewFolder)), "Carpeta nueva");
    m_actRename    = tb->addAction((stellar ? QIcon(":/icons/line/rename.svg") : iconWithFallback(":/icons/escribir.png",   "document-rename",    QStyle::SP_FileIcon)),            "Renombrar");
    m_actDelete    = tb->addAction((stellar ? QIcon(":/icons/line/delete.svg") : iconWithFallback(":/icons/delete.png",     "edit-delete",        QStyle::SP_TrashIcon)),           "Eliminar");
    tb->addSeparator();
    m_actCopy      = tb->addAction((stellar ? QIcon(":/icons/line/document.svg") : iconWithFallback(":/icons/copiar.png",     "edit-copy",          QStyle::SP_FileIcon)),            "Copiar");
    m_actCut       = tb->addAction((stellar ? QIcon(":/icons/line/cut.svg") : iconWithFallback(":/icons/cortar.png",     "edit-cut",           QStyle::SP_FileIcon)),            "Cortar");
    m_actPaste     = tb->addAction((stellar ? QIcon(":/icons/line/paste.svg") : iconWithFallback(":/icons/pegar.png",      "edit-paste",         QStyle::SP_FileIcon)),            "Pegar");
    tb->addSeparator();
    m_actRefresh   = tb->addAction((stellar ? QIcon(":/icons/line/refresh.svg") : iconWithFallback(":/icons/refrescar.png",  "view-refresh",       QStyle::SP_BrowserReload)),       "Refrescar");
    m_actConfig    = tb->addAction((stellar ? QIcon(":/icons/line/gear.svg") : iconWithFallback(":/icons/configuracion.png","preferences-system",QStyle::SP_FileDialogDetailedView)), "Configuración");
    m_actConfig->setStatusTip("Abrir configuración");

    // Atajos de teclado
    new QShortcut(QKeySequence("Ctrl+T"), this, SLOT(newTabHere()));
    new QShortcut(QKeySequence("Ctrl+W"), this, [this](){ closeTab(m_tabs->currentIndex()); });
    new QShortcut(QKeySequence("Ctrl+C"), this, SLOT(onCopy()));
    new QShortcut(QKeySequence("Ctrl+X"), this, SLOT(onCut()));
    new QShortcut(QKeySequence("Ctrl+V"), this, SLOT(onPaste()));
    new QShortcut(QKeySequence("F5"),     this, SLOT(onRefresh()));
    new QShortcut(QKeySequence("Alt+Left"),  this, SLOT(onBack()));
    new QShortcut(QKeySequence("Alt+Right"), this, SLOT(onForward()));
    new QShortcut(QKeySequence("Alt+Up"),    this, SLOT(onUp()));
    new QShortcut(QKeySequence("Ctrl+Q"),    this, SLOT(close()));
    new QShortcut(QKeySequence("Ctrl+L"),    this, [this] {
        m_address->setFocus();
        m_address->selectAll();
    });

    // Atajos que no deben interferir mientras se escribe en la barra de dirección.
    QList<QShortcut *> fileShortcuts;
    auto addFileShortcut = [this, &fileShortcuts](const QString &sequence, auto action) {
        auto *shortcut = new QShortcut(QKeySequence(sequence), this);
        connect(shortcut, &QShortcut::activated, this, action);
        fileShortcuts.append(shortcut);
    };
    addFileShortcut("Ctrl+A",       [this] { if (auto *t = currentTab()) t->selectAll(); });
    addFileShortcut("Delete",       [this] { if (auto *t = currentTab()) t->deleteSelected(); });
    addFileShortcut("Shift+Delete", [this] { if (auto *t = currentTab()) t->deleteSelectedPermanently(); });
    addFileShortcut("Backspace",    [this] { onUp(); });
    addFileShortcut("Return",       [this] { if (auto *t = currentTab()) t->openSelected(); });
    addFileShortcut("Enter",        [this] { if (auto *t = currentTab()) t->openSelected(); });
    addFileShortcut("F2",           [this] { onRename(); });
    addFileShortcut("Ctrl+Shift+N", [this] { onNewFolder(); });
    addFileShortcut("Ctrl+H",       [this] {
        QSettings settings;
        const bool hidden = !settings.value("show_hidden", false).toBool();
        settings.setValue("show_hidden", hidden);
        for (int i = 0; i < m_tabs->count(); ++i) {
            if (auto *tab = qobject_cast<FileTab *>(m_tabs->widget(i)))
                tab->applySettings();
        }
        statusBar()->showMessage(hidden ? "Mostrando archivos ocultos"
                                        : "Ocultando archivos ocultos");
    });
    auto syncFileShortcuts = [fileShortcuts](QWidget *, QWidget *now) {
        const bool editing = qobject_cast<QLineEdit *>(now) != nullptr;
        for (auto *shortcut : fileShortcuts)
            shortcut->setEnabled(!editing);
    };
    connect(qApp, &QApplication::focusChanged, this, syncFileShortcuts);

    statusBar();
    if (stellar) {
        statusBar()->setSizeGripEnabled(false);
        auto *grip = new QSizeGrip(this);
        m_tabs->tabBar()->setExpanding(false);
        auto repositionGrip = [this, grip] {
            grip->move(width() - grip->width(), height() - grip->height());
            grip->raise();
        };
        QMetaObject::invokeMethod(this, [this, repositionGrip] {
            if (windowHandle()) {
                connect(windowHandle(), &QWindow::widthChanged, this, repositionGrip, Qt::QueuedConnection);
                connect(windowHandle(), &QWindow::heightChanged, this, repositionGrip, Qt::QueuedConnection);
            }
            repositionGrip();
        }, Qt::QueuedConnection);
    }

    // Conexiones barra de herramientas
    connect(m_actNewTab,    &QAction::triggered, this, &MainWindow::newTabHere);
    connect(m_actNewFolder, &QAction::triggered, this, &MainWindow::onNewFolder);
    connect(m_actRename,    &QAction::triggered, this, &MainWindow::onRename);
    connect(m_actDelete,    &QAction::triggered, this, &MainWindow::onDelete);
    connect(m_actCopy,      &QAction::triggered, this, &MainWindow::onCopy);
    connect(m_actCut,       &QAction::triggered, this, &MainWindow::onCut);
    connect(m_actPaste,     &QAction::triggered, this, &MainWindow::onPaste);
    connect(m_actRefresh,   &QAction::triggered, this, &MainWindow::onRefresh);
    connect(m_actUp,        &QAction::triggered, this, &MainWindow::onUp);
    connect(m_actBack,      &QAction::triggered, this, &MainWindow::onBack);
    connect(m_actForward,   &QAction::triggered, this, &MainWindow::onForward);
    connect(m_actConfig,    &QAction::triggered, this, &MainWindow::showConfig);

    // Pestaña inicial con la ruta recibida o home
    QString path = startPath.isEmpty() ? QDir::homePath() : startPath;
    newTab(path);

    connect(m_tabs, &QTabWidget::currentChanged,
            this, &MainWindow::updateNavigationButtons);
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    const auto type = event->type();
    if (type != QEvent::MouseButtonPress && type != QEvent::MouseButtonDblClick
        && type != QEvent::MouseMove && type != QEvent::MouseButtonRelease)
        return QMainWindow::eventFilter(watched, event);

    auto *mouse = static_cast<QMouseEvent *>(event);
    const QPoint global = mouse->globalPosition().toPoint();
    if (m_draggingWindow && type == QEvent::MouseMove && mouse->buttons().testFlag(Qt::LeftButton)) {
        move(global - m_dragOffset);
        return true;
    }
    if (type == QEvent::MouseButtonRelease && mouse->button() == Qt::LeftButton)
        m_draggingWindow = false;

    auto *bar = m_tabs->tabBar();
    const bool titleArea = watched->objectName() == "brand"
        || (watched == m_tabs && mouse->position().y() <= bar->geometry().bottom())
        || (watched == bar && bar->tabAt(mouse->position().toPoint()) < 0);
    if (!titleArea || mouse->button() != Qt::LeftButton)
        return QMainWindow::eventFilter(watched, event);

    if (type == QEvent::MouseButtonDblClick) {
        isMaximized() ? showNormal() : showMaximized();
        return true;
    }
    if (type == QEvent::MouseButtonPress) {
        if (windowHandle() && windowHandle()->startSystemMove())
            return true;
        if (!isMaximized()) {
            m_dragOffset = global - frameGeometry().topLeft();
            m_draggingWindow = true;
            return true;
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

// -----------------------------------------------------------------------
FileTab *MainWindow::currentTab() const
{
    return qobject_cast<FileTab*>(m_tabs->currentWidget());
}

// -----------------------------------------------------------------------
// Pestañas
// -----------------------------------------------------------------------
void MainWindow::newTab(const QString &path)
{
    QString p = path.isEmpty() ? QDir::homePath() : path;
    FileTab *tab = new FileTab(p, this);
    connect(tab, &FileTab::directoryChanged, this, [this, tab](const QString &path) {
        QString name = QDir(path).dirName();
        const int index = m_tabs->indexOf(tab);
        m_tabs->setTabText(index, name.isEmpty() ? path : name);
        m_tabs->setTabIcon(index, tabIcon(path));
        if (tab == currentTab()) m_address->setText(path);
    });
    connect(tab, &FileTab::statusMessage, this, [this](const QString &msg){ statusBar()->showMessage(msg); });
    connect(tab, &FileTab::requestOpenPath, this, &MainWindow::newTab);
    connect(tab, &FileTab::requestSettings, this, &MainWindow::showConfig);

    QString name = QDir(p).dirName();
    if (name.isEmpty()) name = p;
    int idx = m_tabs->addTab(tab, tabIcon(tab->currentPath()), name);
    m_tabs->setCurrentIndex(idx);
    m_address->setText(tab->currentPath());
}

void MainWindow::newTabHere()
{
    if (FileTab *tab = currentTab())
        newTab(tab->currentPath());
}

void MainWindow::closeTab(int index)
{
    if (m_tabs->count() > 1)
        m_tabs->removeTab(index);
}

// -----------------------------------------------------------------------
// Acciones de la barra de herramientas
// -----------------------------------------------------------------------
void MainWindow::goAddress()
{
    QString text = m_address->text();
    QDir dir(QDir::cleanPath(text.startsWith('~')
        ? QDir::homePath() + text.mid(1) : text));

    FileTab *tab = currentTab();
    if (tab && dir.exists()) {
        tab->setDirectory(dir.absolutePath());
        QString name = dir.dirName().isEmpty() ? dir.absolutePath() : dir.dirName();
        m_tabs->setTabText(m_tabs->currentIndex(), name);
        updateNavigationButtons();
    } else {
        statusBar()->showMessage("Ruta inválida");
    }
}

void MainWindow::onNewFolder()  { if (auto t = currentTab()) t->newFolder(); }
void MainWindow::onRename()     { if (auto t = currentTab()) t->renameSelected(); }
void MainWindow::onDelete()     { if (auto t = currentTab()) t->deleteSelected(); }
void MainWindow::onCopy()       { if (auto t = currentTab()) t->copySelected(); }
void MainWindow::onCut()        { if (auto t = currentTab()) t->cutSelected(); }
void MainWindow::onPaste()      { if (auto t = currentTab()) t->pasteIntoCurrent(); }
void MainWindow::onRefresh()    { if (auto t = currentTab()) t->refresh(); }

void MainWindow::onUp()
{
    if (FileTab *tab = currentTab()) {
        tab->goUp();
        m_address->setText(tab->currentPath());
        QString name = QDir(tab->currentPath()).dirName();
        m_tabs->setTabText(m_tabs->currentIndex(), name.isEmpty() ? tab->currentPath() : name);
        updateNavigationButtons();
    }
}

void MainWindow::onBack()
{
    if (FileTab *tab = currentTab(); tab && tab->goBack()) {
        m_address->setText(tab->currentPath());
        QString name = QDir(tab->currentPath()).dirName();
        m_tabs->setTabText(m_tabs->currentIndex(), name.isEmpty() ? tab->currentPath() : name);
        updateNavigationButtons();
    }
}

void MainWindow::onForward()
{
    if (FileTab *tab = currentTab(); tab && tab->goForward()) {
        m_address->setText(tab->currentPath());
        QString name = QDir(tab->currentPath()).dirName();
        m_tabs->setTabText(m_tabs->currentIndex(), name.isEmpty() ? tab->currentPath() : name);
        updateNavigationButtons();
    }
}

void MainWindow::showConfig()
{
    ConfigDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted) {
        for (int i = 0; i < m_tabs->count(); ++i) {
            if (FileTab *tab = qobject_cast<FileTab*>(m_tabs->widget(i)))
                tab->applySettings();
        }
    }
}

void MainWindow::updateNavigationButtons()
{
    if (FileTab *tab = currentTab()) {
        // Acceder a historial mediante métodos públicos
        // Los botones se habilitan si hay historia hacia atrás/adelante.
        // FileTab expone esto indirectamente al intentar moverse.
        // Para simplificar, siempre los habilitamos y dejamos que el tab maneje
        // el caso sin historia (no hace nada silenciosamente).
        m_actBack->setEnabled(true);
        m_actForward->setEnabled(true);
    } else {
        m_actBack->setEnabled(false);
        m_actForward->setEnabled(false);
    }
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    QSettings settings;
    settings.setValue("window_geometry", saveGeometry());
    QMainWindow::closeEvent(event);
}
