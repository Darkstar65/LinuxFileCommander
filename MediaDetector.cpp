#include "MediaDetector.h"

#include <QFile>
#include <QFileInfo>
#include <QSet>

MediaDetector::FileCategory MediaDetector::detectCategory(const QString &filePath)
{
    QFileInfo info(filePath);
    if (!info.exists() || info.isDir())
    {
        return FileCategory::Other;
    }

    FileCategory byMagic = checkMagicBytes(filePath);
    if (byMagic != FileCategory::Other)
    {
        return byMagic;
    }

    static const QSet<QString> imageExts = {
        "jpg", "jpeg", "png", "gif", "bmp", "webp", "svg", "ico", "tif", "tiff", "avif", "heic", "heif"};
    static const QSet<QString> videoExts = {
        "mp4", "mkv", "avi", "mov", "wmv", "flv", "webm", "m4v", "mpg", "mpeg", "3gp", "ts", "vob", "ogv"};
    static const QSet<QString> audioExts = {
        "mp3", "wav", "flac", "ogg", "oga", "m4a", "m4b", "aac", "wma", "opus", "aiff", "aif"};

    QString ext = info.suffix().toLower();
    if (imageExts.contains(ext))
    {
        return FileCategory::Image;
    }
    if (audioExts.contains(ext))
    {
        return FileCategory::Audio;
    }
    if (videoExts.contains(ext))
    {
        return FileCategory::Video;
    }

    return FileCategory::Other;
}

bool MediaDetector::isImage(const QString &filePath)
{
    return detectCategory(filePath) == FileCategory::Image;
}

bool MediaDetector::isVideo(const QString &filePath)
{
    return detectCategory(filePath) == FileCategory::Video;
}

bool MediaDetector::isAudio(const QString &filePath)
{
    return detectCategory(filePath) == FileCategory::Audio;
}

bool MediaDetector::isMedia(const QString &filePath)
{
    FileCategory cat = detectCategory(filePath);
    return cat == FileCategory::Video || cat == FileCategory::Audio;
}

MediaDetector::FileCategory MediaDetector::checkMagicBytes(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly))
    {
        return FileCategory::Other;
    }

    QByteArray header = file.read(32);
    file.close();

    if (header.size() < 4)
    {
        return FileCategory::Other;
    }

    const unsigned char *b = reinterpret_cast<const unsigned char *>(header.constData());

    // --- IMAGES ---
    // JPEG: FF D8 FF
    if (b[0] == 0xFF && b[1] == 0xD8 && b[2] == 0xFF)
    {
        return FileCategory::Image;
    }
    // PNG: 89 50 4E 47 0D 0A 1A 0A
    if (header.startsWith("\x89PNG\r\n\x1a\n"))
    {
        return FileCategory::Image;
    }
    // GIF: GIF87a / GIF89a
    if (header.startsWith("GIF87a") || header.startsWith("GIF89a"))
    {
        return FileCategory::Image;
    }
    // BMP: BM
    if (header.startsWith("BM"))
    {
        return FileCategory::Image;
    }
    // WEBP: RIFF....WEBP
    if (header.size() >= 12 && header.startsWith("RIFF") && header.mid(8, 4) == "WEBP")
    {
        return FileCategory::Image;
    }
    // TIFF: II*\0 or MM\0*
    if (header.startsWith("II*\x00") || header.startsWith("MM\x00*"))
    {
        return FileCategory::Image;
    }

    // --- AUDIO ---
    // MP3 mit ID3v2-Header ("ID3")
    if (header.startsWith("ID3"))
    {
        return FileCategory::Audio;
    }
    // MP3 Raw MPEG-Audio Frame Sync (z. B. FF FB, FF F3, FF F2, FF FA)
    if (b[0] == 0xFF && (b[1] & 0xE0) == 0xE0 && (b[1] & 0x06) != 0x00)
    {
        return FileCategory::Audio;
    }
    // ADTS AAC ("FF F1" oder "FF F9")
    if (b[0] == 0xFF && (b[1] == 0xF1 || b[1] == 0xF9))
    {
        return FileCategory::Audio;
    }
    // FLAC ("fLaC")
    if (header.startsWith("fLaC"))
    {
        return FileCategory::Audio;
    }
    // OGG / Opus / Vorbis ("OggS")
    if (header.startsWith("OggS"))
    {
        return FileCategory::Audio;
    }
    // WAV ("RIFF....WAVE")
    if (header.size() >= 12 && header.startsWith("RIFF") && header.mid(8, 4) == "WAVE")
    {
        return FileCategory::Audio;
    }
    // AIFF ("FORM....AIFF")
    if (header.size() >= 12 && header.startsWith("FORM") && header.mid(8, 4) == "AIFF")
    {
        return FileCategory::Audio;
    }

    // --- ISO Base Media (MP4 / MOV / M4A / HEIC) ---
    if (header.size() >= 12 && header.mid(4, 4) == "ftyp")
    {
        QByteArray brand = header.mid(8, 4);
        if (brand == "heic" || brand == "heix" || brand == "mif1" || brand == "avif")
        {
            return FileCategory::Image;
        }
        if (brand == "M4A " || brand == "M4B ")
        {
            return FileCategory::Audio;
        }
        return FileCategory::Video;
    }

    // --- VIDEOS ---
    // MKV / WebM: 1A 45 DF A3
    if (b[0] == 0x1A && b[1] == 0x45 && b[2] == 0xDF && b[3] == 0xA3)
    {
        return FileCategory::Video;
    }
    // AVI: RIFF....AVI
    if (header.size() >= 12 && header.startsWith("RIFF") && header.mid(8, 4) == "AVI ")
    {
        return FileCategory::Video;
    }
    // FLV: FLV\x01
    if (header.startsWith("FLV\x01"))
    {
        return FileCategory::Video;
    }
    // WMV / ASF: 30 26 B2 75 8E 66 CF 11
    if (header.startsWith("\x30\x26\xB2\x75\x8E\x66\xCF\x11"))
    {
        return FileCategory::Video;
    }

    return FileCategory::Other;
}
