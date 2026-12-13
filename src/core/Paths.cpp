#include <codecairn/Paths.h>

#include <QDir>
#include <QFileInfo>
#include <QCryptographicHash>
#include <QStandardPaths>

namespace {
QString configuredStateDirectory;
}

QString configureStateDirectory(const QString &directory) {
    if (!QDir::isAbsolutePath(directory))
        return "State directory must be an absolute path.";
    configuredStateDirectory = QDir::cleanPath(directory);
    return {};
}

QString defaultStateDirectory() {
    if (!configuredStateDirectory.isEmpty())
        return configuredStateDirectory;
#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
    return QStandardPaths::writableLocation(QStandardPaths::StateLocation);
#else
    const auto data = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return data.isEmpty() ? QString{} : QDir(data).filePath("state");
#endif
}

QString defaultSettingsPath() {
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation))
        .filePath("settings.json");
}

QString canonicalPath(const QString &path) {
    const QFileInfo info(path);
    const auto canonical = info.canonicalFilePath();
    if (!canonical.isEmpty())
        return QDir::cleanPath(canonical);
    auto ancestor = info.absoluteFilePath();
    QStringList missing;
    while (true) {
        const QFileInfo parent(ancestor);
        const auto resolved = parent.canonicalFilePath();
        if (!resolved.isEmpty())
            return QDir::cleanPath(QDir(resolved).filePath(missing.join('/')));
        const auto directory = parent.absolutePath();
        if (directory == ancestor)
            return QDir::cleanPath(info.absoluteFilePath());
        missing.prepend(parent.fileName());
        ancestor = directory;
    }
}

QString nativeLockPath(const QString &path) {
#ifdef Q_OS_WIN
    // QLockFile's Windows cleanup does not add the extended-length prefix itself.
    const auto native =
        QDir::toNativeSeparators(QDir::cleanPath(QFileInfo(path).absoluteFilePath()));
    if (native.startsWith("\\\\?\\"))
        return native;
    if (native.startsWith("\\\\"))
        return "\\\\?\\UNC\\" + native.mid(2);
    return "\\\\?\\" + native;
#else
    return path;
#endif
}

bool pathUnderRoot(const QString &path, const QString &root) {
    if (root.isEmpty() || path.startsWith(":/"))
        return false;
    const auto relative = QDir(canonicalPath(root)).relativeFilePath(canonicalPath(path));
    return relative != ".." && !relative.startsWith("../") && !QDir::isAbsolutePath(relative);
}

QString projectStateDirectory(const QString &root, const QString &stateDirectory,
                              const QString &projectFile) {
    const auto state = stateDirectory.isEmpty() ? defaultStateDirectory() : stateDirectory;
    if (root.isEmpty() || !QDir::isAbsolutePath(root) || state.isEmpty())
        return {};
    const auto identity =
        projectFile.isEmpty() ? canonicalPath(root) : "project:" + canonicalPath(projectFile);
    const auto hash =
        QCryptographicHash::hash(identity.toUtf8(), QCryptographicHash::Sha256).toHex();
    return QDir(state).filePath("workspaces/" + QString::fromLatin1(hash));
}

QString projectConfigurationPath(const QString &root, const QString &projectFile) {
    if (!projectFile.isEmpty())
        return canonicalPath(projectFile);
    const auto directory = projectStateDirectory(root);
    return directory.isEmpty() ? QString{} : QDir(directory).filePath("workspace.json");
}

QString projectCompilationDirectory(const QString &root, const QString &projectFile) {
    const auto directory = projectStateDirectory(root, {}, projectFile);
    return directory.isEmpty() ? QString{} : QDir(directory).filePath("clangd");
}

QString projectIndexPath(const QString &root, const QString &projectFile) {
    const auto directory = projectStateDirectory(root, {}, projectFile);
    return directory.isEmpty() ? QString{} : QDir(directory).filePath("index.sqlite3");
}

QStringList defaultExcludedDirectories() {
    return {".git", ".svn", "build", "node_modules", "target"};
}
