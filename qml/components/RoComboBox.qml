// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls

// Platform combo box; Ro-Style draws field, popup and items. Colour properties are
// kept for call-site compatibility.
Controls.ComboBox {
    id: control
    property color foregroundColor
    property color mutedColor
    property color accentColor
}
