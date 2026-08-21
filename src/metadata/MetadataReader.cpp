// SPDX-License-Identifier: GPL-3.0-or-later
#include "MetadataReader.h"

#include "visual/PaletteExtractor.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QSaveFile>
#include <QStandardPaths>

#include <taglib/audioproperties.h>
#include <taglib/fileref.h>
#include <taglib/tag.h>
#include <taglib/tbytevector.h>
#include <taglib/tpropertymap.h>
#include <taglib/tstring.h>
#include <taglib/tvariant.h>

#include <algorithm>

namespace RoMusic {
namespace {

constexpr qsizetype MaxArtworkBytes = 16 * 1024 * 1024;
constexpr qint64 MaxArtworkPixels = 80'000'000;
constexpr int CachedArtworkEdge = 1600;

QString fromTagString(const TagLib::String &value)
{
    return QString::fromUtf8(value.toCString(true));
}

QStringList propertyValues(const TagLib::PropertyMap &properties, const char *key)
{
    QStringList result;
    const auto values = properties[TagLib::String(key)];
    for(const TagLib::String &value : values) {
        const QString converted = fromTagString(value).trimmed();
        if(!converted.isEmpty() && !result.contains(converted, Qt::CaseInsensitive)) {
            result.append(converted);
        }
    }
    return result;
}

struct Artwork {
    QUrl url;
    QImage image;
};

Artwork decodeAndCacheArtwork(const QByteArray &bytes, const QString &cacheKey)
{
    if(bytes.isEmpty() || bytes.size() > MaxArtworkBytes) {
        return {};
    }

    QBuffer buffer;
    buffer.setData(bytes);
    if(!buffer.open(QIODevice::ReadOnly)) {
        return {};
    }

    QImageReader reader(&buffer);
    reader.setDecideFormatFromContent(true);
    const QSize sourceSize = reader.size();
    if(!sourceSize.isValid() || static_cast<qint64>(sourceSize.width()) * sourceSize.height() > MaxArtworkPixels) {
        return {};
    }
    if(sourceSize.width() > CachedArtworkEdge || sourceSize.height() > CachedArtworkEdge) {
        reader.setScaledSize(sourceSize.scaled(CachedArtworkEdge, CachedArtworkEdge, Qt::KeepAspectRatio));
    }

    const QImage image = reader.read();
    if(image.isNull()) {
        return {};
    }

    const QString cacheRoot = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/artwork");
    if(!QDir().mkpath(cacheRoot)) {
        return {{}, image};
    }
    const QString hash = QString::fromLatin1(QCryptographicHash::hash(cacheKey.toUtf8() + bytes, QCryptographicHash::Sha256).toHex());
    const QString path = cacheRoot + QLatin1Char('/') + hash + QStringLiteral(".jpg");
    if(!QFileInfo::exists(path)) {
        QSaveFile output(path);
        if(output.open(QIODevice::WriteOnly)) {
            image.save(&output, "JPG", 90);
            output.commit();
        }
    }
    return {QUrl::fromLocalFile(path), image};
}

Artwork embeddedArtwork(TagLib::FileRef &file, const QString &cacheKey)
{
    if(!file.complexPropertyKeys().contains(TagLib::String("PICTURE"))) {
        return {};
    }

    const auto pictures = file.complexProperties(TagLib::String("PICTURE"));
    const TagLib::VariantMap *selected = nullptr;
    for(const auto &picture : pictures) {
        if(!picture.contains(TagLib::String("data"))) {
            continue;
        }
        if(selected == nullptr) {
            selected = &picture;
        }
        const QString type = fromTagString(picture.value(TagLib::String("pictureType")).toString());
        if(type.compare(QStringLiteral("Front Cover"), Qt::CaseInsensitive) == 0) {
            selected = &picture;
            break;
        }
    }
    if(selected == nullptr) {
        return {};
    }

    const TagLib::ByteVector data = selected->value(TagLib::String("data")).toByteVector();
    return decodeAndCacheArtwork(QByteArray(data.data(), static_cast<qsizetype>(data.size())), cacheKey);
}

Artwork sidecarArtwork(const QFileInfo &trackInfo)
{
    const QStringList candidates = {
        QStringLiteral("cover.jpg"),
        QStringLiteral("cover.jpeg"),
        QStringLiteral("cover.png"),
        QStringLiteral("folder.jpg"),
        QStringLiteral("folder.png"),
    };
    const QDir directory = trackInfo.dir();
    for(const QString &candidate : candidates) {
        QFile file(directory.filePath(candidate));
        if(file.size() > MaxArtworkBytes || !file.open(QIODevice::ReadOnly)) {
            continue;
        }
        Artwork artwork = decodeAndCacheArtwork(file.readAll(), file.fileName());
        if(!artwork.image.isNull()) {
            return artwork;
        }
    }
    return {};
}

} // namespace

Track MetadataReader::read(const QUrl &url)
{
    Track track;
    track.url = url;

    const QString path = url.toLocalFile();
    const QFileInfo info(path);
    track.id = QString::fromLatin1(QCryptographicHash::hash(info.absoluteFilePath().toUtf8(), QCryptographicHash::Sha1).toHex());
    track.title = info.completeBaseName();
    track.artist = QStringLiteral("Bilinmeyen sanatçı");

    const QByteArray encodedPath = QFile::encodeName(path);
    TagLib::FileRef file(encodedPath.constData(), true, TagLib::AudioProperties::Fast);
    if(!file.isNull()) {
        const TagLib::PropertyMap properties = file.properties();
        track.artists = propertyValues(properties, "ARTIST");
        const QStringList albumArtists = propertyValues(properties, "ALBUMARTIST");
        track.genres = propertyValues(properties, "GENRE");
        if(const TagLib::Tag *tag = file.tag()) {
            const QString title = fromTagString(tag->title()).trimmed();
            const QString artist = fromTagString(tag->artist()).trimmed();
            const QString album = fromTagString(tag->album()).trimmed();
            const QString genre = fromTagString(tag->genre()).trimmed();
            if(!title.isEmpty()) {
                track.title = title;
            }
            if(!artist.isEmpty()) {
                track.artist = artist;
            }
            track.album = album;
            track.genre = genre;
        }
        if(!track.artists.isEmpty()) {
            track.artist = track.artists.join(QStringLiteral(", "));
        } else {
            track.artists = {track.artist};
        }
        track.albumArtist = albumArtists.isEmpty() ? track.artist : albumArtists.join(QStringLiteral(", "));
        if(!track.genres.isEmpty()) {
            track.genre = track.genres.join(QStringLiteral(", "));
        } else if(!track.genre.isEmpty()) {
            track.genres = {track.genre};
        }
        if(const TagLib::AudioProperties *properties = file.audioProperties()) {
            track.durationUs = properties->lengthInMilliseconds() * 1000;
        }
    }
    if(track.artists.isEmpty()) {
        track.artists = {track.artist};
    }
    if(track.albumArtist.isEmpty()) {
        track.albumArtist = track.artist;
    }
    if(track.genres.isEmpty() && !track.genre.isEmpty()) {
        track.genres = {track.genre};
    }

    Artwork artwork;
    if(!file.isNull()) {
        artwork = embeddedArtwork(file, info.absoluteFilePath());
    }
    if(artwork.image.isNull()) {
        artwork = sidecarArtwork(info);
    }
    track.coverUrl = artwork.url;
    track.palette = PaletteExtractor::fromImage(artwork.image);
    return track;
}

QVector<Track> MetadataReader::readAll(const QList<QUrl> &urls)
{
    QVector<Track> tracks;
    tracks.reserve(urls.size());
    for(const QUrl &url : urls) {
        if(url.isLocalFile() && QFileInfo(url.toLocalFile()).isFile()) {
            tracks.append(read(url));
        }
    }
    return tracks;
}

} // namespace RoMusic
