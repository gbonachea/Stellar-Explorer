#include "utils.h"
#include <QProcess>
#include <QStandardPaths>
#include <QApplication>
#include <QFile>
#include <QFileIconProvider>
#include <QImage>
#include <QIcon>
#include <QMimeDatabase>
#include <QPainter>
#include <QRegularExpression>
#include <QStyle>
#include <cmath>

namespace {

qreal luminance(const QColor &color)
{
    const auto linear = [](qreal channel) {
        return channel <= 0.04045 ? channel / 12.92
                                 : std::pow((channel + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF())
         + 0.0722 * linear(color.blueF());
}

// Comprueba que el icono exista realmente y que se pueda obtener un pixmap.
// QIcon(":/ruta.png") puede construirse aunque el PNG no se decodifique; por eso
// no basta con isNull(), hay que forzar la lectura del pixmap.
bool iconUsable(const QIcon &icon)
{
    if (icon.isNull())
        return false;

    const QList<QSize> sizes = icon.availableSizes();
    if (sizes.isEmpty())
        return !icon.pixmap(QSize(24, 24)).isNull();

    for (const QSize &s : sizes) {
        if (!icon.pixmap(s).isNull())
            return true;
    }
    return false;
}

} // namespace

QColor accentedColor(const QColor &base, const QColor &accent)
{
    static const QColor defaultAccent("#0078d7");
    static const QColor referenceHighlight("#743ee9");
    if (!accent.isValid() || accent == defaultAccent || base.hslHueF() < 0)
        return base;

    const qreal offset = std::remainder(base.hslHueF() - referenceHighlight.hslHueF(), 1.0);
    const qreal hue = std::fmod(qMax<qreal>(0, accent.hslHueF()) + offset * 0.6 + 1, 1);
    const qreal saturation = base.hslSaturationF() * accent.hslSaturationF();
    // Match the original luminance so light text keeps its contrast even with yellow or green.
    const qreal target = luminance(base);
    qreal low = 0;
    qreal high = 1;
    for (int step = 0; step < 14; ++step) {
        const qreal middle = (low + high) / 2;
        if (luminance(QColor::fromHslF(hue, saturation, middle)) < target)
            low = middle;
        else
            high = middle;
    }
    return QColor::fromHslF(hue, saturation, (low + high) / 2, base.alphaF());
}

QImage tintedSvg(const QString &path, const QColor &accent)
{
    if (!accent.isValid() || accent == QColor("#0078d7")) return QImage(path);
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};

    const QString svg = QString::fromUtf8(file.readAll());
    static const QRegularExpression hexColor("#[0-9a-fA-F]{6}\\b");
    auto matches = hexColor.globalMatch(svg);
    QString tinted;
    qsizetype offset = 0;
    while (matches.hasNext()) {
        const auto match = matches.next();
        tinted += QStringView(svg).mid(offset, match.capturedStart() - offset);
        tinted += accentedColor(QColor(match.captured()), accent).name();
        offset = match.capturedEnd();
    }
    tinted += QStringView(svg).mid(offset);
    return QImage::fromData(tinted.toUtf8(), "SVG");
}

void paintStellarFrame(QPainter &painter, const QRectF &rect, const QImage &image,
                       const QColor &accent, qreal radius)
{
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    QBrush background(accentedColor(QColor("#181749"), accent));
    if (!image.isNull()) {
        background = QBrush(image);
        background.setTransform(QTransform::fromScale(rect.width() / image.width(),
                                                      rect.height() / image.height()));
    }
    painter.setBrush(background);
    painter.setPen(QPen(accentedColor(QColor("#8578d0"), accent), 1));
    painter.drawRoundedRect(rect.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
}

QIcon iconWithFallback(const QString &resourcePath,
                       const QString &themeName,
                       QStyle::StandardPixmap fallback)
{
    // 1) Recurso embebido en el binario (independiente del tema del sistema).
    if (!resourcePath.isEmpty()) {
        QIcon icon(resourcePath);
        if (iconUsable(icon))
            return icon;
    }

    // 2) Icono del tema del sistema (puede faltar en otra distro).
    if (!themeName.isEmpty()) {
        QIcon icon = QIcon::fromTheme(themeName);
        if (iconUsable(icon))
            return icon;
    }

    // 3) Icono estándar del estilo: Qt lo dibuja siempre, sin depender de temas
    //    ni de códecs de imagen externos.
    if (QApplication *app = qobject_cast<QApplication *>(QCoreApplication::instance()))
        return app->style()->standardIcon(fallback);

    return QIcon();
}

QIcon systemFileIcon(const QFileInfo &file)
{
    QStringList names;
    if (file.isDir()) {
        struct FolderIcon { QStandardPaths::StandardLocation location; const char *name; };
        static const FolderIcon folders[] = {
            {QStandardPaths::HomeLocation, "user-home"},
            {QStandardPaths::DesktopLocation, "user-desktop"},
            {QStandardPaths::DocumentsLocation, "folder-documents"},
            {QStandardPaths::DownloadLocation, "folder-download"},
            {QStandardPaths::PicturesLocation, "folder-pictures"},
            {QStandardPaths::MusicLocation, "folder-music"},
            {QStandardPaths::MoviesLocation, "folder-videos"}
        };
        for (const auto &folder : folders) {
            if (file.absoluteFilePath() == QStandardPaths::writableLocation(folder.location)) {
                names.append(QString::fromLatin1(folder.name));
                break;
            }
        }
        names.append("folder");
    } else {
        const auto mime = QMimeDatabase().mimeTypeForFile(file);
        names = {mime.iconName(), mime.genericIconName()};
    }

    for (const auto &name : names) {
        const QIcon icon = QIcon::fromTheme(name);
        if (iconUsable(icon)) return icon;
    }
    const QIcon icon = QFileIconProvider().icon(file);
    if (iconUsable(icon)) return icon;

    return iconWithFallback(
        file.isDir() ? ":/icons/stellar-folder.svg" : ":/icons/line/document.svg", {},
        file.isDir() ? QStyle::SP_DirIcon : QStyle::SP_FileIcon);
}

QString humanSize(qint64 bytes)
{
    const QStringList units = {"B", "KB", "MB", "GB", "TB"};
    double num = static_cast<double>(bytes);
    for (const QString &unit : units) {
        if (num < 1024.0)
            return QString::number(num, 'f', 1) + " " + unit;
        num /= 1024.0;
    }
    return QString::number(num, 'f', 1) + " PB";
}

void openWithDefault(const QString &path)
{
    QProcess::startDetached("xdg-open", {path});
}

void runExecutable(const QString &path)
{
    QProcess::startDetached(path, {});
}

