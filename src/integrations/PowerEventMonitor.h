// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>

namespace RoMusic {

class PowerEventMonitor final : public QObject
{
    Q_OBJECT

public:
    explicit PowerEventMonitor(QObject *parent = nullptr);

signals:
    void prepareForSleep(bool sleeping);
};

} // namespace RoMusic
