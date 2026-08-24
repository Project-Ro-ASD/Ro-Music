// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QTimer>
#include <QVariantList>

typedef struct _GstBus GstBus;
typedef struct _GstDeviceMonitor GstDeviceMonitor;

namespace RoMusic {

class AudioOutputManager final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(QString selectedDeviceId READ selectedDeviceId NOTIFY selectedDeviceChanged)
    Q_PROPERTY(QString selectedDeviceName READ selectedDeviceName NOTIFY selectedDeviceChanged)
    Q_PROPERTY(int selectedDeviceIndex READ selectedDeviceIndex NOTIFY devicesChanged)
    Q_PROPERTY(bool selectedDeviceAvailable READ selectedDeviceAvailable NOTIFY statusChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusChanged)

public:
    explicit AudioOutputManager(bool monitorEnabled, QString selectedDeviceId = {},
                                QString selectedDeviceName = {}, QObject *parent = nullptr);
    ~AudioOutputManager() override;

    QVariantList devices() const;
    QString selectedDeviceId() const;
    QString selectedDeviceName() const;
    int selectedDeviceIndex() const;
    bool selectedDeviceAvailable() const;
    QString statusMessage() const;
    QString effectiveDeviceId() const;

    Q_INVOKABLE void selectDevice(const QString &deviceId);
    Q_INVOKABLE void refresh();

signals:
    void devicesChanged();
    void selectedDeviceChanged();
    void statusChanged();
    void effectiveDeviceChanged(const QString &deviceId);

private:
    void processMonitorBus();
    void rebuildDevices();
    void updateSelectionState(bool wasAvailable);

    bool m_monitorEnabled = false;
    GstDeviceMonitor *m_monitor = nullptr;
    GstBus *m_bus = nullptr;
    QTimer m_busTimer;
    QVariantList m_devices;
    QString m_selectedDeviceId;
    QString m_selectedDeviceName;
    QString m_effectiveDeviceId;
    QString m_statusMessage;
    bool m_selectedDeviceAvailable = true;
};

} // namespace RoMusic
