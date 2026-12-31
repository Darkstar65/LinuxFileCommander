#pragma once

#include <QElapsedTimer>
#include <QString>
#include <QStringList>
#include <atomic>
#include <functional>

enum class OverwriteAction
{
    Ask,
    Overwrite,
    OverwriteAll,
    Skip,
    SkipAll,
    Rename,
    RenameAll,
    Cancel
};

struct FileJobCallbacks
{
    std::function<void(int percent, const QString &currentItem)> onProgress;
    std::function<OverwriteAction(const QString &targetFilePath)> onAskOverwrite;
    std::function<bool()> isCancelled;
};

struct FileJobResult
{
    bool success = false;
    bool cancelled = false;
    QString errorMessage;
};

class FileWorker
{
public:
    static FileJobResult copyItems(const QStringList &sourcePaths,
                                   const QString &targetDir,
                                   const FileJobCallbacks &callbacks);

    static FileJobResult moveItems(const QStringList &sourcePaths,
                                   const QString &targetDir,
                                   const FileJobCallbacks &callbacks);

    static FileJobResult deleteItems(const QStringList &targetPaths,
                                     const FileJobCallbacks &callbacks);

    static FileJobResult packArchive(const QStringList &sourcePaths,
                                     const QString &archivePath,
                                     bool includeBaseDir,
                                     const FileJobCallbacks &callbacks);

    static FileJobResult unpackArchive(const QString &archivePath,
                                       const QString &targetDir,
                                       const FileJobCallbacks &callbacks);

private:
    static qint64 calculateTotalBytes(const QStringList &paths, const FileJobCallbacks &callbacks);
    static int countItemsRecursive(const QStringList &paths, const FileJobCallbacks &callbacks);

    static bool copyFileChunked(const QString &srcPath,
                                const QString &dstPath,
                                qint64 &processedBytes,
                                qint64 totalBytes,
                                int &lastPercent,
                                QElapsedTimer &timer,
                                const FileJobCallbacks &callbacks,
                                QString &errorMsg);

    static bool copyRecursive(const QString &srcPath,
                              const QString &dstPath,
                              OverwriteAction &policy,
                              qint64 &processedBytes,
                              qint64 totalBytes,
                              int &lastPercent,
                              QElapsedTimer &timer,
                              const FileJobCallbacks &callbacks,
                              QString &errorMsg);

    static bool deleteRecursive(const QString &path,
                                int &processedCount,
                                int totalCount,
                                int &lastPercent,
                                QElapsedTimer &timer,
                                const FileJobCallbacks &callbacks,
                                QString &errorMsg);

    static QString makeUniquePath(const QString &targetPath);
    static void reportByteProgress(qint64 processedBytes,
                                   qint64 totalBytes,
                                   int &lastPercent,
                                   QElapsedTimer &timer,
                                   const QString &currentName,
                                   const FileJobCallbacks &callbacks,
                                   bool force = false);
};
