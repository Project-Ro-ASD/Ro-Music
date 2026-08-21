// SPDX-License-Identifier: GPL-3.0-or-later
#include "metadata/MetadataReader.h"

#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QTemporaryDir>
#include <QtTest>

#include <gst/gst.h>
#include <taglib/fileref.h>
#include <taglib/tag.h>
#include <taglib/tpropertymap.h>
#include <taglib/tstring.h>

#include <algorithm>

using RoMusic::MetadataReader;
using RoMusic::Track;

class MetadataReaderTest final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void readsUnicodeTags();
    void usesSafeFallbacks();
    void ignoresCorruptMediaAndArtwork();
    void boundsAndCachesArtwork();

private:
    static QString renderFlac(const QString &path);
    QTemporaryDir m_cacheDirectory;
};

QString MetadataReaderTest::renderFlac(const QString &path)
{
    gst_init(nullptr, nullptr);
    const QString description = QStringLiteral(
        "audiotestsrc samplesperbuffer=1024 num-buffers=8 "
        "! audio/x-raw,rate=44100,channels=1 ! audioconvert ! flacenc ! filesink location=\"%1\"")
                                    .arg(path);
    GError *error = nullptr;
    GstElement *pipeline = gst_parse_launch(description.toUtf8().constData(), &error);
    if(pipeline == nullptr || error != nullptr) {
        g_clear_error(&error);
        if(pipeline != nullptr) {
            gst_object_unref(pipeline);
        }
        return {};
    }
    gst_element_set_state(pipeline, GST_STATE_PLAYING);
    GstBus *bus = gst_element_get_bus(pipeline);
    GstMessage *message = gst_bus_timed_pop_filtered(
        bus, 5 * GST_SECOND, static_cast<GstMessageType>(GST_MESSAGE_EOS | GST_MESSAGE_ERROR));
    const bool succeeded = message != nullptr && GST_MESSAGE_TYPE(message) == GST_MESSAGE_EOS;
    if(message != nullptr) {
        gst_message_unref(message);
    }
    gst_element_set_state(pipeline, GST_STATE_NULL);
    gst_object_unref(bus);
    gst_object_unref(pipeline);
    return succeeded ? path : QString{};
}

void MetadataReaderTest::initTestCase()
{
    QVERIFY(m_cacheDirectory.isValid());
    qputenv("XDG_CACHE_HOME", m_cacheDirectory.path().toUtf8());
}

void MetadataReaderTest::readsUnicodeTags()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = renderFlac(directory.filePath(QStringLiteral("etiket.flac")));
    QVERIFY(!path.isEmpty());

    const QByteArray encodedPath = QFile::encodeName(path);
    TagLib::FileRef file(encodedPath.constData());
    QVERIFY(!file.isNull());
    file.tag()->setTitle(TagLib::String("Gökyüzü 日本語", TagLib::String::UTF8));
    file.tag()->setArtist(TagLib::String("Björk & 東京", TagLib::String::UTF8));
    file.tag()->setAlbum(TagLib::String("İstanbul", TagLib::String::UTF8));
    TagLib::PropertyMap properties = file.properties();
    TagLib::StringList artists;
    artists.append(TagLib::String("Björk", TagLib::String::UTF8));
    artists.append(TagLib::String("東京", TagLib::String::UTF8));
    properties.replace(TagLib::String("ARTIST"), artists);
    properties.replace(TagLib::String("ALBUMARTIST"),
                       TagLib::StringList(TagLib::String("Björk", TagLib::String::UTF8)));
    TagLib::StringList genres;
    genres.append(TagLib::String("Alternatif Rock", TagLib::String::UTF8));
    genres.append(TagLib::String("Elektronik", TagLib::String::UTF8));
    properties.replace(TagLib::String("GENRE"), genres);
    file.setProperties(properties);
    QVERIFY(file.save());

    const Track track = MetadataReader::read(QUrl::fromLocalFile(path));
    QCOMPARE(track.title, QStringLiteral("Gökyüzü 日本語"));
    QCOMPARE(track.artist, QStringLiteral("Björk, 東京"));
    QCOMPARE(track.artists, QStringList({QStringLiteral("Björk"), QStringLiteral("東京")}));
    QCOMPARE(track.albumArtist, QStringLiteral("Björk"));
    QCOMPARE(track.album, QStringLiteral("İstanbul"));
    QCOMPARE(track.genre, QStringLiteral("Alternatif Rock, Elektronik"));
    QCOMPARE(track.genres, QStringList({QStringLiteral("Alternatif Rock"), QStringLiteral("Elektronik")}));
    QVERIFY(track.durationUs > 0);
}

void MetadataReaderTest::usesSafeFallbacks()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = renderFlac(directory.filePath(QStringLiteral("Parça_日本語.flac")));
    QVERIFY(!path.isEmpty());

    const Track track = MetadataReader::read(QUrl::fromLocalFile(path));
    QCOMPARE(track.title, QStringLiteral("Parça_日本語"));
    QCOMPARE(track.artist, QStringLiteral("Bilinmeyen sanatçı"));
    QVERIFY(track.palette.value(QStringLiteral("background")).value<QColor>().isValid());
}

void MetadataReaderTest::ignoresCorruptMediaAndArtwork()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("bozuk.mp3"));
    QFile media(path);
    QVERIFY(media.open(QIODevice::WriteOnly));
    QVERIFY(media.write("not-media") > 0);
    media.close();

    QFile cover(directory.filePath(QStringLiteral("cover.jpg")));
    QVERIFY(cover.open(QIODevice::WriteOnly));
    QVERIFY(cover.write("not-an-image") > 0);
    cover.close();

    const Track malformed = MetadataReader::read(QUrl::fromLocalFile(path));
    QCOMPARE(malformed.durationUs, 0);
    QVERIFY(malformed.coverUrl.isEmpty());
    QVERIFY(malformed.palette.contains(QStringLiteral("accent")));

    QVERIFY(cover.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QVERIFY(cover.resize(16 * 1024 * 1024 + 1));
    cover.close();
    const Track oversized = MetadataReader::read(QUrl::fromLocalFile(path));
    QVERIFY(oversized.coverUrl.isEmpty());
}

void MetadataReaderTest::boundsAndCachesArtwork()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = renderFlac(directory.filePath(QStringLiteral("kapak.flac")));
    QVERIFY(!path.isEmpty());

    QImage cover(2000, 1000, QImage::Format_RGB32);
    cover.fill(QColor(QStringLiteral("#c13c62")));
    QVERIFY(cover.save(directory.filePath(QStringLiteral("cover.jpg")), "JPG", 92));

    const Track track = MetadataReader::read(QUrl::fromLocalFile(path));
    QVERIFY(!track.coverUrl.isEmpty());
    QVERIFY(QFileInfo::exists(track.coverUrl.toLocalFile()));
    QImageReader cached(track.coverUrl.toLocalFile());
    const QSize cachedSize = cached.size();
    QVERIFY(cachedSize.isValid());
    QVERIFY(std::max(cachedSize.width(), cachedSize.height()) <= 1600);
    QVERIFY(track.coverUrl.toLocalFile().startsWith(m_cacheDirectory.path()));
}

QTEST_GUILESS_MAIN(MetadataReaderTest)

#include "MetadataReaderTest.moc"
