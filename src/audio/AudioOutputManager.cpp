// SPDX-License-Identifier: GPL-3.0-or-later
#include "AudioOutputManager.h"

#include <gst/gst.h>

#include <QSet>

#include <algorithm>

namespace RoMusic {
namespace {

constexpr auto SystemDefaultName = "Sistem varsayılanı";

QVariantMap systemDefaultDevice()
{
    return {
        {QStringLiteral("id"), QString()},
        {QStringLiteral("name"), QString::fromUtf8(SystemDefaultName)},
        {QStringLiteral("detail"), QStringLiteral("PipeWire varsayılan çıkışı")},
        {QStringLiteral("available"), true},
        {QStringLiteral("systemDefault"), true},
    };
}

} // namespace

AudioOutputManager::AudioOutputManager(bool monitorEnabled, QString selectedDeviceId,
                                       QString selectedDeviceName, QObject *parent)
    : QObject(parent)
    , m_monitorEnabled(monitorEnabled)
    , m_selectedDeviceId(std::move(selectedDeviceId))
    , m_selectedDeviceName(std::move(selectedDeviceName))
{
    gst_init(nullptr, nullptr);
    m_devices = {systemDefaultDevice()};
    if(!m_monitorEnabled) {
        updateSelectionState(true);
        return;
    }

    m_monitor = gst_device_monitor_new();
    gst_device_monitor_set_show_all_devices(m_monitor, FALSE);
    gst_device_monitor_add_filter(m_monitor, "Audio/Sink", nullptr);
    m_bus = gst_device_monitor_get_bus(m_monitor);
    if(!gst_device_monitor_start(m_monitor)) {
        m_statusMessage = QStringLiteral("Ses çıkışları izlenemedi; sistem varsayılanı kullanılacak.");
        emit statusChanged();
        return;
    }

    m_busTimer.setInterval(250);
    connect(&m_busTimer, &QTimer::timeout, this, &AudioOutputManager::processMonitorBus);
    m_busTimer.start();
    rebuildDevices();
}

AudioOutputManager::~AudioOutputManager()
{
    m_busTimer.stop();
    if(m_monitor != nullptr) {
        gst_device_monitor_stop(m_monitor);
    }
    if(m_bus != nullptr) {
        gst_object_unref(m_bus);
    }
    if(m_monitor != nullptr) {
        gst_object_unref(m_monitor);
    }
}

QVariantList AudioOutputManager::devices() const { return m_devices; }
QString AudioOutputManager::selectedDeviceId() const { return m_selectedDeviceId; }
QString AudioOutputManager::selectedDeviceName() const
{
    return m_selectedDeviceId.isEmpty() ? QString::fromUtf8(SystemDefaultName)
                                        : m_selectedDeviceName;
}
bool AudioOutputManager::selectedDeviceAvailable() const { return m_selectedDeviceAvailable; }
QString AudioOutputManager::statusMessage() const { return m_statusMessage; }
QString AudioOutputManager::effectiveDeviceId() const { return m_effectiveDeviceId; }

int AudioOutputManager::selectedDeviceIndex() const
{
    for(qsizetype index = 0; index < m_devices.size(); ++index) {
        if(m_devices.at(index).toMap().value(QStringLiteral("id")).toString()
           == m_selectedDeviceId) {
            return static_cast<int>(index);
        }
    }
    return 0;
}

void AudioOutputManager::selectDevice(const QString &deviceId)
{
    QString deviceName;
    bool found = deviceId.isEmpty();
    for(const QVariant &entry : std::as_const(m_devices)) {
        const QVariantMap device = entry.toMap();
        if(device.value(QStringLiteral("id")).toString() == deviceId
           && device.value(QStringLiteral("available")).toBool()) {
            deviceName = device.value(QStringLiteral("name")).toString();
            found = true;
            break;
        }
    }
    if(!found || deviceId == m_selectedDeviceId) {
        return;
    }

    m_selectedDeviceId = deviceId;
    m_selectedDeviceName = deviceId.isEmpty() ? QString::fromUtf8(SystemDefaultName) : deviceName;
    m_selectedDeviceAvailable = true;
    m_statusMessage.clear();
    const QString previousEffective = m_effectiveDeviceId;
    m_effectiveDeviceId = m_selectedDeviceId;
    emit selectedDeviceChanged();
    emit devicesChanged();
    emit statusChanged();
    if(previousEffective != m_effectiveDeviceId) {
        emit effectiveDeviceChanged(m_effectiveDeviceId);
    }
}

void AudioOutputManager::refresh()
{
    if(m_monitor != nullptr) {
        rebuildDevices();
    }
}

void AudioOutputManager::processMonitorBus()
{
    if(m_bus == nullptr) {
        return;
    }
    bool devicesChanged = false;
    while(GstMessage *message = gst_bus_pop(m_bus)) {
        switch(GST_MESSAGE_TYPE(message)) {
        case GST_MESSAGE_DEVICE_ADDED:
        case GST_MESSAGE_DEVICE_REMOVED:
        case GST_MESSAGE_DEVICE_CHANGED:
        case GST_MESSAGE_DEVICE_MONITOR_STARTED:
            devicesChanged = true;
            break;
        default:
            break;
        }
        gst_message_unref(message);
    }
    if(devicesChanged) {
        rebuildDevices();
    }
}

void AudioOutputManager::rebuildDevices()
{
    if(m_monitor == nullptr) {
        return;
    }
    QVariantList discovered;
    discovered.append(systemDefaultDevice());
    QSet<QString> seenIds;
    GList *devices = gst_device_monitor_get_devices(m_monitor);
    for(GList *item = devices; item != nullptr; item = item->next) {
        auto *device = GST_DEVICE(item->data);
        GstStructure *properties = gst_device_get_properties(device);
        gchar *displayName = gst_device_get_display_name(device);
        const gchar *nodeName = properties != nullptr
            ? gst_structure_get_string(properties, "node.name") : nullptr;
        const gchar *nodeDescription = properties != nullptr
            ? gst_structure_get_string(properties, "node.description") : nullptr;
        const gchar *deviceApi = properties != nullptr
            ? gst_structure_get_string(properties, "device.api") : nullptr;
        gboolean isDefault = FALSE;
        if(properties != nullptr) {
            gst_structure_get_boolean(properties, "is-default", &isDefault);
        }

        const QString id = QString::fromUtf8(nodeName != nullptr ? nodeName : "");
        if(!id.isEmpty() && !seenIds.contains(id)) {
            const QString name = QString::fromUtf8(
                nodeDescription != nullptr ? nodeDescription
                                           : (displayName != nullptr ? displayName : nodeName));
            discovered.append(QVariantMap{
                {QStringLiteral("id"), id},
                {QStringLiteral("name"), name},
                {QStringLiteral("detail"), QString::fromUtf8(deviceApi != nullptr ? deviceApi : "PipeWire")},
                {QStringLiteral("available"), true},
                {QStringLiteral("systemDefault"), static_cast<bool>(isDefault)},
            });
            seenIds.insert(id);
        }
        g_free(displayName);
        if(properties != nullptr) {
            gst_structure_free(properties);
        }
    }
    g_list_free_full(devices, gst_object_unref);

    std::sort(discovered.begin() + 1, discovered.end(), [](const QVariant &left, const QVariant &right) {
        return left.toMap().value(QStringLiteral("name")).toString().localeAwareCompare(
                   right.toMap().value(QStringLiteral("name")).toString()) < 0;
    });

    const bool wasAvailable = m_selectedDeviceAvailable;
    const bool selectedFound = m_selectedDeviceId.isEmpty() || seenIds.contains(m_selectedDeviceId);
    if(!m_selectedDeviceId.isEmpty() && !selectedFound) {
        const QString missingName = m_selectedDeviceName.isEmpty()
            ? m_selectedDeviceId : m_selectedDeviceName;
        discovered.insert(1, QVariantMap{
            {QStringLiteral("id"), m_selectedDeviceId},
            {QStringLiteral("name"), QStringLiteral("%1 (bağlı değil)").arg(missingName)},
            {QStringLiteral("detail"), QStringLiteral("Sistem varsayılanı geçici olarak kullanılıyor")},
            {QStringLiteral("available"), false},
            {QStringLiteral("systemDefault"), false},
        });
    } else if(!m_selectedDeviceId.isEmpty()) {
        for(const QVariant &entry : std::as_const(discovered)) {
            const QVariantMap map = entry.toMap();
            if(map.value(QStringLiteral("id")).toString() == m_selectedDeviceId) {
                m_selectedDeviceName = map.value(QStringLiteral("name")).toString();
                break;
            }
        }
    }

    m_devices = std::move(discovered);
    m_selectedDeviceAvailable = selectedFound;
    updateSelectionState(wasAvailable);
    emit devicesChanged();
}

void AudioOutputManager::updateSelectionState(bool wasAvailable)
{
    const QString previousEffective = m_effectiveDeviceId;
    m_effectiveDeviceId = m_selectedDeviceAvailable ? m_selectedDeviceId : QString{};
    if(!m_selectedDeviceId.isEmpty() && !m_selectedDeviceAvailable) {
        m_statusMessage = QStringLiteral("Seçilen çıkış bağlı değil; sistem varsayılanına geçildi.");
    } else if(!m_selectedDeviceId.isEmpty() && !wasAvailable && m_selectedDeviceAvailable) {
        m_statusMessage = QStringLiteral("Seçilen çıkış yeniden bağlandı.");
    } else if(m_selectedDeviceAvailable) {
        m_statusMessage.clear();
    }
    emit statusChanged();
    if(previousEffective != m_effectiveDeviceId) {
        emit effectiveDeviceChanged(m_effectiveDeviceId);
    }
}

} // namespace RoMusic
