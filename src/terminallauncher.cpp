#include "utils.h"

#include <QCoreApplication>
#include <QDirIterator>
#include <QFile>
#include <QHash>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTextStream>

namespace {

using DesktopEntry = QHash<QString, QString>;

DesktopEntry readGroup(const QString &path, const QString &group)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return {};

    DesktopEntry fields;
    QTextStream stream(&file);
    bool inGroup = false;
    while (!stream.atEnd()) {
        const QString line = stream.readLine().trimmed();
        if (line.startsWith('[')) {
            if (inGroup) break;
            inGroup = line == group;
        } else if (inGroup && !line.startsWith('#')) {
            const qsizetype equals = line.indexOf('=');
            if (equals > 0) fields.insert(line.left(equals), line.mid(equals + 1));
        }
    }
    return fields;
}

QStringList desktopCommand(const DesktopEntry &entry)
{
    if (entry.value("Type") != "Application" || entry.value("Hidden") == "true")
        return {};
    const QString tryExec = entry.value("TryExec");
    if (!tryExec.isEmpty() && QStandardPaths::findExecutable(tryExec).isEmpty())
        return {};

    static const QRegularExpression fieldCode("(?<!%)%[fFuUdDnNickvm]");
    QStringList command = QProcess::splitCommand(entry.value("Exec"));
    command.removeIf([&](const QString &arg) { return arg.contains(fieldCode); });
    for (auto &arg : command) arg.replace("%%", "%");
    return command;
}

QStringList desktopCommand(const QString &id)
{
    if (id.isEmpty()) return {};
    const QString path = QStandardPaths::locate(QStandardPaths::ApplicationsLocation,
        id.endsWith(".desktop") ? id : id + ".desktop");
    return path.isEmpty() ? QStringList() : desktopCommand(readGroup(path, "[Desktop Entry]"));
}

QProcessEnvironment externalEnvironment()
{
    auto environment = QProcessEnvironment::systemEnvironment();
    const QString bundle = QCoreApplication::applicationDirPath();
    const QHash<QString, QString> paths = {
        {"LD_LIBRARY_PATH", "/lib"},
        {"QT_PLUGIN_PATH", "/plugins"},
        {"QT_QPA_PLATFORM_PLUGIN_PATH", "/plugins/platforms"}
    };
    // Evitar cargar las bibliotecas del portable en el terminal del sistema.
    for (auto it = paths.cbegin(); it != paths.cend(); ++it) {
        QStringList entries = environment.value(it.key()).split(':', Qt::SkipEmptyParts);
        if (entries.removeAll(bundle + it.value()) == 0) continue;
        if (entries.isEmpty()) environment.remove(it.key());
        else environment.insert(it.key(), entries.join(':'));
    }
    return environment;
}

bool launchTerminal(QStringList command, const QString &directory,
                    const QProcessEnvironment &environment, bool stellar = false)
{
    if (command.isEmpty()) return false;
    const QString executable = QStandardPaths::findExecutable(command.takeFirst());
    if (executable.isEmpty()) return false;

    // Algunos terminales delegan en un servidor y necesitan la ruta como argumento.
    static const QHash<QString, QString> directoryOption = {
        {"konsole", "--workdir"}, {"qterminal", "--workdir"}, {"kitty", "--directory"},
        {"gnome-terminal", "--working-directory"}, {"xfce4-terminal", "--working-directory"},
        {"mate-terminal", "--working-directory"}, {"lxterminal", "--working-directory"},
        {"terminator", "--working-directory"}, {"tilix", "--working-directory"},
        {"alacritty", "--working-directory"}, {"foot", "--working-directory"},
        {"ghostty", "--working-directory"}
    };
    const QFileInfo program(executable);
    const QString requestedName = program.fileName();
    const QString name = directoryOption.contains(requestedName) ? requestedName
        : QFileInfo(program.canonicalFilePath()).fileName();
    if (stellar || name.compare("StellarTerminal", Qt::CaseInsensitive) == 0 || name == "stellar-terminal") {
        command << "--working-directory" << directory;
    } else if (directoryOption.contains(name)) {
        command << directoryOption.value(name) << directory;
    } else if (name == "wezterm" && command.isEmpty()) {
        command << "start" << "--cwd" << directory;
    }

    QProcess process;
    process.setProgram(executable);
    process.setArguments(command);
    process.setWorkingDirectory(directory);
    process.setProcessEnvironment(environment);
    return process.startDetached();
}

QStringList desktopTerminal(const QString &desktop, const QProcessEnvironment &environment)
{
    if (desktop.contains("KDE", Qt::CaseInsensitive)) {
        const QString config = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
        const auto kde = readGroup(config + "/kdeglobals", "[General]");
        const QStringList command = QProcess::splitCommand(kde.value("TerminalApplication"));
        if (!command.isEmpty() && !QStandardPaths::findExecutable(command.first()).isEmpty())
            return command;
        return desktopCommand(kde.value("TerminalService"));
    }

    QString schema;
    if (desktop.contains("MATE", Qt::CaseInsensitive))
        schema = "org.mate.applications-terminal";
    else if (desktop.contains("GNOME", Qt::CaseInsensitive)
             || desktop.contains("Cinnamon", Qt::CaseInsensitive)
             || desktop.contains("Unity", Qt::CaseInsensitive))
        schema = "org.gnome.desktop.default-applications.terminal";
    if (schema.isEmpty()) return {};

    QProcess settings;
    settings.setProcessEnvironment(environment);
    settings.start("gsettings", {"get", schema, "exec"});
    if (!settings.waitForFinished(700) || settings.exitCode() != 0) return {};
    QString command = QString::fromUtf8(settings.readAllStandardOutput()).trimmed();
    if (command.startsWith('\'') && command.endsWith('\'')) command = command.mid(1, command.size() - 2);
    return QProcess::splitCommand(command);
}

} // namespace

bool openTerminalHere(const QString &directory)
{
    const QFileInfo folder(directory);
    if (!folder.isDir()) return false;
    const QString path = folder.absoluteFilePath();
    const auto environment = externalEnvironment();
    const auto start = [&](const QStringList &command, bool stellar = false) {
        return launchTerminal(command, path, environment, stellar);
    };

    for (const auto *program : {"StellarTerminal", "stellar-terminal"})
        if (start({program}, true)) return true;
    for (const auto *id : {"stellar-terminal.desktop", "StellarTerminal.desktop"})
        if (start(desktopCommand(QString::fromLatin1(id)), true)) return true;

    const QString desktop = environment.value("XDG_CURRENT_DESKTOP");
    if (start(desktopTerminal(desktop, environment))) return true;
    if (desktop.contains("XFCE", Qt::CaseInsensitive)
        && start({"exo-open", "--working-directory", path, "--launch", "TerminalEmulator"}))
        return true;

    for (const auto *program : {"xdg-terminal-exec", "x-terminal-emulator",
                                "konsole", "gnome-terminal", "xfce4-terminal", "mate-terminal",
                                "kitty", "alacritty", "wezterm", "foot", "ghostty", "tilix",
                                "terminator", "lxterminal", "qterminal", "xterm"}) {
        if (start({program})) return true;
    }

    for (const auto &location : QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation)) {
        QDirIterator files(location, {"*.desktop"}, QDir::Files);
        while (files.hasNext()) {
            const DesktopEntry entry = readGroup(files.next(), "[Desktop Entry]");
            if (entry.value("Categories").split(';').contains("TerminalEmulator")
                && start(desktopCommand(entry)))
                return true;
        }
    }
    return false;
}
