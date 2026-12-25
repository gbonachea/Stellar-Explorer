#pragma once
#include <QString>
#include <QDir>
#include <QIcon>
#include <QStyle>

class QImage;
class QPainter;

// Convierte bytes a representación legible (B, KB, MB, GB...)
QString humanSize(qint64 bytes);

// Abre un archivo/directorio con la aplicación predeterminada del sistema (xdg-open)
void openWithDefault(const QString &path);

// Ejecuta un archivo ejecutable
void runExecutable(const QString &path);

// Abre una terminal en el directorio dado
bool openTerminalHere(const QString &directory);

// Devuelve un icono garantizado, intentando en orden:
//   1. El recurso embebido en el binario (resourcePath, p.ej. ":/icons/copiar.png")
//   2. El icono del tema del sistema (themeName, p.ej. "edit-copy")
//   3. Un icono estándar del estilo (fallback), que Qt siempre puede dibujar.
// Sirve para que la interfaz no se quede sin iconos en distros donde falte el
// tema del sistema o no se puedan decodificar los PNG en tiempo de ejecución.
QIcon iconWithFallback(const QString &resourcePath,
                       const QString &themeName = QString(),
                       QStyle::StandardPixmap fallback = QStyle::SP_FileIcon);

// Resuelve los iconos de archivos y carpetas del tema de escritorio.
QIcon systemFileIcon(const QFileInfo &file);

// Recolorea un tono Estelar conservando su luminosidad y transparencia.
QColor accentedColor(const QColor &base, const QColor &accent);
QImage tintedSvg(const QString &path, const QColor &accent);
void paintStellarFrame(QPainter &painter, const QRectF &rect, const QImage &image,
                       const QColor &accent, qreal radius);
