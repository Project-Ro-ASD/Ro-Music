// SPDX-License-Identifier: GPL-3.0-or-later
#include "audio/PlaybackController.h"
#include "integrations/MprisService.h"
#include "library/QueueModel.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QTemporaryDir>
#include <QtTest>

#include <gst/gst.h>

using RoMusic::MprisService;
using RoMusic::PlaybackController;
using RoMusic::QueueModel;
using RoMusic::Track;

// Runs on a private bus (dbus-run-session, see CMakeLists.txt), never the user's.
class MprisServiceTest final : public QObject
{
    Q_OBJECT

public slots:
    void propertiesChanged(const QDBusMessage &message)
    {
        const QList<QVariant> arguments = message.arguments();
        if(arguments.size() < 2) {
            return;
        }
        const auto changed = qdbus_cast<QVariantMap>(arguments.at(1));
        if(changed.contains(QStringLiteral("Metadata"))) {
            m_lastMetadata = qdbus_cast<QVariantMap>(changed.value(QStringLiteral("Metadata")));
        }
        if(changed.contains(QStringLiteral("CanSeek"))) {
            m_lastCanSeek = changed.value(QStringLiteral("CanSeek")).toBool();
        }
    }

private slots:
    void announcesDurationLearnedDuringPlayback();

private:
    QVariantMap m_lastMetadata;
    bool m_lastCanSeek = false;
};

void MprisServiceTest::announcesDurationLearnedDuringPlayback()
{
    gst_init(nullptr, nullptr);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("unknown-length.flac"));
    const QString description = QStringLiteral(
        "audiotestsrc samplesperbuffer=1024 num-buffers=130 ! audio/x-raw,rate=44100,channels=1 "
        "! audioconvert ! flacenc ! filesink location=\"%1\"").arg(path);
    GstElement *pipeline = gst_parse_launch(description.toUtf8().constData(), nullptr);
    QVERIFY(pipeline != nullptr);
    gst_element_set_state(pipeline, GST_STATE_PLAYING);
    GstBus *bus = gst_element_get_bus(pipeline);
    GstMessage *finished = gst_bus_timed_pop_filtered(
        bus, 10 * GST_SECOND, static_cast<GstMessageType>(GST_MESSAGE_EOS | GST_MESSAGE_ERROR));
    const bool rendered = finished != nullptr && GST_MESSAGE_TYPE(finished) == GST_MESSAGE_EOS;
    if(finished != nullptr) {
        gst_message_unref(finished);
    }
    gst_object_unref(bus);
    gst_element_set_state(pipeline, GST_STATE_NULL);
    gst_object_unref(pipeline);
    QVERIFY(rendered);

    QueueModel queue;
    PlaybackController player(&queue, nullptr, QStringLiteral("fakesink"));
    MprisService service(&player);
    QVERIFY(service.isRegistered());

    // A second connection listens like Plasma or Ro-Pulse does.
    auto listener = QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("listener"));
    QVERIFY(listener.connect(QStringLiteral("org.mpris.MediaPlayer2.RoMusic"),
                             QStringLiteral("/org/mpris/MediaPlayer2"),
                             QStringLiteral("org.freedesktop.DBus.Properties"),
                             QStringLiteral("PropertiesChanged"), this,
                             SLOT(propertiesChanged(QDBusMessage))));

    Track track;
    track.id = QStringLiteral("unknown-length");
    track.url = QUrl::fromLocalFile(path);
    track.title = QStringLiteral("Unknown length");
    player.restoreQueue({track}, 0, 0, 1.0);

    // Unknown length is left out instead of being announced as zero.
    if(player.durationMs() == 0) {
        QVERIFY(!service.metadata().contains(QStringLiteral("mpris:length")));
    }

    player.play();
    QTRY_VERIFY_WITH_TIMEOUT(player.durationMs() > 0, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(
        m_lastMetadata.value(QStringLiteral("mpris:length")).toLongLong() == player.durationMs() * 1000, 2000);
    QVERIFY(m_lastCanSeek);
    QCOMPARE(m_lastMetadata.value(QStringLiteral("xesam:title")).toString(), track.title);
}

QTEST_GUILESS_MAIN(MprisServiceTest)

#include "MprisServiceTest.moc"
