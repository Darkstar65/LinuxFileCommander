#include "FileWorker.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QObject>
#include <QProcess>
#include <unistd.h>

static bool isCancelled(const FileJobCallbacks &callbacks)
{
    return callbacks.isCancelled && callbacks.isCancelled();
}

void FileWorker::reportByteProgress(qint64 processedBytes,
                                    qint64 totalBytes,
                                    int &lastPercent,
                                    QElapsedTimer &timer,
                                    const QString &currentName,
                                    const FileJobCallbacks &callbacks,
                                    bool force)
{
    if (!callbacks.onProgress || totalBytes <= 0)
    {
        return;
    }

    int percent = static_cast<int>((processedBytes * 100) / totalBytes);
    percent = qBound(0, percent, 100);

    if (force || percent != lastPercent || !timer.isValid() || timer.elapsed() >= 80)
    {
        lastPercent = percent;
        timer.restart();
        callbacks.onProgress(percent, currentName);
    }
}

qint64 FileWorker::calculateTotalBytes(const QStringList &paths, const FileJobCallbacks &callbacks)
{
    qint64 total = 0;
    for (const QString &p : paths)
    {
        if (isCancelled(callbacks))
        {
            break;
        }

        QFileInfo info(p);
        if (!info.exists() && !info.isSymLink())
        {
            continue;
        }

        if (info.isSymLink())
        {
            total += 1;
        }
        else if (info.isDir())
        {
            QDirIterator it(p,
                            QDir::Files | QDir::Hidden | QDir::System,
                            QDirIterator::Subdirectories);
            while (it.hasNext())
            {
                if (isCancelled(callbacks))
                {
                    break;
                }
                it.next();
                QFileInfo fi = it.fileInfo();
                total += fi.isSymLink() ? 1 : qMax<qint64>(1, fi.size());
            }
        }
        else
        {
            total += qMax<qint64>(1, info.size());
        }
    }
    return qMax<qint64>(1, total);
}

int FileWorker::countItemsRecursive(const QStringList &paths, const FileJobCallbacks &callbacks)
{
    int count = 0;
    for (const QString &p : paths)
    {
        if (isCancelled(callbacks))
        {
            break;
        }

        QFileInfo info(p);
        if (!info.exists() && !info.isSymLink())
        {
            continue;
        }

        count++;
        if (info.isDir() && !info.isSymLink())
        {
            QDirIterator it(p,
                            QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                            QDirIterator::Subdirectories);
            while (it.hasNext())
            {
                if (isCancelled(callbacks))
                {
                    break;
                }
                it.next();
                count++;
            }
        }
    }
    return qMax(1, count);
}

QString FileWorker::makeUniquePath(const QString &targetPath)
{
    QFileInfo info(targetPath);
    QDir dir = info.dir();
    QString base = info.completeBaseName();
    QString ext = info.suffix();

    int counter = 1;
    QString candidate;
    do
    {
        if (ext.isEmpty())
        {
            candidate = dir.filePath(QString("%1 (%2)").arg(base).arg(counter));
        }
        else
        {
            candidate = dir.filePath(QString("%1 (%2).%3").arg(base).arg(counter).arg(ext));
        }
        counter++;
    } while (QFileInfo::exists(candidate) || QFileInfo(candidate).isSymLink());

    return candidate;
}

bool FileWorker::copyFileChunked(const QString &srcPath,
                                 const QString &dstPath,
                                 qint64 &processedBytes,
                                 qint64 totalBytes,
                                 int &lastPercent,
                                 QElapsedTimer &timer,
                                 const FileJobCallbacks &callbacks,
                                 QString &errorMsg)
{
    QFileInfo srcInfo(srcPath);
    if (srcInfo.isSymLink())
    {
        QString linkTarget = QFile::symLinkTarget(srcPath);
        if (!QFile::link(linkTarget, dstPath))
        {
            errorMsg = QObject::tr("Symlink konnte nicht erstellt werden: %1").arg(dstPath);
            return false;
        }
        processedBytes += 1;
        reportByteProgress(processedBytes, totalBytes, lastPercent, timer, srcInfo.fileName(), callbacks);
        return true;
    }

    QFile srcFile(srcPath);
    if (!srcFile.open(QIODevice::ReadOnly))
    {
        errorMsg = QObject::tr("Quelldatei konnte nicht geöffnet werden: %1").arg(srcPath);
        return false;
    }

    QFile dstFile(dstPath);
    if (!dstFile.open(QIODevice::WriteOnly | QIODevice::Truncate))
    {
        srcFile.close();
        errorMsg = QObject::tr("Zieldatei konnte nicht erstellt werden: %1").arg(dstPath);
        return false;
    }

    if (srcInfo.size() == 0)
    {
        dstFile.close();
        srcFile.close();
        QFile::setPermissions(dstPath, QFile::permissions(srcPath));
        processedBytes += 1;
        reportByteProgress(processedBytes, totalBytes, lastPercent, timer, srcInfo.fileName(), callbacks);
        return true;
    }

    const qint64 bufferSize = 512 * 1024;
    const qint64 syncInterval = 8 * 1024 * 1024;
    qint64 bytesSinceSync = 0;

    QByteArray buffer;
    buffer.resize(bufferSize);

    while (!srcFile.atEnd())
    {
        if (isCancelled(callbacks))
        {
            dstFile.close();
            QFile::remove(dstPath);
            srcFile.close();
            errorMsg = QObject::tr("Vorgang abgebrochen.");
            return false;
        }

        qint64 bytesRead = srcFile.read(buffer.data(), bufferSize);
        if (bytesRead < 0)
        {
            dstFile.close();
            QFile::remove(dstPath);
            srcFile.close();
            errorMsg = QObject::tr("Lesefehler bei Datei: %1").arg(srcPath);
            return false;
        }
        if (bytesRead == 0)
        {
            break;
        }

        qint64 bytesWritten = dstFile.write(buffer.constData(), bytesRead);
        if (bytesWritten != bytesRead)
        {
            dstFile.close();
            QFile::remove(dstPath);
            srcFile.close();
            errorMsg = QObject::tr("Schreibfehler bei Datei: %1").arg(dstPath);
            return false;
        }

        bytesSinceSync += bytesWritten;
        if (bytesSinceSync >= syncInterval)
        {
            dstFile.flush();
            if (dstFile.handle() >= 0)
            {
                ::fdatasync(dstFile.handle());
            }
            bytesSinceSync = 0;
        }

        processedBytes += bytesWritten;
        reportByteProgress(processedBytes, totalBytes, lastPercent, timer, srcInfo.fileName(), callbacks);
    }

    dstFile.flush();
    if (dstFile.handle() >= 0)
    {
        ::fdatasync(dstFile.handle());
    }
    dstFile.close();
    srcFile.close();

    QFile::setPermissions(dstPath, QFile::permissions(srcPath));
    return true;
}

bool FileWorker::copyRecursive(const QString &srcPath,
                               const QString &dstPath,
                               OverwriteAction &policy,
                               qint64 &processedBytes,
                               qint64 totalBytes,
                               int &lastPercent,
                               QElapsedTimer &timer,
                               const FileJobCallbacks &callbacks,
                               QString &errorMsg)
{
    if (isCancelled(callbacks))
    {
        errorMsg = QObject::tr("Vorgang abgebrochen.");
        return false;
    }

    QFileInfo srcInfo(srcPath);
    if (!srcInfo.exists() && !srcInfo.isSymLink())
    {
        errorMsg = QObject::tr("Quelle existiert nicht: %1").arg(srcPath);
        return false;
    }

    if (srcInfo.isDir() && !srcInfo.isSymLink())
    {
        QDir dstDir(dstPath);
        if (!dstDir.exists() && !dstDir.mkpath("."))
        {
            errorMsg = QObject::tr("Zielverzeichnis konnte nicht erstellt werden: %1").arg(dstPath);
            return false;
        }

        QDir srcDir(srcPath);
        const QFileInfoList entries = srcDir.entryInfoList(
            QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
            QDir::DirsFirst | QDir::Name);

        for (const QFileInfo &entry : entries)
        {
            if (isCancelled(callbacks))
            {
                errorMsg = QObject::tr("Vorgang abgebrochen.");
                return false;
            }

            QString childSrc = entry.absoluteFilePath();
            QString childDst = dstDir.filePath(entry.fileName());
            if (!copyRecursive(childSrc, childDst, policy, processedBytes, totalBytes, lastPercent, timer, callbacks, errorMsg))
            {
                return false;
            }
        }
        return true;
    }

    QString finalDst = dstPath;
    QFileInfo dstInfo(finalDst);
    if (dstInfo.exists() || dstInfo.isSymLink())
    {
        if (srcInfo.canonicalFilePath() == dstInfo.canonicalFilePath() && !srcInfo.isSymLink())
        {
            processedBytes += qMax<qint64>(1, srcInfo.size());
            reportByteProgress(processedBytes, totalBytes, lastPercent, timer, srcInfo.fileName(), callbacks);
            return true;
        }

        OverwriteAction decision = policy;
        if (decision == OverwriteAction::Ask)
        {
            if (callbacks.onAskOverwrite)
            {
                decision = callbacks.onAskOverwrite(finalDst);
            }
            else
            {
                decision = OverwriteAction::Skip;
            }

            if (decision == OverwriteAction::OverwriteAll)
            {
                policy = OverwriteAction::OverwriteAll;
            }
            else if (decision == OverwriteAction::SkipAll)
            {
                policy = OverwriteAction::SkipAll;
            }
            else if (decision == OverwriteAction::RenameAll)
            {
                policy = OverwriteAction::RenameAll;
            }
        }
        if (decision == OverwriteAction::Cancel)
        {
            errorMsg = QObject::tr("Vorgang abgebrochen.");
            return false;
        }
        if (decision == OverwriteAction::Skip || decision == OverwriteAction::SkipAll)
        {
            processedBytes += srcInfo.isSymLink() ? 1 : qMax(1, srcInfo.size());
            reportByteProgress(processedBytes, totalBytes, lastPercent, timer, srcInfo.fileName(), callbacks);
            return true;
        }
        if (decision == OverwriteAction::Rename || decision == OverwriteAction::RenameAll)
        {
            finalDst = makeUniquePath(finalDst);
        }
        else if (decision == OverwriteAction::Overwrite || decision == OverwriteAction::OverwriteAll)
        {
            if (dstInfo.isDir() && !dstInfo.isSymLink())
            {
                QDir(finalDst).removeRecursively();
            }
            else
            {
                QFile::remove(finalDst);
            }
        }
    }
    return copyFileChunked(srcPath, finalDst, processedBytes, totalBytes, lastPercent, timer, callbacks, errorMsg);
}
FileJobResult FileWorker::copyItems(const QStringList &sourcePaths,
                                    const QString &targetDir,
                                    const FileJobCallbacks &callbacks)
{
    FileJobResult res;
    QString errorMsg;
    QDir dstRoot(targetDir);
    if (!dstRoot.exists() && !dstRoot.mkpath("."))
    {
        res.errorMessage = QObject::tr("Zielverzeichnis konnte nicht erstellt werden: %1").arg(targetDir);
        return res;
    }
    qint64 totalBytes = calculateTotalBytes(sourcePaths, callbacks);
    qint64 processedBytes = 0;
    int lastPercent = -1;
    QElapsedTimer timer;
    timer.start();
    OverwriteAction policy = OverwriteAction::Ask;
    for (const QString &src : sourcePaths)
    {
        if (isCancelled(callbacks))
        {
            res.cancelled = true;
            res.errorMessage = QObject::tr("Vorgang abgebrochen.");
            return res;
        }
        QFileInfo info(src);
        QString dstPath = dstRoot.filePath(info.fileName());
        if (!copyRecursive(src, dstPath, policy, processedBytes, totalBytes, lastPercent, timer, callbacks, errorMsg))
        {
            res.cancelled = isCancelled(callbacks);
            res.errorMessage = errorMsg;
            return res;
        }
    }
    reportByteProgress(totalBytes, totalBytes, lastPercent, timer, QString(), callbacks, true);
    res.success = true;
    return res;
}
FileJobResult FileWorker::moveItems(const QStringList &sourcePaths,
                                    const QString &targetDir,
                                    const FileJobCallbacks &callbacks)
{
    FileJobResult res;
    QString errorMsg;
    QDir dstRoot(targetDir);
    if (!dstRoot.exists() && !dstRoot.mkpath("."))
    {
        res.errorMessage = QObject::tr("Zielverzeichnis konnte nicht erstellt werden: %1").arg(targetDir);
        return res;
    }
    qint64 totalBytes = calculateTotalBytes(sourcePaths, callbacks);
    qint64 processedBytes = 0;
    int lastPercent = -1;
    QElapsedTimer timer;
    timer.start();
    OverwriteAction policy = OverwriteAction::Ask;
    for (const QString &src : sourcePaths)
    {
        if (isCancelled(callbacks))
        {
            res.cancelled = true;
            res.errorMessage = QObject::tr("Vorgang abgebrochen.");
            return res;
        }
        QFileInfo srcInfo(src);
        QString dstPath = dstRoot.filePath(srcInfo.fileName());
        QFileInfo dstInfo(dstPath);
        if (!dstInfo.exists() && !dstInfo.isSymLink() && QFile::rename(src, dstPath))
        {
            processedBytes += srcInfo.isSymLink() ? 1 : qMax(1, srcInfo.size());
            reportByteProgress(processedBytes, totalBytes, lastPercent, timer, srcInfo.fileName(), callbacks);
            continue;
        }
        if (!copyRecursive(src, dstPath, policy, processedBytes, totalBytes, lastPercent, timer, callbacks, errorMsg))
        {
            res.cancelled = isCancelled(callbacks);
            res.errorMessage = errorMsg;
            return res;
        }
        if (srcInfo.isDir() && !srcInfo.isSymLink())
        {
            if (!QDir(src).removeRecursively())
            {
                res.errorMessage = QObject::tr("Quellverzeichnis konnte nach Verschieben nicht entfernt werden: %1").arg(src);
                return res;
            }
        }
        else
        {
            if (!QFile::remove(src))
            {
                res.errorMessage = QObject::tr("Quelldatei konnte nach Verschieben nicht entfernt werden: %1").arg(src);
                return res;
            }
        }
    }
    reportByteProgress(totalBytes, totalBytes, lastPercent, timer, QString(), callbacks, true);
    res.success = true;
    return res;
}
bool FileWorker::deleteRecursive(const QString &path,
                                 int &processedCount,
                                 int totalCount,
                                 int &lastPercent,
                                 QElapsedTimer &timer,
                                 const FileJobCallbacks &callbacks,
                                 QString &errorMsg)
{
    if (isCancelled(callbacks))
    {
        errorMsg = QObject::tr("Vorgang abgebrochen.");
        return false;
    }
    QFileInfo info(path);
    if (!info.exists() && !info.isSymLink())
    {
        return true;
    }
    if (info.isDir() && !info.isSymLink())
    {
        QDir dir(path);
        const QFileInfoList entries = dir.entryInfoList(
            QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
        for (const QFileInfo &entry : entries)
        {
            if (!deleteRecursive(entry.absoluteFilePath(), processedCount, totalCount, lastPercent, timer, callbacks, errorMsg))
            {
                return false;
            }
        }
        if (!dir.rmdir(path))
        {
            errorMsg = QObject::tr("Verzeichnis konnte nicht gelöscht werden: %1").arg(path);
            return false;
        }
    }
    else
    {
        if (!QFile::remove(path))
        {
            errorMsg = QObject::tr("Datei konnte nicht gelöscht werden: %1").arg(path);
            return false;
        }
    }
    processedCount++;
    reportByteProgress(processedCount, totalCount, lastPercent, timer, info.fileName(), callbacks);
    return true;
}
FileJobResult FileWorker::deleteItems(const QStringList &targetPaths,
                                      const FileJobCallbacks &callbacks)
{
    FileJobResult res;
    QString errorMsg;
    int totalCount = countItemsRecursive(targetPaths, callbacks);
    int processedCount = 0;
    int lastPercent = -1;
    QElapsedTimer timer;
    timer.start();
    for (const QString &path : targetPaths)
    {
        if (!deleteRecursive(path, processedCount, totalCount, lastPercent, timer, callbacks, errorMsg))
        {
            res.cancelled = isCancelled(callbacks);
            res.errorMessage = errorMsg;
            return res;
        }
    }
    reportByteProgress(totalCount, totalCount, lastPercent, timer, QString(), callbacks, true);
    res.success = true;
    return res;
}
FileJobResult FileWorker::packArchive(const QStringList &sourcePaths,
                                      const QString &archivePath,
                                      bool includeBaseDir,
                                      const FileJobCallbacks &callbacks)
{
    FileJobResult res;
    if (sourcePaths.isEmpty())
    {
        res.errorMessage = QObject::tr("Keine Dateien zum Packen ausgewählt.");
        return res;
    }

    int totalFiles = countItemsRecursive(sourcePaths, callbacks);
    int packedFiles = 0;
    int lastPercent = 5;

    if (callbacks.onProgress)
    {
        callbacks.onProgress(lastPercent, QFileInfo(archivePath).fileName());
    }

    QFileInfo firstInfo(sourcePaths.first());
    QString workDir = firstInfo.absolutePath();
    QStringList relNames;
    for (const QString &p : sourcePaths)
    {
        relNames.append(QFileInfo(p).fileName());
    }

    QProcess proc;
    proc.setWorkingDirectory(workDir);
    proc.setProcessChannelMode(QProcess::SeparateChannels);

    QString lower = archivePath.toLower();
    if (lower.endsWith(".zip"))
    {
        QStringList args;
        args << "-r" << archivePath;
        if (!includeBaseDir && sourcePaths.size() == 1 && firstInfo.isDir())
        {
            proc.setWorkingDirectory(firstInfo.absoluteFilePath());
            args << ".";
        }
        else
        {
            args << relNames;
        }
        proc.start("zip", args);
    }
    else
    {
        QStringList args;
        args << "-czvf" << archivePath;
        if (!includeBaseDir && sourcePaths.size() == 1 && firstInfo.isDir())
        {
            args << "-C" << firstInfo.absoluteFilePath() << ".";
        }
        else
        {
            args << relNames;
        }
        proc.start("tar", args);
    }

    if (!proc.waitForStarted())
    {
        res.errorMessage = QObject::tr("Pack-Programm konnte nicht gestartet werden.");
        return res;
    }

    qint64 totalBytes = calculateTotalBytes(sourcePaths, callbacks);
    QDir targetArchiveDir = QFileInfo(archivePath).dir();
    qint64 estimatedCompressedTotal = qMax<qint64>(1, static_cast<qint64>(totalBytes * 0.75));

    while (!proc.waitForFinished(100))
    {
        if (isCancelled(callbacks))
        {
            proc.kill();
            proc.waitForFinished(-1);
            QFile::remove(archivePath);
            res.cancelled = true;
            res.errorMessage = QObject::tr("Vorgang abgebrochen.");
            return res;
        }

        // Aktuelle Größe der Zieldatei oder der temporären zip-Datei (ziXXXXXX) messen
        qint64 writtenArchiveBytes = QFileInfo(archivePath).size();
        if (writtenArchiveBytes == 0 && lower.endsWith(".zip"))
        {
            const QFileInfoList tempFiles = targetArchiveDir.entryInfoList(
                {"zi*"}, QDir::Files | QDir::Hidden, QDir::Time);
            if (!tempFiles.isEmpty())
            {
                writtenArchiveBytes = tempFiles.first().size();
            }
        }

        if (writtenArchiveBytes > 0 && callbacks.onProgress)
        {
            int estPercent = 2 + static_cast<int>((writtenArchiveBytes * 95) / estimatedCompressedTotal);
            estPercent = qBound(2, estPercent, 97);
            if (estPercent > lastPercent)
            {
                lastPercent = estPercent;
                callbacks.onProgress(estPercent, QFileInfo(archivePath).fileName());
            }
        }
    }
    proc.waitForFinished(-1);

    if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0)
    {
        res.errorMessage = QString::fromLocal8Bit(proc.readAllStandardError()).trimmed();
        if (res.errorMessage.isEmpty())
        {
            res.errorMessage = QObject::tr("Fehler beim Erstellen des Archivs.");
        }
        return res;
    }

    if (callbacks.onProgress)
    {
        callbacks.onProgress(100, QFileInfo(archivePath).fileName());
    }
    res.success = true;
    return res;
}

/*
FileJobResult FileWorker::unpackArchive(const QString &archivePath,
                                        const QString &targetDir,
                                        const FileJobCallbacks &callbacks)
{
    FileJobResult res;
    QDir dir(targetDir);
    if (!dir.exists() && !dir.mkpath("."))
    {
        res.errorMessage = QObject::tr("Zielverzeichnis konnte nicht erstellt werden.");
        return res;
    }

    int lastPercent = 5;
    if (callbacks.onProgress)
    {
        callbacks.onProgress(lastPercent, QFileInfo(archivePath).fileName());
    }

    qint64 archiveSize = qMax<qint64>(1, QFileInfo(archivePath).size());
    int unpackedLines = 0;

    QProcess proc;
    proc.setProcessChannelMode(QProcess::SeparateChannels);

    QString lower = archivePath.toLower();
    if (lower.endsWith(".zip"))
    {
        proc.start("unzip", {"-o", archivePath, "-d", targetDir});
    }
    else if (lower.endsWith(".7z"))
    {
        proc.start("7z", {"x", "-y", "-bb1", QString("-o%1").arg(targetDir), archivePath});
    }
    else
    {
        proc.start("tar", {"-xvf", archivePath, "-C", targetDir});
    }

    if (!proc.waitForStarted())
    {
        res.errorMessage = QObject::tr("Entpack-Programm konnte nicht gestartet werden.");
        return res;
    }

    while (!proc.waitForFinished(100))
    {
        if (isCancelled(callbacks))
        {
            proc.kill();
            proc.waitForFinished(-1);
            res.cancelled = true;
            res.errorMessage = QObject::tr("Vorgang abgebrochen.");
            return res;
        }

        QByteArray out = proc.readAllStandardOutput();
        if (!out.isEmpty())
        {
            unpackedLines += out.count('\n');
            // Kombinierter Fortschritt aus Zeilenanzahl und Archivegröße
            int estPercent = 5 + static_cast<int>((unpackedLines * 90) / qMax<qint64>(20, archiveSize / 65536));
            estPercent = qBound(5, estPercent, 95);
            if (estPercent > lastPercent && callbacks.onProgress)
            {
                lastPercent = estPercent;
                callbacks.onProgress(estPercent, QFileInfo(archivePath).fileName());
            }
        }
        proc.waitForFinished(-1);
    }

    if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0)
    {
        res.errorMessage = QString::fromLocal8Bit(proc.readAllStandardError()).trimmed();
        if (res.errorMessage.isEmpty())
        {
            res.errorMessage = QObject::tr("Fehler beim Entpacken des Archivs.");
        }
        return res;
    }

    if (callbacks.onProgress)
    {
        callbacks.onProgress(100, QFileInfo(archivePath).fileName());
    }
    res.success = true;
    return res;
}*/

FileJobResult FileWorker::unpackArchive(const QString &archivePath,
                                        const QString &targetDir,
                                        const FileJobCallbacks &callbacks)
{
    FileJobResult res;
    QDir dir(targetDir);
    if (!dir.exists() && !dir.mkpath("."))
    {
        res.errorMessage = QObject::tr("Zielverzeichnis konnte nicht erstellt werden.");
        return res;
    }

    int lastPercent = 5;
    if (callbacks.onProgress)
    {
        callbacks.onProgress(lastPercent, QFileInfo(archivePath).fileName());
    }

    QString lower = archivePath.toLower();

    // 1. Anzahl der Einträge im Archiv blitzschnell ermitteln
    int totalEntries = 0;
    {
        QProcess listProc;
        if (lower.endsWith(".zip"))
        {
            listProc.start("unzip", {"-Z1", archivePath});
        }
        else if (lower.endsWith(".7z"))
        {
            listProc.start("7z", {"l", "-ba", archivePath});
        }
        else
        {
            listProc.start("tar", {"-tf", archivePath});
        }

        if (listProc.waitForStarted(1000) && listProc.waitForFinished(3000))
        {
            totalEntries = listProc.readAllStandardOutput().count('\n');
        }
    }

    int unpackedLines = 0;
    QString currentUnpackedFile = QFileInfo(archivePath).fileName();
    QString collectedOutput;

    QProcess proc;
    proc.setProcessChannelMode(QProcess::MergedChannels);

    if (lower.endsWith(".zip"))
    {
        proc.start("unzip", {"-o", archivePath, "-d", targetDir});
    }
    else if (lower.endsWith(".7z"))
    {
        proc.start("7z", {"x", "-y", "-bb1", QString("-o%1").arg(targetDir), archivePath});
    }
    else
    {
        proc.start("tar", {"-xvf", archivePath, "-C", targetDir});
    }

    if (!proc.waitForStarted())
    {
        res.errorMessage = QObject::tr("Entpack-Programm konnte nicht gestartet werden.");
        return res;
    }

    while (!proc.waitForFinished(40))
    {
        if (isCancelled(callbacks))
        {
            proc.kill();
            proc.waitForFinished(-1);
            res.cancelled = true;
            res.errorMessage = QObject::tr("Vorgang abgebrochen.");
            return res;
        }

        QByteArray chunk = proc.readAll();
        if (!chunk.isEmpty())
        {
            unpackedLines += chunk.count('\n');
            if (collectedOutput.size() > 8192)
            {
                collectedOutput = collectedOutput.right(4096);
            }
            collectedOutput += QString::fromLocal8Bit(chunk);

            int estPercent = 5 + static_cast<int>((unpackedLines * 90) / qMax(1, totalEntries));
            estPercent = qBound(5, estPercent, 96);
            if (estPercent > lastPercent && callbacks.onProgress)
            {
                lastPercent = estPercent;
                callbacks.onProgress(estPercent, currentUnpackedFile);
            }
        }
    }
    proc.waitForFinished(-1);

    QByteArray rest = proc.readAll();
    if (!rest.isEmpty())
    {
        collectedOutput += QString::fromLocal8Bit(rest);
    }

    if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0)
    {
        res.errorMessage = collectedOutput.right(500).trimmed();
        if (res.errorMessage.isEmpty())
        {
            res.errorMessage = QObject::tr("Fehler beim Entpacken des Archivs.");
        }
        return res;
    }

    if (callbacks.onProgress)
    {
        callbacks.onProgress(100, QFileInfo(archivePath).fileName());
    }
    res.success = true;
    return res;
}
