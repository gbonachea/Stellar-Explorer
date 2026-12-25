#include "quickexplorer.h"
#include "configdialog.h"
#include "filetab.h"
#include "utils.h"

#include <QCloseEvent>
#include <QCursor>
#include <QFileIconProvider>
#include <QItemSelectionModel>
#include <QMimeData>
#include <QPainter>
#include <QQmlContext>
#include <QQuickImageProvider>
#include <QQuickWidget>
#include <QScopeGuard>
#include <QSettings>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QSurfaceFormat>
#include <QVBoxLayout>
#include <QWindow>

namespace {

const QColor defaultAccent("#0078d7");

class ThemeImages : public QQuickImageProvider
{
public:
    ThemeImages() : QQuickImageProvider(QQuickImageProvider::Image) {}

    QImage requestImage(const QString &id, QSize *size, const QSize &) override
    {
        const QString asset = id.section('/', 0, 0);
        if (asset != "tab-active.svg" && asset != "tab-idle.svg") return {};
        const QColor accent('#' + id.section('/', 1, 1));
        const QImage image = tintedSvg(":/icons/" + asset, accent);
        if (size) *size = image.size();
        return image;
    }
};

class FileIcons : public QQuickImageProvider
{
public:
    FileIcons() : QQuickImageProvider(QQuickImageProvider::Pixmap) {}

    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &requested) override
    {
        const qsizetype separator = id.indexOf('/');
        const QFileInfo file(QUrl::fromPercentEncoding(id.mid(separator + 1).toUtf8()));
        const QSize iconSize = requested.isValid() ? requested : QSize(96, 96);
        const bool system = id.startsWith("system/");
        QPixmap pixmap = (system ? systemFileIcon(file) : QFileIconProvider().icon(file)).pixmap(iconSize);
        if (pixmap.isNull() && !system)
            pixmap = systemFileIcon(file).pixmap(iconSize);
        if (pixmap.isNull())
            pixmap = QIcon(file.isDir() ? ":/icons/stellar-folder.svg" : ":/icons/line/document.svg")
                         .pixmap(iconSize);
        if (size) *size = pixmap.size();
        return pixmap;
    }
};

QString locationIcon(const QString &path)
{
    const QString name = QDir(path).dirName().toCaseFolded();
    if (name == "descargas" || name == "downloads") return "download";
    if (name == "documentos" || name == "documents") return "document";
    return "folder";
}

QString favoritePath(QStandardPaths::StandardLocation location, const QString &localName)
{
    const QDir home = QDir::home();
    const QString configured = QStandardPaths::writableLocation(location);
    if (!configured.isEmpty() && configured != home.absolutePath() && QDir(configured).exists())
        return configured;
    if (!localName.isEmpty() && home.exists(localName)) return home.absoluteFilePath(localName);
    return configured;
}

}

ExplorerFrame::ExplorerFrame(QQuickItem *parent)
    : QQuickPaintedItem(parent), m_background(":/icons/stellar-background.svg")
{
    setAntialiasing(true);
}

void ExplorerFrame::setRadius(qreal radius)
{
    if (m_radius == radius) return;
    m_radius = radius;
    update();
    emit radiusChanged();
}

void ExplorerFrame::setAccent(const QColor &accent)
{
    if (!accent.isValid() || m_accent == accent) return;
    m_accent = accent;
    m_background = tintedSvg(":/icons/stellar-background.svg", accent);
    update();
    emit accentChanged();
}

void ExplorerFrame::installThemeImages(QQmlEngine *engine)
{
    engine->addImageProvider("stellar-theme", new ThemeImages);
}

QColor ExplorerFrame::tone(const QColor &base, const QColor &accent) const
{
    return accentedColor(base, accent);
}

void ExplorerFrame::paint(QPainter *painter)
{
    paintStellarFrame(*painter, boundingRect(), m_background, m_accent, m_radius);
}

QuickExplorer::QuickExplorer(const QString &startPath)
    : m_view(new QQuickWidget(this)),
      m_systemFileIcons(QSettings().value("system_file_icons", false).toBool())
{
    setWindowTitle("Stellar Explorer");
    setWindowFlag(Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    QSurfaceFormat format = m_view->format();
    format.setAlphaBufferSize(8);
    m_view->setFormat(format);
    m_view->setClearColor(Qt::transparent);
    qmlRegisterType<ExplorerFrame>("StellarExplorer", 1, 0, "ExplorerFrame");
    setMinimumSize(750, 490);
    resize(1498, 936);
    restoreGeometry(QSettings().value("quick_window_geometry").toByteArray());
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_view);
    m_view->setResizeMode(QQuickWidget::SizeRootObjectToView);
    ExplorerFrame::installThemeImages(m_view->engine());
    m_view->engine()->addImageProvider("fileicons", new FileIcons);
    m_view->rootContext()->setContextProperty("explorer", this);
    m_update.setSingleShot(true);
    connect(&m_update, &QTimer::timeout, this, [this] {
        emit entriesChanged();
        emit selectionChanged();
    });

    addTab(startPath);
    m_view->setSource(QUrl("qrc:/qml/Explorer.qml"));
}

QuickExplorer::~QuickExplorer()
{
    delete m_view;
}

bool QuickExplorer::isReady() const { return m_view->status() == QQuickWidget::Ready; }
FileTab *QuickExplorer::current() const { return m_tabs.value(m_activeTab); }
bool QuickExplorer::trash() const { return current()->m_view->model() != current()->m_filterModel; }
QString QuickExplorer::path() const { return trash() ? QStringLiteral("trash://") : current()->currentPath(); }
QString QuickExplorer::filter() const { return current()->m_searchEdit->text(); }
bool QuickExplorer::listMode() const { return current()->m_view->viewMode() == QListView::ListMode; }
int QuickExplorer::iconSize() const { return current()->m_iconSlider->value(); }

QColor QuickExplorer::accent() const
{
    const QColor color(QSettings().value("accent_color", defaultAccent.name()).toString());
    return color.isValid() ? color : defaultAccent;
}

void QuickExplorer::setIconSize(int size)
{
    current()->m_iconSlider->setValue(size);
    emit viewChanged();
}

QVariantList QuickExplorer::tabs() const
{
    QVariantList result;
    for (const auto *tab : m_tabs) {
        const QString folder = tab->currentPath();
        const bool inTrash = tab->m_view->model() != tab->m_filterModel;
        const QString label = QDir(folder).dirName();
        result.append(QVariantMap{{"label", inTrash ? "Papelera" : (label.isEmpty() ? folder : label)},
                                  {"icon", inTrash ? "delete" : locationIcon(folder)}});
    }
    return result;
}

QVariantList QuickExplorer::entries() const
{
    const auto *tab = current();
    const auto *view = tab->m_view;
    const auto *model = view->model();
    const QModelIndex root = view->rootIndex();
    const bool inTrash = trash();
    QVariantList result;
    for (int row = 0, count = model->rowCount(root); row < count; ++row) {
        const QModelIndex index = model->index(row, 0, root);
        const QString file = inTrash ? model->index(row, 1).data().toString()
            : tab->m_fileModel->filePath(tab->m_filterModel->mapToSource(index));
        result.append(QVariantMap{{"name", index.data()}, {"file", file},
                                  {"folder", QFileInfo(file).isDir()}});
    }
    return result;
}

QVariantList QuickExplorer::places() const
{
    using Location = QStandardPaths::StandardLocation;
    struct Place { const char *label; const char *icon; Location location; const char *localName; };
    static const Place favorites[] = {
        {"Inicio", "home", QStandardPaths::HomeLocation, ""},
        {"Escritorio", "desktop", QStandardPaths::DesktopLocation, "Desktop"},
        {"Documentos", "document", QStandardPaths::DocumentsLocation, "Documentos"},
        {"Descargas", "download", QStandardPaths::DownloadLocation, "Descargas"},
        {"Imágenes", "picture", QStandardPaths::PicturesLocation, "Imagens"},
        {"Música", "music", QStandardPaths::MusicLocation, "Músicas"},
        {"Vídeos", "video", QStandardPaths::MoviesLocation, "Vídeos"}
    };
    QVariantList result;
    for (const auto &place : favorites)
        result.append(QVariantMap{{"label", place.label}, {"icon", place.icon},
                               {"path", favoritePath(place.location, place.localName)}});
    return result;
}

QVariantList QuickExplorer::storage() const
{
    QVariantList result;
    for (const auto &disk : QStorageInfo::mountedVolumes()) {
        if (!disk.isValid() || !disk.isReady() || disk.bytesTotal() <= 0) continue;
        if (!disk.isRoot() && !disk.rootPath().startsWith("/media/")
            && !disk.rootPath().startsWith("/run/media/") && !disk.rootPath().startsWith("/mnt/"))
            continue;
        result.append(QVariantMap{
            {"label", disk.isRoot() ? QStringLiteral("Disco local") : disk.displayName()},
            {"path", disk.rootPath()},
            {"ratio", 1.0 - double(disk.bytesAvailable()) / disk.bytesTotal()},
            {"usage", QString("%1 de %2").arg(
                QLocale().formattedDataSize(disk.bytesTotal() - disk.bytesAvailable(), 1),
                QLocale().formattedDataSize(disk.bytesTotal(), 1))}
        });
    }
    return result;
}

void QuickExplorer::watchModel(FileTab *tab)
{
    auto *model = tab->m_view->model();
    if (model->property("quickExplorerWatched").toBool()) return;
    model->setProperty("quickExplorerWatched", true);
    auto update = [this, tab] { if (tab == current()) m_update.start(0); };
    connect(model, &QAbstractItemModel::rowsInserted, this, update);
    connect(model, &QAbstractItemModel::rowsRemoved, this, update);
    connect(model, &QAbstractItemModel::dataChanged, this, update);
    connect(model, &QAbstractItemModel::modelReset, this, update);
    connect(model, &QAbstractItemModel::layoutChanged, this, update);
}

void QuickExplorer::addTab(const QString &path)
{
    auto *tab = new FileTab(path, this);
    tab->hide();
    connect(tab, &FileTab::requestOpenPath, this, &QuickExplorer::addTab);
    connect(tab, &FileTab::directoryChanged, this, [this, tab] {
        watchModel(tab);
        emit locationChanged();
        if (tab == current()) m_update.start(0);
    });
    connect(tab, &FileTab::statusMessage, this, [this, tab](const QString &text) {
        if (tab != current()) return;
        watchModel(tab);
        if (trash()) emit locationChanged();
        m_update.start(0);
        emit message(text);
    });
    watchModel(tab);
    m_tabs.append(tab);
    activateTab(m_tabs.size() - 1);
}

void QuickExplorer::activateTab(int index)
{
    if (!m_tabs.value(index)) return;
    m_activeTab = index;
    emit locationChanged();
    emit viewChanged();
    emit entriesChanged();
    emit selectionChanged();
}

void QuickExplorer::closeTab(int index)
{
    if (m_tabs.size() < 2 || !m_tabs.value(index)) return;
    m_tabs.takeAt(index)->deleteLater();
    activateTab(qMin(int(m_tabs.size()) - 1, m_activeTab - (index < m_activeTab)));
}

void QuickExplorer::navigate(const QString &path)
{
    QString destination = path.trimmed();
    if (destination.isEmpty()) return;
    if (destination.startsWith("~/")) destination.replace(0, 1, QDir::homePath());
    current()->setDirectory(destination == "trash://" ? destination
        : QDir(current()->currentPath()).absoluteFilePath(destination));
}

void QuickExplorer::search(const QString &text)
{
    if (!trash()) current()->m_searchEdit->setText(text);
}

void QuickExplorer::select(int row, bool toggle, bool range)
{
    auto *view = current()->m_view;
    auto *selection = view->selectionModel();
    const QModelIndex index = view->model()->index(row, 0, view->rootIndex());
    if (!index.isValid()) {
        selection->clear();
    } else if (range && selection->currentIndex().isValid()) {
        selection->select(QItemSelection(selection->currentIndex(), index),
                          QItemSelectionModel::ClearAndSelect);
    } else {
        selection->setCurrentIndex(index, toggle ? QItemSelectionModel::Toggle
                                                 : QItemSelectionModel::ClearAndSelect);
    }
    emit selectionChanged();
}

void QuickExplorer::selectAll()
{
    current()->selectAll();
    emit selectionChanged();
    emit message(QString("%1 elemento(s) seleccionado(s)")
        .arg(selectedRows().size()));
}

void QuickExplorer::openSelection()
{
    current()->openSelected();
}

QVariantList QuickExplorer::selectedRows() const
{
    QVariantList rows;
    QList<int> seen;
    for (const auto &index : current()->m_view->selectionModel()->selectedIndexes()) {
        if (seen.contains(index.row())) continue;
        seen.append(index.row());
        rows.append(index.row());
    }
    return rows;
}

bool QuickExplorer::dropSelection(int row)
{
    if (trash()) return false;
    QList<QUrl> urls;
    for (const auto &path : current()->selectedPaths())
        urls.append(QUrl::fromLocalFile(path));
    return dropFiles(urls, row, true);
}

bool QuickExplorer::dropFiles(const QList<QUrl> &urls, int row, bool move)
{
    if (trash() || urls.isEmpty()) return false;
    const auto *tab = current();
    auto *model = tab->m_fileModel;
    QModelIndex destination = model->index(tab->currentPath());
    if (row >= 0) {
        const QModelIndex target = tab->m_filterModel->mapToSource(
            tab->m_filterModel->index(row, 0, tab->m_view->rootIndex()));
        if (target.isValid() && model->isDir(target)) destination = target;
    }
    const QString folder = QFileInfo(model->filePath(destination)).canonicalFilePath();
    if (folder.isEmpty()) return false;
    const QDir directory(folder);
    for (const auto &url : urls) {
        const QFileInfo source(url.toLocalFile());
        const QString canonical = source.canonicalFilePath();
        if (!url.isLocalFile() || canonical.isEmpty() || directory.exists(source.fileName())
            || folder == canonical || folder.startsWith(canonical + '/'))
            return false;
    }
    QMimeData mime;
    mime.setUrls(urls);
    const bool readOnly = model->isReadOnly();
    model->setReadOnly(false);
    const auto restoreReadOnly = qScopeGuard([model, readOnly] { model->setReadOnly(readOnly); });
    return model->dropMimeData(&mime, move ? Qt::MoveAction : Qt::CopyAction, -1, -1, destination);
}

void QuickExplorer::open(int row)
{
    auto *view = current()->m_view;
    const QModelIndex index = view->model()->index(row, 0, view->rootIndex());
    if (index.isValid()) emit view->doubleClicked(index);
}

void QuickExplorer::menu(int row, int x, int y)
{
    auto *tab = current();
    auto *view = tab->m_view;
    const QModelIndex index = view->model()->index(row, 0, view->rootIndex());
    const QPoint global = m_view->mapToGlobal(QPoint(x, y));
    if (trash()) {
        if (auto *model = qobject_cast<QStandardItemModel *>(view->model()))
            tab->trashEntryMenu(index, global, model);
    } else {
        tab->entryMenu(index, global);
    }
}

void QuickExplorer::command(const QString &name)
{
    auto *tab = current();
    if (name == "settings") {
        ConfigDialog dialog(this);
        if (dialog.exec() == QDialog::Accepted) {
            m_systemFileIcons = QSettings().value("system_file_icons", false).toBool();
            emit accentChanged();
            for (auto *page : m_tabs) page->applySettings();
            emit viewChanged();
        }
    } else if (name == "back" && trash()) {
        tab->setDirectory(tab->currentPath());
    } else if (name == "devices") {
        const QString userMedia = "/media/" + QFileInfo(QDir::homePath()).fileName();
        navigate(QDir(userMedia).exists() ? userMedia : "/media");
    } else if (name == "network") {
        const QString runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
        const QString gvfs = QDir(runtime).filePath("gvfs");
        if (!runtime.isEmpty() && QDir(gvfs).exists()) navigate(gvfs);
        else emit message("No hay recursos de red montados.");
    } else if (name == "back") tab->goBack();
    else if (name == "forward") tab->goForward();
    else if (name == "up") tab->goUp();
    else if (name == "refresh" && trash()) tab->showTrashView();
    else if (name == "refresh") tab->refresh();
    else if (name == "toggle-maximize") isMaximized() ? showNormal() : showMaximized();
    else if (name == "minimize") showMinimized();
    else if (name == "close") close();
    else if (!trash() && name == "folder") tab->newFolder();
    else if (!trash() && name == "rename") tab->renameSelected();
    else if (name == "delete") trash() ? tab->deleteSelectedPermanently() : tab->deleteSelected();
    else if (name == "delete-permanent") tab->deleteSelectedPermanently();
    else if (!trash() && name == "document") tab->copySelected();
    else if (!trash() && name == "cut") tab->cutSelected();
    else if (!trash() && name == "paste") tab->pasteIntoCurrent();
    else if (name == "toggle-hidden") {
        QSettings settings;
        const bool hidden = !settings.value("show_hidden", false).toBool();
        settings.setValue("show_hidden", hidden);
        for (auto *page : m_tabs) page->applySettings();
        emit viewChanged();
        emit message(hidden ? "Mostrando archivos ocultos" : "Ocultando archivos ocultos");
    }
    m_update.start(0);
}

void QuickExplorer::moveWindow()
{
    if (windowHandle()) windowHandle()->startSystemMove();
}

void QuickExplorer::resizeWindow(int edges)
{
    if (windowHandle() && !isMaximized()) windowHandle()->startSystemResize(Qt::Edges::fromInt(edges));
}

void QuickExplorer::closeEvent(QCloseEvent *event)
{
    QSettings().setValue("quick_window_geometry", saveGeometry());
    QWidget::closeEvent(event);
}

void QuickExplorer::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::WindowStateChange) emit windowStateChanged();
}
