#pragma once

#include <QString>

class MediaDetector
{
public:
    enum class FileCategory
    {
        Image,
        Video,
        Audio,
        Other
    };

    static FileCategory detectCategory(const QString &filePath);
    static bool isImage(const QString &filePath);
    static bool isVideo(const QString &filePath);
    static bool isAudio(const QString &filePath);
    static bool isMedia(const QString &filePath);

private:
    static FileCategory checkMagicBytes(const QString &filePath);
};
