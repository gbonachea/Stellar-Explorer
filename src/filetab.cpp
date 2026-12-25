#include "filetab.h"
#include "destinationdialog.h"
#include "stellardialogs.h"
#include "fileopworker.h"
#include "utils.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSplitter>
#include <QTreeWidgetItem>
#include <QStandardItemModel>
#include <QFileInfo>
#include <QDir>
#include <QDirIterator>
#include <QMenu>
#include <QAction>
#include <QSettings>
#include <QShortcut>
#include <QKeySequence>
#include <QProcess>
#include <QLabel>
#include <QListWidget>
#include <QDialogButtonBox>
#include <QDialog>
#include <QPushButton>
#include <QTextStream>
#include <QAbstractItemView>
#include <QStandardPaths>
#include <QApplication>
#include <QClipboard>
#include <QMimeData>
#include <QUrl>
#include <memory>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QSortFilterProxyModel>
#include <QTimer>
#include <QStandardPaths>
#include <QProgressBar>
#include <QStorageInfo>

// -----------------------------------------------------------------------
namespace {

constexpr auto gnomeFiles = "x-special/gnome-copied-files";
constexpr auto kdeCut = "application/x-kde-cutselection";

bool removePath(const QString &path)
{
    const QFileInfo info(path);
    if (info.isDir() && !info.isSymLink())
        return QDir(path).removeRecursively();
    return QFile::remove(path);
}

class ExplorerMenu : public QMenu
{
public:
    explicit ExplorerMenu(QWidget *parent)
        : QMenu(parent), m_stellar(qApp->property("theme").toString() == "stellar")
    {
        if (!m_stellar) return;

        setWindowFlag(Qt::FramelessWindowHint);
        setAttribute(Qt::WA_TranslucentBackground);
        const QColor accent(QSettings().value("accent_color", "#0078d7").toString());
        const auto tone = [&accent](const char *color) {
            return accentedColor(QColor(color), accent).name();
        };

        setStyleSheet(QStringLiteral(R"(
            QMenu {
                background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 %1, stop:1 %2);
                border: 1px solid %3;
                border-radius: 12px;
                padding: 6px;
                font-size: 15px;
                color: #f7f6ff;
            }
            QMenu::item {
                padding: 6px 16px 6px 32px;
                border-radius: 7px;
            }
            QMenu::item:selected {
                background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 %4, stop:1 %5);
            }
            QMenu::item:disabled { color: #a9a6be; }
            QMenu::separator { background: %6; height: 1px; margin: 4px 8px; }
            QMenu::icon { left: 6px; }
        )").arg(tone("#1b2256"), tone("#302561"), tone("#8172c9"),
                 tone("#5727d9"), tone("#7839df"), tone("#585699")));
    }

    using QMenu::addAction;

    QAction *addAction(const QString &text, const QString &icon)
    {
        if (!m_stellar) return QMenu::addAction(text);
        return QMenu::addAction(QIcon(":/icons/line/" + icon + ".svg"), text);
    }

private:
    bool m_stellar;
};

// Icono estándar de reserva para cada nombre de icono del tema del sistema.
// Se usa cuando el tema no está instalado en la distro de destino.
QStyle::StandardPixmap standardPixmapFor(const QString &themeName)
{
    if (themeName == "user-home")             return QStyle::SP_DirHomeIcon;
    if (themeName == "user-trash")            return QStyle::SP_TrashIcon;
    if (themeName == "drive-harddisk")        return QStyle::SP_DriveHDIcon;
    if (themeName == "drive-removable-media") return QStyle::SP_DriveFDIcon;
    if (themeName == "network-workgroup")     return QStyle::SP_DriveNetIcon;
    if (themeName == "network-server")        return QStyle::SP_DriveNetIcon;
    if (themeName == "media-eject")           return QStyle::SP_DialogCloseButton;
    if (themeName == "media-mount")           return QStyle::SP_DriveHDIcon;
    if (themeName == "dialog-password")       return QStyle::SP_MessageBoxQuestion;
    if (themeName.startsWith("folder"))       return QStyle::SP_DirIcon;
    return QStyle::SP_DirIcon;
}

// Icono del tema (con respaldo) para una entrada del sistema de archivos.
QIcon iconForFileInfo(const QFileInfo &fi, bool systemIcons)
{
    if (fi.isDir() && !systemIcons) {
        static const QHash<QString, QString> glyphs = {
            {"área de trabalho", "desktop"}, {"desktop", "desktop"}, {"escritorio", "desktop"},
            {"descargas", "download"}, {"downloads", "download"}, {"documentos", "document"},
            {"imagens", "picture"}, {"imágenes", "picture"}, {"pictures", "picture"},
            {"músicas", "music"}, {"música", "music"}, {"music", "music"},
            {"vídeos", "video"}, {"videos", "video"}, {"público", "people"},
            {"modelos", "box"}, {"virtualbox vms", "layers"}
        };
        const QString glyph = glyphs.value(fi.fileName().toCaseFolded());
        return QIcon(glyph.isEmpty() ? ":/icons/stellar-folder.svg"
                                    : ":/icons/folders/" + glyph + ".svg");
    }
    return systemFileIcon(fi);
}

// QFileSystemModel que SIEMPRE resuelve iconos vía tema (con respaldo).
// El QFileIconProvider interno de Qt depende del platform theme; en algunos
// entornos/portables no está activo y la vista derecha queda sin iconos.
class ThemedFileSystemModel : public QFileSystemModel
{
public:
    explicit ThemedFileSystemModel(QObject *parent = nullptr) : QFileSystemModel(parent) {}

    bool systemIcons = true;

    QVariant data(const QModelIndex &index, int role) const override
    {
        if (role == Qt::DecorationRole && index.isValid())
            return iconForFileInfo(fileInfo(index), systemIcons);
        return QFileSystemModel::data(index, role);
    }
};

} // namespace

// -----------------------------------------------------------------------
FileTab::FileTab(const QString &startPath, QWidget *parent)
    : QWidget(parent)
    , m_historyIndex(0)
{
    QDir dir(startPath);
    m_currentPath = dir.exists() ? dir.canonicalPath() : QDir::homePath();

    QVBoxLayout *v = new QVBoxLayout(this);
    v->setContentsMargins(8, 6, 8, 4);

    // Barra superior: breadcrumbs + búsqueda
    QHBoxLayout *top = new QHBoxLayout();
    m_breadcrumbs = new Breadcrumbs(m_currentPath, this);
    connect(m_breadcrumbs, &Breadcrumbs::pathChanged, this, &FileTab::setDirectory);
    top->addWidget(m_breadcrumbs, 1);
    top->addStretch(1);

    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText("Buscar en esta carpeta…");
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->setObjectName("folderSearch");
    m_searchEdit->addAction(QIcon(":/icons/line/search.svg"), QLineEdit::LeadingPosition);
    connect(m_searchEdit, &QLineEdit::returnPressed, this, &FileTab::startSearch);

    m_searchTimer = new QTimer(this);
    m_searchTimer->setSingleShot(true);
    m_searchTimer->setInterval(200);
    connect(m_searchTimer, &QTimer::timeout, this, &FileTab::startSearch);
    connect(m_searchEdit, &QLineEdit::textChanged, this, [this]() {
        m_searchTimer->start();
    });

    m_searchEdit->setFixedWidth(240);
    top->addWidget(m_searchEdit);
    v->addLayout(top);

    // Splitter: árbol izquierda + lista derecha
    QSplitter *splitter = new QSplitter(Qt::Horizontal, this);
    v->addWidget(splitter, 1);

    // Árbol lateral
    m_tree = new QTreeWidget(this);
    m_tree->setHeaderHidden(true);
    m_tree->setMaximumWidth(288);
    m_tree->setIconSize(QSize(22, 22));
    splitter->addWidget(m_tree);
    buildSideTree();

    // Modelo de archivos y vista
    m_fileModel = new ThemedFileSystemModel(this);
    m_fileModel->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::AllDirs);
    m_fileModel->setRootPath(m_currentPath);

    m_filterModel = new QSortFilterProxyModel(this);
    m_filterModel->setSourceModel(m_fileModel);
    m_filterModel->setFilterCaseSensitivity(Qt::CaseInsensitive);
    m_filterModel->setRecursiveFilteringEnabled(true);

    m_view = new QListView(this);
    m_view->setResizeMode(QListView::Adjust);
    m_view->setModel(m_filterModel);
    m_view->setRootIndex(m_filterModel->mapFromSource(m_fileModel->index(m_currentPath)));
    m_view->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_view->setDragEnabled(true);
    m_view->setAcceptDrops(true);
    m_view->setDragDropMode(QAbstractItemView::DragDrop);
    m_view->setDefaultDropAction(Qt::MoveAction);
    m_view->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_view, &QListView::doubleClicked,  this, &FileTab::onDoubleClick);
    connect(m_view, &QListView::customContextMenuRequested, this, &FileTab::contextMenu);
    splitter->addWidget(m_view);

    splitter->setSizes({275, 900});

    // Atajo atrás
    QShortcut *backShortcut = new QShortcut(QKeySequence(Qt::Key_Back), this);
    connect(backShortcut, &QShortcut::activated, this, [this](){ goBack(); });

    // Historial
    m_history.append(m_currentPath);
    m_historyIndex = 0;

    applySettings();

    // Barra inferior con slider de tamaño de iconos
    QHBoxLayout *bottomBar = new QHBoxLayout();
    bottomBar->addStretch(1);
    bottomBar->addWidget(new QLabel("Tamaño de iconos:", this));
    m_iconSlider = new QSlider(Qt::Horizontal, this);
    m_iconSlider->setMinimum(16);
    m_iconSlider->setMaximum(128);
    QSettings settings;
    int iconSize = settings.value("icon_size", m_view->iconSize().width()).toInt();
    m_iconSlider->setValue(iconSize);
    m_view->setIconSize(QSize(iconSize, iconSize));
    if (m_view->viewMode() == QListView::IconMode)
        m_view->setGridSize(QSize(iconSize + 66, iconSize + 52));
    m_iconSlider->setFixedWidth(140);
    m_iconSlider->setTickInterval(8);
    m_iconSlider->setTickPosition(QSlider::TicksBelow);
    m_iconSlider->setToolTip("Tamaño de iconos");
    connect(m_iconSlider, &QSlider::valueChanged, this, &FileTab::changeIconSize);
    bottomBar->addWidget(m_iconSlider);
    v->addLayout(bottomBar);

    if (startPath == "trash:///" || startPath == "trash://")
        showTrashView();
}

// -----------------------------------------------------------------------
// Árbol lateral
// -----------------------------------------------------------------------
void FileTab::buildSideTree()
{
    QString home = QDir::homePath();

    // --- Grupo Ubicaciones ---
    QTreeWidgetItem *ubicaciones = new QTreeWidgetItem(QStringList{"Favoritos"});
    m_tree->addTopLevelItem(ubicaciones);

    struct Acceso { QString ruta; QString iconName; QString label; };
    const QList<Acceso> accesos = {
        {home, "user-home", "Inicio"},
        {QStandardPaths::writableLocation(QStandardPaths::DesktopLocation), "user-desktop", "Escritorio"},
        {QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation), "folder-documents", "Documentos"},
        {QStandardPaths::writableLocation(QStandardPaths::DownloadLocation), "folder-download", "Descargas"},
        {QStandardPaths::writableLocation(QStandardPaths::PicturesLocation), "folder-pictures", "Imágenes"},
        {QStandardPaths::writableLocation(QStandardPaths::MusicLocation), "folder-music", "Música"},
        {QStandardPaths::writableLocation(QStandardPaths::MoviesLocation), "folder-videos", "Vídeos"},
    };

    for (const Acceso &a : accesos) {
        QTreeWidgetItem *item = new QTreeWidgetItem(QStringList{a.label});
        item->setIcon(0, iconWithFallback(QString(), a.iconName, standardPixmapFor(a.iconName)));
        if (qApp->property("theme").toString() == "stellar") {
            static const QHash<QString, QString> icons = {
                {"user-home", "home"}, {"user-desktop", "desktop"}, {"folder-documents", "document"},
                {"folder-download", "download"}, {"folder-pictures", "picture"},
                {"folder-music", "music"}, {"folder-videos", "video"}
            };
            item->setIcon(0, QIcon(":/icons/line/" + icons.value(a.iconName) + ".svg"));
        }
        item->setData(0, Qt::UserRole, a.ruta);
        ubicaciones->addChild(item);
    }

    // --- Grupo Dispositivos ---
    auto *storage = new QTreeWidgetItem(m_tree, QStringList{"Almacenamiento"});
    auto *local = new QTreeWidgetItem(storage, QStringList{"Disco local"});
    local->setIcon(0, iconWithFallback({}, "drive-harddisk", QStyle::SP_DriveHDIcon));
    local->setData(0, Qt::UserRole, QDir::rootPath());
    QStorageInfo disk(QDir::rootPath());
    if (disk.isReady() && disk.bytesTotal() > 0) {
        auto *usage = new QTreeWidgetItem(storage);
        auto *meter = new QProgressBar(m_tree);
        meter->setValue(qRound(100.0 * (disk.bytesTotal() - disk.bytesAvailable()) / disk.bytesTotal()));
        meter->setFormat(QString("%1 libres de %2")
            .arg(QLocale().formattedDataSize(disk.bytesAvailable()),
                 QLocale().formattedDataSize(disk.bytesTotal())));
        m_tree->setItemWidget(usage, 0, meter);
    }
    QTreeWidgetItem *dispositivos = new QTreeWidgetItem(storage, QStringList{"Dispositivos"});
    dispositivos->setIcon(0, iconWithFallback(QString(), "drive-harddisk", standardPixmapFor("drive-harddisk")));
    dispositivos->setData(0, Qt::UserRole, "/media");
    storage->setExpanded(true);
    dispositivos->addChild(new QTreeWidgetItem(QStringList{"Cargando..."}));

    // --- Grupo Red ---
    QTreeWidgetItem *red = new QTreeWidgetItem(QStringList{"Red"});
    red->setIcon(0, iconWithFallback(QString(), "network-workgroup", standardPixmapFor("network-workgroup")));
    red->setData(0, Qt::UserRole, "/run/user/1000/gvfs");
    m_tree->addTopLevelItem(red);
    red->addChild(new QTreeWidgetItem(QStringList{"Cargando..."}));

    auto *trash = new QTreeWidgetItem(m_tree, QStringList{"Papelera"});
    trash->setIcon(0, qApp->property("theme").toString() == "stellar"
        ? QIcon(":/icons/line/delete.svg") : iconWithFallback({}, "user-trash", QStyle::SP_TrashIcon));
    trash->setData(0, Qt::UserRole, "trash://");
    auto *settings = new QTreeWidgetItem(m_tree, QStringList{"Ajustes"});
    settings->setIcon(0, QIcon(qApp->property("theme").toString() == "stellar"
        ? ":/icons/line/gear.svg" : ":/icons/configuracion.png"));

    m_tree->expandItem(ubicaciones);

    connect(m_tree, &QTreeWidget::itemClicked, this, [this, settings](QTreeWidgetItem *item) {
        if (item == settings) emit requestSettings();
    });
    connect(m_tree, &QTreeWidget::itemClicked,
            this, &FileTab::onTreeItemClicked);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_tree, &QTreeWidget::customContextMenuRequested,
            this, &FileTab::onTreeContextMenu);
    connect(m_tree, &QTreeWidget::itemExpanded,
            this, &FileTab::onTreeItemExpanded);
}

// -----------------------------------------------------------------------
// Navegación
// -----------------------------------------------------------------------
void FileTab::setDirectory(const QString &path)
{
    if (path == "trash://") {
        showTrashView();
        return;
    }

    QFileInfo fi(path);

    if (!fi.exists()) {
        emit statusMessage("Ruta no existe: " + path);
        return;
    }

    if (!fi.isReadable()) {
        if (path.startsWith("/dev/") || path.startsWith("/media/")) {
            if (!mountWithAuth(path))
                return;
        } else {
            emit statusMessage("Error de permisos: " + path);
            return;
        }
    }

    m_currentPath = QDir(path).canonicalPath();

    // Restaurar modelo si se cambió para la papelera
    if (m_view->model() != m_filterModel) {
        auto *trashModel = m_view->model();
        m_view->setModel(m_filterModel);
        trashModel->deleteLater();
        disconnect(m_view, &QListView::doubleClicked, this, nullptr);
        disconnect(m_view, &QListView::customContextMenuRequested, this, nullptr);
        connect(m_view, &QListView::doubleClicked,
                this, &FileTab::onDoubleClick);
        connect(m_view, &QListView::customContextMenuRequested, this, &FileTab::contextMenu);
    }

    m_fileModel->setRootPath(m_currentPath);
    m_searchEdit->clear();
    m_filterModel->setFilterFixedString(QString());
    m_view->setRootIndex(m_filterModel->mapFromSource(m_fileModel->index(m_currentPath)));
    m_breadcrumbs->setPath(m_currentPath);
    emit directoryChanged(m_currentPath);
    emit statusMessage(m_currentPath);
    updateSideTreeSelection(m_currentPath);

    // Actualizar historial
    if (m_historyIndex < m_history.size() - 1)
        m_history = m_history.mid(0, m_historyIndex + 1);
    m_history.append(m_currentPath);
    m_historyIndex = m_history.size() - 1;
}

void FileTab::goUp()
{
    QDir dir(m_currentPath);
    dir.cdUp();
    setDirectory(dir.absolutePath());
}

bool FileTab::goBack()
{
    if (m_historyIndex > 0) {
        m_historyIndex--;
        QString path = m_history[m_historyIndex];
        m_currentPath = path;
        m_fileModel->setRootPath(path);
        m_searchEdit->clear();
        m_filterModel->setFilterFixedString(QString());
        m_view->setRootIndex(m_filterModel->mapFromSource(m_fileModel->index(path)));
        m_breadcrumbs->setPath(path);
        emit directoryChanged(path);
        emit statusMessage(path);
        updateSideTreeSelection(path);
        return true;
    }
    return false;
}

bool FileTab::goForward()
{
    if (m_historyIndex < m_history.size() - 1) {
        m_historyIndex++;
        QString path = m_history[m_historyIndex];
        m_currentPath = path;
        m_fileModel->setRootPath(path);
        m_searchEdit->clear();
        m_filterModel->setFilterFixedString(QString());
        m_view->setRootIndex(m_filterModel->mapFromSource(m_fileModel->index(path)));
        m_breadcrumbs->setPath(path);
        emit directoryChanged(path);
        emit statusMessage(path);
        updateSideTreeSelection(path);
        return true;
    }
    return false;
}

void FileTab::refresh()
{
    QString path = m_currentPath;
    m_fileModel->setRootPath("");      // forzar recarga
    m_fileModel->setRootPath(path);
    m_view->setRootIndex(m_filterModel->mapFromSource(m_fileModel->index(path)));
}

// -----------------------------------------------------------------------
// Árbol — slots
// -----------------------------------------------------------------------
void FileTab::onTreeItemClicked(QTreeWidgetItem *item, int /*column*/)
{
    QString path = item->data(0, Qt::UserRole).toString();
    if (path.isEmpty()) return;
    setDirectory(path);
}

void FileTab::onTreeItemExpanded(QTreeWidgetItem *item)
{
    QString path = item->data(0, Qt::UserRole).toString();
    if (path == "/media") {
        refreshDevices(item);
    } else if (path == "/run/user/1000/gvfs") {
        qDeleteAll(item->takeChildren());
        QDir gvfs("/run/user/1000/gvfs");
        if (gvfs.exists()) {
            for (const QString &name : gvfs.entryList(QDir::AllEntries | QDir::NoDotAndDotDot)) {
                QTreeWidgetItem *net = new QTreeWidgetItem(QStringList{name});
                net->setIcon(0, iconWithFallback(QString(), "network-server", standardPixmapFor("network-server")));
                net->setData(0, Qt::UserRole, gvfs.absoluteFilePath(name));
                item->addChild(net);
            }
        }
        if (item->childCount() == 0)
            item->addChild(new QTreeWidgetItem(QStringList{"(Sin recursos de red)"}));
    }
}

void FileTab::updateSideTreeSelection(const QString &path)
{
    QTreeWidgetItem *best = nullptr;
    int bestLen = 0;

    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        QTreeWidgetItem *top = m_tree->topLevelItem(i);
        for (int j = 0; j < top->childCount(); ++j) {
            QTreeWidgetItem *child = top->child(j);
            QString itemPath = child->data(0, Qt::UserRole).toString();
            if (!itemPath.isEmpty() && path.startsWith(itemPath) && itemPath.length() > bestLen) {
                best = child;
                bestLen = itemPath.length();
            }
        }
    }

    m_tree->blockSignals(true);
    m_tree->clearSelection();
    if (best) {
        best->setSelected(true);
        m_tree->scrollToItem(best);
    }
    m_tree->blockSignals(false);
}

void FileTab::refreshDevices(QTreeWidgetItem *item)
{
    qDeleteAll(item->takeChildren());

    QProcess proc;
    proc.start("lsblk", {"-o", "NAME,SIZE,LABEL,MOUNTPOINT", "--json"});
    proc.waitForFinished(3000);

    if (proc.exitCode() != 0) {
        item->addChild(new QTreeWidgetItem(QStringList{"(Sin dispositivos)"}));
        return;
    }

    QJsonDocument doc = QJsonDocument::fromJson(proc.readAllStandardOutput());
    QJsonArray blockdevices = doc.object()["blockdevices"].toArray();

    for (const QJsonValue &val : blockdevices) {
        QJsonObject dev = val.toObject();
        QString type = dev["type"].toString();
        if (type == "loop" || type == "rom") continue;  // Excluir loops y CDs

        QString devName   = "/dev/" + dev["name"].toString();
        QString label     = dev["label"].toString();
        QString size      = dev["size"].toString();
        QString mountpoint = dev["mountpoint"].toString();

        if (!mountpoint.isEmpty()) {
            QString display = devName;
            if (!label.isEmpty())      display += " (" + label + ")";
            if (!size.isEmpty())       display += " - " + size;
            display += " [Montado en " + mountpoint + "]";

            QTreeWidgetItem *devItem = new QTreeWidgetItem(QStringList{display});
            devItem->setIcon(0, iconWithFallback(QString(), "drive-harddisk", standardPixmapFor("drive-harddisk")));
            devItem->setData(0, Qt::UserRole, mountpoint);
            item->addChild(devItem);
        }

        // Particiones hijas
        for (const QJsonValue &cval : dev["children"].toArray()) {
            QJsonObject ch = cval.toObject();
            QString cName  = "/dev/" + ch["name"].toString();
            QString cLabel = ch["label"].toString();
            QString cSize  = ch["size"].toString();
            QString cMount = ch["mountpoint"].toString();

            if (!cMount.isEmpty()) {
                QString cDisplay = cName;
                if (!cLabel.isEmpty()) cDisplay += " (" + cLabel + ")";
                if (!cSize.isEmpty())  cDisplay += " - " + cSize;
                cDisplay += " [Montado en " + cMount + "]";

                QTreeWidgetItem *chItem = new QTreeWidgetItem(QStringList{cDisplay});
                chItem->setIcon(0, iconWithFallback(QString(), "drive-harddisk", standardPixmapFor("drive-harddisk")));
                chItem->setData(0, Qt::UserRole, cMount);
                item->addChild(chItem);
            }
        }
    }

    if (item->childCount() == 0)
        item->addChild(new QTreeWidgetItem(QStringList{"(Sin dispositivos)"}));
}

// -----------------------------------------------------------------------
// Papelera
// -----------------------------------------------------------------------
void FileTab::showTrashView()
{
    QString trashFiles = QDir::homePath() + "/.local/share/Trash/files";
    QDir dir(trashFiles);

    QStandardItemModel *model = new QStandardItemModel(this);
    model->setHorizontalHeaderLabels({"Nombre", "Ruta"});

    for (const QFileInfo &fi : dir.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot)) {
        QStandardItem *nameItem = new QStandardItem(fi.fileName());
        QStandardItem *pathItem = new QStandardItem(fi.absoluteFilePath());
        nameItem->setIcon(iconForFileInfo(fi,
            static_cast<ThemedFileSystemModel *>(m_fileModel)->systemIcons));
        model->appendRow({nameItem, pathItem});
    }

    // Reemplazar modelo de la vista
    auto *previousModel = m_view->model();
    m_view->setModel(model);
    if (previousModel != m_filterModel) previousModel->deleteLater();
    emit statusMessage(QString("Papelera: %1 (%2 elemento(s))")
                       .arg(trashFiles).arg(model->rowCount()));

    // Reconectar señales de la vista para el contexto de papelera
    disconnect(m_view, &QListView::customContextMenuRequested, nullptr, nullptr);
    connect(m_view, &QListView::customContextMenuRequested,
            this, [this, model](const QPoint &pos){
                trashContextMenu(pos, model);
            });

    disconnect(m_view, &QListView::doubleClicked, nullptr, nullptr);
    connect(m_view, &QListView::doubleClicked,
            this, [model](const QModelIndex &idx){
                if (!idx.isValid()) return;
                QString path = model->item(idx.row(), 1)->text();
                openWithDefault(path);
            });
}

void FileTab::trashContextMenu(const QPoint &pos, QStandardItemModel *model)
{
    trashEntryMenu(m_view->indexAt(pos), m_view->viewport()->mapToGlobal(pos), model);
}

void FileTab::trashEntryMenu(const QModelIndex &idx, const QPoint &globalPosition,
                             QStandardItemModel *model)
{
    if (!idx.isValid()) return;

    QString filePath = model->item(idx.row(), 1)->text();

    ExplorerMenu menu(m_view);
    QAction *actOpen    = menu.addAction("Abrir", "folder");
    QAction *actRestore = menu.addAction("Restaurar", "refresh");
    QAction *actDelete  = menu.addAction("Eliminar definitivamente", "delete");

    QAction *action = menu.exec(globalPosition);
    if (!action) return;

    if (action == actOpen)    openWithDefault(filePath);
    else if (action == actRestore) restoreFromTrash(filePath);
    else if (action == actDelete)  deletePermanently(filePath);
}

void FileTab::restoreFromTrash(const QString &filePath)
{
    QString infoPath = QDir::homePath() + "/.local/share/Trash/info/"
                       + QFileInfo(filePath).fileName() + ".trashinfo";
    QFile infoFile(infoPath);
    if (!infoFile.exists()) {
        StellarDialogs::warning(this, "Restaurar", "No se encontró información de restauración.");
        return;
    }

    QString origPath;
    infoFile.open(QIODevice::ReadOnly | QIODevice::Text);
    QTextStream ts(&infoFile);
    while (!ts.atEnd()) {
        QString line = ts.readLine();
        if (line.startsWith("Path=")) {
            origPath = line.mid(5).trimmed();
            break;
        }
    }
    infoFile.close();

    if (origPath.isEmpty()) {
        StellarDialogs::warning(this, "Restaurar", "No se encontró la ruta original.");
        return;
    }

    QFileInfo origInfo(origPath);
    if (origInfo.exists()) {
        if (!StellarDialogs::confirm(this, "Restaurar",
                QString("El archivo original existe:\n%1\n¿Sobrescribir?").arg(origPath),
                "Sobrescribir", "Cancelar", true)) return;
        if (origInfo.isDir()) QDir(origPath).removeRecursively();
        else QFile::remove(origPath);
    }

    if (QFile::rename(filePath, origPath)) {
        QFile::remove(infoPath);
        showTrashView();
        StellarDialogs::information(this, "Restaurar",
            QString("Archivo restaurado a:\n%1").arg(origPath));
    } else {
        StellarDialogs::warning(this, "Restaurar", "No se pudo restaurar el archivo.");
    }
}

void FileTab::deletePermanently(const QString &filePath)
{
    QString infoPath = QDir::homePath() + "/.local/share/Trash/info/"
                       + QFileInfo(filePath).fileName() + ".trashinfo";

    bool ok = removePath(filePath);

    if (ok) {
        QFile::remove(infoPath);
        showTrashView();
        StellarDialogs::information(this, "Eliminar", "Archivo eliminado definitivamente.");
    } else {
        StellarDialogs::warning(this, "Eliminar", "No se pudo eliminar el archivo.");
    }
}

// -----------------------------------------------------------------------
// Vista doble clic
// -----------------------------------------------------------------------
void FileTab::onDoubleClick(const QModelIndex &index)
{
    QModelIndex srcIndex = m_filterModel->mapToSource(index);
    QString path = m_fileModel->filePath(srcIndex);
    if (QFileInfo(path).isDir())
        setDirectory(path);
    else if (QFileInfo(path).isExecutable() ||
             path.endsWith(".appimage", Qt::CaseInsensitive) ||
             path.endsWith(".run", Qt::CaseInsensitive) ||
             path.endsWith(".sh", Qt::CaseInsensitive))
        runExecutable(path);
    else
        openWithDefault(path);
}

// -----------------------------------------------------------------------
// Menú contextual de la vista de archivos
// -----------------------------------------------------------------------
void FileTab::contextMenu(const QPoint &pos)
{
    entryMenu(m_view->indexAt(pos), m_view->viewport()->mapToGlobal(pos));
}

void FileTab::entryMenu(const QModelIndex &idx, const QPoint &globalPosition)
{
    ExplorerMenu menu(this);
    QModelIndex srcIdx = idx.isValid() ? m_filterModel->mapToSource(idx) : QModelIndex();
    QString path = srcIdx.isValid() ? m_fileModel->filePath(srcIdx) : m_currentPath;

    QAction *actRun = nullptr;

    if (idx.isValid()) {
        QAction *actOpen     = menu.addAction("Abrir", "folder");
        QAction *actOpenWith = menu.addAction("Abrir con...", "document");

        // Opción ejecutar para scripts y ejecutables
        QFileInfo fi(path);
        if (fi.suffix() == "sh" || fi.suffix() == "appimage" || fi.suffix() == "run" || fi.isExecutable())
            actRun = menu.addAction("Ejecutar en terminal", "terminal");

        menu.addSeparator();
        QAction *actCopy   = menu.addAction("Copiar", "document");
        QAction *actCut    = menu.addAction("Cortar", "cut");
        QAction *actPaste  = menu.addAction("Pegar", "paste");
        menu.addSeparator();
        QAction *actRename = menu.addAction("Renombrar", "rename");
        QAction *actDelete = menu.addAction("Eliminar (Papelera)", "delete");
        QAction *actDeletePermanent = menu.addAction("Eliminar definitivamente", "delete");
        menu.addSeparator();
        QAction *actMoveTo = menu.addAction("Mover a...", "forward");
        QAction *actProps  = menu.addAction("Propiedades", "gear");
        menu.addSeparator();
        QAction *actTerm   = menu.addAction("Abrir terminal aquí", "terminal");

        QAction *action = menu.exec(globalPosition);
        if (!action) return;

        if      (actRun   && action == actRun)    runInTerminal(path);
        else if (action == actOpen) {
            if (QFileInfo(path).isDir()) setDirectory(path);
            else openWithDefault(path);
        }
        else if (action == actOpenWith) openWithDialog(path);
        else if (action == actCopy)     copySelected();
        else if (action == actCut)      cutSelected();
        else if (action == actPaste)    pasteIntoCurrent();
        else if (action == actRename)   renameSelected();
        else if (action == actDelete)   deleteSelected();
        else if (action == actDeletePermanent) deleteSelectedPermanently();
        else if (action == actMoveTo)   moveToDialog();
        else if (action == actProps)    showPropertiesDialog(path);
        else if (action == actTerm && !openTerminalHere(fi.isDir() ? path : m_currentPath))
            emit statusMessage("No se pudo abrir un terminal en esta carpeta.");
    } else {
        // Menú de fondo (sin selección)
        QAction *actPaste = menu.addAction("Pegar", "paste");
        QAction *actNew   = menu.addAction("Carpeta nueva", "folder");
        QAction *actTerm  = menu.addAction("Abrir terminal aquí", "terminal");
        QAction *action   = menu.exec(globalPosition);
        if (!action) return;
        if      (action == actPaste) pasteIntoCurrent();
        else if (action == actNew)   newFolder();
        else if (action == actTerm && !openTerminalHere(m_currentPath))
            emit statusMessage("No se pudo abrir un terminal en esta carpeta.");
    }
}

// -----------------------------------------------------------------------
// Menú contextual del árbol lateral
// -----------------------------------------------------------------------
void FileTab::onTreeContextMenu(const QPoint &pos)
{
    QTreeWidgetItem *item = m_tree->itemAt(pos);
    if (!item) return;

    QString path = item->data(0, Qt::UserRole).toString();
    ExplorerMenu menu(m_tree);

    if (path == "/media") {
        QAction *actRefresh = menu.addAction("Actualizar dispositivos");
        QAction *action = menu.exec(m_tree->viewport()->mapToGlobal(pos));
        if (action == actRefresh) refreshDevices(item);
    } else if (path.startsWith("/dev/")) {
        handleTreeDeviceMenu(item, path);
    } else {
        QAction *actOpen = menu.addAction("Abrir");
        QAction *actTab  = menu.addAction("Abrir en una pestaña nueva");
        QAction *actWin  = menu.addAction("Abrir en una ventana nueva");
        QAction *action  = menu.exec(m_tree->viewport()->mapToGlobal(pos));
        if (!action) return;
        if      (action == actOpen) setDirectory(path);
        else if (action == actTab)  emit requestOpenPath(path);
        else if (action == actWin)  QProcess::startDetached(QApplication::applicationFilePath(), {path});
    }
}

void FileTab::handleTreeDeviceMenu(QTreeWidgetItem *item, const QString &path)
{
    bool mounted = isDeviceMounted(path);

    ExplorerMenu menu(m_tree);
    QAction *actOpen = menu.addAction("Abrir");
    QAction *actTab  = menu.addAction("Abrir en una pestaña nueva");
    menu.addSeparator();

    QAction *actMount   = nullptr;
    QAction *actUnmount = nullptr;
    if (mounted) {
        actUnmount = menu.addAction("Desmontar");
        actUnmount->setIcon(iconWithFallback(QString(), "media-eject", standardPixmapFor("media-eject")));
    } else {
        actMount = menu.addAction("Montar");
        actMount->setIcon(iconWithFallback(QString(), "media-mount", standardPixmapFor("media-mount")));
    }

    QAction *action = menu.exec(m_tree->viewport()->mapToGlobal(
        m_tree->visualItemRect(item).center()));
    if (!action) return;

    if (action == actOpen) {
        if (mounted || mountDevice(path)) setDirectory(path);
    } else if (action == actTab) {
        if (mounted || mountDevice(path)) emit requestOpenPath(path);
    } else if (actUnmount && action == actUnmount) {
        unmountDevice(path);
        refreshDevices(item->parent());
    } else if (actMount && action == actMount) {
        if (mountDevice(path)) {
            refreshDevices(item->parent());
            emit statusMessage("Dispositivo montado: " + path);
        }
    }
}

// -----------------------------------------------------------------------
// Dispositivos
// -----------------------------------------------------------------------
bool FileTab::isDeviceMounted(const QString &devicePath) const
{
    QFile mounts("/proc/mounts");
    if (!mounts.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;
    QTextStream ts(&mounts);
    while (!ts.atEnd()) {
        if (ts.readLine().contains(devicePath))
            return true;
    }
    return false;
}

bool FileTab::mountDevice(const QString &devicePath)
{
    QString script = "/tmp/mount_script.sh";
    QFile f(script);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
    QTextStream ts(&f);
    ts << "#!/bin/bash\n"
       << "udisksctl mount -b " << devicePath << "\n";
    f.close();
    f.setPermissions(QFileDevice::ExeOwner | QFileDevice::ReadOwner | QFileDevice::WriteOwner);

    QProcess proc;
    proc.start("pkexec", {script});
    proc.waitForFinished(15000);
    f.remove();

    if (proc.exitCode() == 0) {
        emit statusMessage("Dispositivo montado: " + devicePath);
        return true;
    }
    StellarDialogs::warning(this, "Error al montar",
        QString("No se pudo montar %1:\n%2").arg(devicePath,
            QString::fromLocal8Bit(proc.readAllStandardError())));
    return false;
}

void FileTab::unmountDevice(const QString &devicePath)
{
    QString script = "/tmp/unmount_script.sh";
    QFile f(script);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return;
    QTextStream ts(&f);
    ts << "#!/bin/bash\n"
       << "udisksctl unmount -b " << devicePath << "\n";
    f.close();
    f.setPermissions(QFileDevice::ExeOwner | QFileDevice::ReadOwner | QFileDevice::WriteOwner);

    QProcess proc;
    proc.start("pkexec", {script});
    proc.waitForFinished(15000);
    f.remove();

    if (proc.exitCode() == 0)
        emit statusMessage("Dispositivo desmontado: " + devicePath);
    else
        StellarDialogs::warning(this, "Error al desmontar",
            QString::fromLocal8Bit(proc.readAllStandardError()));
}

bool FileTab::mountWithAuth(const QString &devicePath)
{
    if (!StellarDialogs::confirm(this, "Autenticación requerida",
            QString("Se requiere autenticación para acceder al dispositivo:\n%1\n\n"
                    "Este dispositivo requiere permisos de administrador para acceder.")
                .arg(devicePath),
            "Dar permisos", "Cancelar"))
        return false;

    return mountDevice(devicePath);
}

// -----------------------------------------------------------------------
// Operaciones con archivos
// -----------------------------------------------------------------------
void FileTab::newFolder()
{
    const QString name = StellarDialogs::getText(this, "Carpeta nueva", "Nombre:",
        QString(), "folder");
    if (name.isEmpty()) return;
    if (!QDir(m_currentPath).mkdir(name)) {
        StellarDialogs::warning(this, "Error", "No se pudo crear la carpeta.");
    } else {
        refresh();
    }
}

void FileTab::renameSelected()
{
    QStringList paths = selectedPaths();
    if (paths.size() != 1) {
        StellarDialogs::information(this, "Renombrar", "Selecciona un único elemento");
        return;
    }
    QFileInfo fi(paths[0]);
    const QString name = StellarDialogs::getText(this, "Renombrar", "Nuevo nombre:",
        fi.fileName(), "rename");
    if (name.isEmpty() || name == fi.fileName()) return;
    if (!QFile::rename(paths[0], fi.dir().absoluteFilePath(name))) {
        StellarDialogs::warning(this, "Error", "No se pudo renombrar.");
    } else {
        refresh();
    }
}

void FileTab::deleteSelected()
{
    QStringList paths = selectedPaths();
    if (paths.isEmpty()) return;

    if (!StellarDialogs::confirm(this, "Eliminar",
            QString("¿Enviar %1 elemento(s) a la Papelera?").arg(paths.size()),
            "Mover a la Papelera", "Cancelar")) return;

    for (const QString &p : paths) {
        // Mover a la carpeta Trash (equivalente a send2trash)
        QString trashDir = QDir::homePath() + "/.local/share/Trash/files/";
        QString infoDir  = QDir::homePath() + "/.local/share/Trash/info/";
        QDir().mkpath(trashDir);
        QDir().mkpath(infoDir);

        QFileInfo fi(p);
        QString dest = trashDir + fi.fileName();

        // Escribir .trashinfo
        QFile info(infoDir + fi.fileName() + ".trashinfo");
        if (info.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream ts(&info);
            ts << "[Trash Info]\nPath=" << p << "\nDeletionDate="
               << QDateTime::currentDateTime().toString(Qt::ISODate) << "\n";
            info.close();
        }

        if (!QFile::rename(p, dest)) {
            StellarDialogs::warning(this, "Error",
                QString("No se pudo enviar a Papelera:\n%1").arg(p));
        }
    }
    refresh();
}

void FileTab::deleteSelectedPermanently()
{
    const bool inTrash = m_view->model() != m_filterModel;
    const QStringList paths = selectedPaths();
    if (paths.isEmpty()) return;

    if (!StellarDialogs::confirm(this, "Eliminar definitivamente",
            QString("¿Eliminar %1 elemento(s) definitivamente?\n\n"
                    "Esta acción no se puede deshacer.").arg(paths.size()),
            "Eliminar", "Cancelar", true)) return;

    int removed = 0;
    for (const QString &path : paths) {
        if (removePath(path)) {
            ++removed;
            if (inTrash) {
                const QString info = QDir::homePath() + "/.local/share/Trash/info/"
                    + QFileInfo(path).fileName() + ".trashinfo";
                QFile::remove(info);
            }
        } else {
            StellarDialogs::warning(this, "Eliminar definitivamente",
                QString("No se pudo eliminar:\n%1").arg(path));
        }
    }

    if (inTrash) showTrashView();
    else refresh();
    emit statusMessage(QString("Eliminados definitivamente %1 elemento(s)").arg(removed));
}

QStringList FileTab::selectedPaths() const
{
    QStringList result;
    const auto indexes = m_view->selectionModel()->selectedIndexes();

    if (m_view->model() == m_filterModel) {
        for (const QModelIndex &idx : indexes) {
            const QModelIndex src = m_filterModel->mapToSource(idx);
            if (src.isValid())
                result << m_fileModel->filePath(src);
        }
    } else {
        // En la vista de Papelera la ruta real está en la segunda columna.
        QList<int> rows;
        for (const QModelIndex &idx : indexes) {
            if (!rows.contains(idx.row()))
                rows << idx.row();
        }
        for (int row : rows)
            result << m_view->model()->index(row, 1).data().toString();
    }

    result.removeDuplicates();
    return result;
}

void FileTab::selectAll()
{
    if (!m_view->model()) return;
    m_view->selectAll();
}

void FileTab::openSelected()
{
    const auto selected = m_view->selectionModel()->selectedIndexes();
    if (selected.isEmpty()) return;

    const QModelIndex index = selected.first();
    if (m_view->model() == m_filterModel) {
        onDoubleClick(index);
    } else {
        const QString path = m_view->model()->index(index.row(), 1).data().toString();
        if (!path.isEmpty()) openWithDefault(path);
    }
}

void FileTab::copySelected()
{
    putFilesOnClipboard(false);
}

void FileTab::cutSelected()
{
    putFilesOnClipboard(true);
}

void FileTab::putFilesOnClipboard(bool cut)
{
    const QStringList paths = selectedPaths();
    if (paths.isEmpty()) return;

    QList<QUrl> urls;
    QByteArray gnomeData = cut ? "cut" : "copy";
    for (const auto &path : paths) {
        const QUrl url = QUrl::fromLocalFile(path);
        urls.append(url);
        gnomeData += '\n' + url.toEncoded();
    }
    auto *mime = new QMimeData;
    mime->setUrls(urls);
    mime->setData(gnomeFiles, gnomeData);
    mime->setData(kdeCut, cut ? "1" : "0");
    QApplication::clipboard()->setMimeData(mime);
    emit statusMessage((cut ? QStringLiteral("Cortados %1 elemento(s)")
                            : QStringLiteral("Copiados %1 elemento(s)")).arg(paths.size()));
}

void FileTab::pasteIntoCurrent()
{
    auto *clipboard = QApplication::clipboard();
    const auto *mime = clipboard->mimeData();
    if (!mime) return;

    auto urls = mime->urls();
    auto gnomeData = mime->data(gnomeFiles).split('\n');
    const auto operation = gnomeData.takeFirst().trimmed();
    const bool cut = mime->data(kdeCut).trimmed() == "1" || operation == "cut";
    if (urls.isEmpty() && (operation == "cut" || operation == "copy")) {
        for (const auto &line : gnomeData)
            urls.append(QUrl::fromEncoded(line.trimmed()));
    }
    QStringList paths;
    for (const auto &url : urls) {
        if (url.isLocalFile() && QDir::isAbsolutePath(url.toLocalFile()))
            paths.append(url.toLocalFile());
    }
    paths.removeDuplicates();
    if (paths.isEmpty()) return;

    const auto op = cut ? FileOpWorker::Move : FileOpWorker::Copy;

    FileOpWorker *worker = new FileOpWorker(op, paths, m_currentPath, this);

    auto *dlg = new StellarProgressDialog(this,
        (op == FileOpWorker::Move ? "Moviendo…" : "Copiando…"),
        "Preparando la operación…", 0, 100);
    dlg->setAutoClose(true);
    const auto clipboardChanged = std::make_shared<bool>(false);
    connect(clipboard, &QClipboard::dataChanged, dlg, [clipboardChanged] { *clipboardChanged = true; });

    connect(worker, &FileOpWorker::progress,
            dlg, [dlg](int pct, const QString &path){
                dlg->setValue(qMin(99, pct));
                if (!path.isEmpty())
                    dlg->setLabelText(QString("Procesando: %1").arg(QFileInfo(path).fileName()));
            });
    connect(worker, &FileOpWorker::finishedOk,
            dlg, [this, dlg, clipboard, clipboardChanged, cut](){
                if (cut && !*clipboardChanged) clipboard->clear();
                dlg->setValue(100);
                refresh();
            });
    connect(worker, &FileOpWorker::finishedError,
            dlg, [this, dlg](const QString &err){
                dlg->reject();
                refresh();
                StellarDialogs::critical(this, "Error", err);
            });
    connect(worker, &FileOpWorker::finished, dlg, &QObject::deleteLater);
    connect(worker, &FileOpWorker::finished, worker, &QObject::deleteLater);

    worker->start();
    dlg->exec();
}

// -----------------------------------------------------------------------
// Búsqueda
// -----------------------------------------------------------------------
void FileTab::startSearch()
{
    QString term = m_searchEdit->text().trimmed();

    if (term.isEmpty()) {
        m_filterModel->setFilterFixedString(QString());
        emit statusMessage(m_currentPath);
        return;
    }

    m_filterModel->setFilterFixedString(term);
    int count = m_filterModel->rowCount(m_view->rootIndex());
    emit statusMessage(count == 0
        ? QString("Sin resultados para '%1'").arg(term)
        : QString("'%1': %2 resultado(s)").arg(term).arg(count));
}

// -----------------------------------------------------------------------
// Configuración
// -----------------------------------------------------------------------
void FileTab::applySettings()
{
    QSettings settings;
    bool showHidden  = settings.value("show_hidden", false).toBool();
    QString viewMode = settings.value("view_mode", "Iconos grandes").toString();
    m_breadcrumbs->setVisible(qApp->property("theme").toString() != "stellar");
    bool autoExec    = settings.value("auto_exec", false).toBool();
    static_cast<ThemedFileSystemModel *>(m_fileModel)->systemIcons =
        settings.value("system_file_icons", qApp->property("theme").toString() != "stellar").toBool();

    QDir::Filters filters = QDir::AllEntries | QDir::NoDotAndDotDot | QDir::AllDirs;
    if (showHidden) filters |= QDir::Hidden;
    m_fileModel->setFilter(filters);

    if (viewMode == "Iconos") {
        m_view->setViewMode(QListView::IconMode);
        m_view->setIconSize(QSize(48, 48));
        m_view->setGridSize(QSize(80, 80));
        m_view->setSpacing(10);
    } else if (viewMode == "Iconos grandes") {
        m_view->setViewMode(QListView::IconMode);
        m_view->setIconSize(QSize(96, 96));
        m_view->setGridSize(QSize(120, 120));
        m_view->setSpacing(20);
    } else {
        m_view->setViewMode(QListView::ListMode);
        m_view->setIconSize(QSize(16, 16));
        m_view->setGridSize(QSize());
        m_view->setSpacing(0);
    }

    if (autoExec) applyExecPermissions();
    if (m_view->model() == m_filterModel) refresh();
    else showTrashView();
}

void FileTab::applyExecPermissions()
{
    QSettings settings;
    QStringList exts = settings.value("exec_extensions", "sh py bash pl rb")
                               .toString().split(' ', Qt::SkipEmptyParts);
    QDirIterator it(m_currentPath, QDir::Files | QDir::NoDotAndDotDot);
    while (it.hasNext()) {
        it.next();
        QString suffix = it.fileInfo().suffix();
        if (exts.contains(suffix)) {
            QFile::setPermissions(it.filePath(),
                it.fileInfo().permissions()
                | QFileDevice::ExeOwner
                | QFileDevice::ExeGroup
                | QFileDevice::ExeOther);
        }
    }
}

void FileTab::changeIconSize(int value)
{
    m_view->setIconSize(QSize(value, value));
    if (m_view->viewMode() == QListView::IconMode)
        m_view->setGridSize(QSize(value + 66, value + 52));

    QSettings settings;
    settings.setValue("icon_size", value);
}

// -----------------------------------------------------------------------
// Acciones de menú contextual extra
// -----------------------------------------------------------------------
void FileTab::runInTerminal(const QString &path)
{
    QFileInfo fi(path);
    if (!fi.isExecutable()) {
        QFile::setPermissions(path,
            fi.permissions()
            | QFileDevice::ExeOwner
            | QFileDevice::ExeGroup
            | QFileDevice::ExeOther);
    }

    QStringList candidates = {"x-terminal-emulator", "gnome-terminal", "konsole", "xterm"};
    for (const QString &term : candidates) {
        QString found = QStandardPaths::findExecutable(term);
        if (!found.isEmpty()) {
            QProcess::startDetached(found, {"-e",
                QString("bash -c '%1; echo; read -p \"Presione Enter para cerrar...\"'").arg(path)});
            return;
        }
    }
    StellarDialogs::critical(this, "Error", "No se encontró un emulador de terminal.");
}

void FileTab::openWithDialog(const QString &path)
{
    // Obtener tipo MIME con xdg-mime
    QProcess proc;
    proc.start("xdg-mime", {"query", "filetype", path});
    proc.waitForFinished(3000);
    QString mimeType = QString::fromLocal8Bit(proc.readAllStandardOutput()).trimmed();

    // Buscar archivos .desktop
    QStringList desktopDirs = {
        QDir::homePath() + "/.local/share/applications",
        "/usr/share/applications",
        "/usr/local/share/applications"
    };

    struct AppEntry { QString name; QString exec; QString icon; };
    QList<AppEntry> apps;

    for (const QString &ddir : desktopDirs) {
        QDir dir(ddir);
        if (!dir.exists()) continue;
        for (const QFileInfo &f : dir.entryInfoList({"*.desktop"}, QDir::Files)) {
            QFile file(f.absoluteFilePath());
            if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) continue;
            QString content = QString::fromUtf8(file.readAll());
            file.close();
            if (!content.contains("MimeType=")) continue;
            AppEntry e;
            for (const QString &line : content.split('\n')) {
                if (line.startsWith("Name="))    e.name = line.mid(5).trimmed();
                else if (line.startsWith("Exec=")) e.exec = line.mid(5).trimmed();
                else if (line.startsWith("Icon=")) e.icon = line.mid(5).trimmed();
            }
            if (!e.name.isEmpty() && !e.exec.isEmpty())
                apps.append(e);
        }
    }

    // Diálogo
    StellarDialog dialog(this, "Abrir con...", ":/icons/line/document.svg");
    QVBoxLayout *layout = dialog.contentLayout();
    layout->addWidget(new QLabel("Selecciona una aplicación:", &dialog));

    QListWidget *listw = new QListWidget(&dialog);
    for (const AppEntry &a : apps) {
        QListWidgetItem *item = new QListWidgetItem(a.name);
        if (!a.icon.isEmpty())
            item->setIcon(iconWithFallback(QString(), a.icon, QStyle::SP_FileIcon));
        item->setData(Qt::UserRole, a.exec);
        listw->addItem(item);
    }
    layout->addWidget(listw);

    QPushButton *browseBtn = new QPushButton("Buscar otra aplicación...", &dialog);
    layout->addWidget(browseBtn);
    connect(browseBtn, &QPushButton::clicked, &dialog, [&]{
        QString file = StellarDialogs::getOpenFileName(&dialog,
            "Seleccionar aplicación", "/usr/bin");
        if (!file.isEmpty()) {
            QListWidgetItem *item = new QListWidgetItem(file);
            item->setData(Qt::UserRole, file);
            listw->addItem(item);
            listw->setCurrentItem(item);
        }
    });

    QDialogButtonBox *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    if (auto *okButton = buttons->button(QDialogButtonBox::Ok)) {
        okButton->setText("Aceptar");
        okButton->setIcon(QIcon());
    }
    if (auto *cancelButton = buttons->button(QDialogButtonBox::Cancel)) {
        cancelButton->setText("Cancelar");
        cancelButton->setIcon(QIcon());
    }
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);

    dialog.resize(500, 430);

    if (dialog.exec() == QDialog::Accepted && listw->currentItem()) {
        QString cmd = listw->currentItem()->data(Qt::UserRole).toString();
        cmd.replace("%f", path).replace("%F", path);
        // Eliminar parámetros %x restantes
        QStringList args = cmd.split(' ', Qt::SkipEmptyParts);
        args.erase(std::remove_if(args.begin(), args.end(),
            [](const QString &a){ return a.startsWith('%'); }), args.end());
        if (!args.isEmpty())
            QProcess::startDetached(args.takeFirst(), args);
    }
}

void FileTab::moveToDialog()
{
    QStringList paths = selectedPaths();
    if (paths.isEmpty()) {
        StellarDialogs::information(this, "Mover a...",
            "Selecciona al menos un archivo o carpeta.");
        return;
    }

    const QString dest = selectMoveDestination(this, m_currentPath);
    if (dest.isEmpty()) return;

    int moved = 0;
    for (const QString &p : paths) {
        QString target = dest + "/" + QFileInfo(p).fileName();
        if (QFile::rename(p, target)) moved++;
        else StellarDialogs::warning(this, "Error al mover",
            QString("No se pudo mover:\n%1").arg(p));
    }
    refresh();
    emit statusMessage(QString("Movidos %1 elemento(s) a %2").arg(moved).arg(dest));
}

void FileTab::showPropertiesDialog(const QString &path)
{
    QFileInfo fi(path);
    QString size    = fi.isFile() ? humanSize(fi.size()) : "-";
    QString tipo    = fi.isDir() ? "Carpeta" : "Archivo";
    QString modif   = fi.lastModified().toString("yyyy-MM-dd hh:mm:ss");
    QString created = fi.birthTime().toString("yyyy-MM-dd hh:mm:ss");

    QFile::Permissions perms = fi.permissions();
    QString permsStr;
    if (perms & QFileDevice::ReadOwner)  permsStr += "r";
    if (perms & QFileDevice::WriteOwner) permsStr += "w";
    if (perms & QFileDevice::ExeOwner)   permsStr += "x";

    QString msg = QString(
        "<b>Nombre:</b> %1<br>"
        "<b>Ruta:</b> %2<br>"
        "<b>Tipo:</b> %3<br>"
        "<b>Tamaño:</b> %4<br>"
        "<b>Modificado:</b> %5<br>"
        "<b>Creado:</b> %6<br>"
        "<b>Permisos:</b> %7")
        .arg(fi.fileName(), fi.absoluteFilePath(), tipo, size, modif, created, permsStr);

    StellarDialogs::information(this, "Propiedades", msg);
}
