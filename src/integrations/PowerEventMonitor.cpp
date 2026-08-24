// SPDX-License-Identifier: GPL-3.0-or-later
#include "PowerEventMonitor.h"

#include <QDBusConnection>

namespace RoMusic {

PowerEventMonitor::PowerEventMonitor(QObject *parent)
    : QObject(parent)
{
    QDBusConnection::systemBus().connect(
        QStringLiteral("org.freedesktop.login1"),
        QStringLiteral("/org/freedesktop/login1"),
        QStringLiteral("org.freedesktop.login1.Manager"),
        QStringLiteral("PrepareForSleep"),
        this, SIGNAL(prepareForSleep(bool)));
}

} // namespace RoMusic
