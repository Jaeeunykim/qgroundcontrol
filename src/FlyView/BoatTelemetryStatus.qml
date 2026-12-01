import QtQuick

import QGroundControl
import QGroundControl.Controls

Rectangle {
    id: root

    property var vehicle: null
    property real maximumWidth: 400
    readonly property var staleStreams: vehicle && vehicle.boat ? vehicle.staleBoatTelemetry : []
    readonly property real padding: ScreenTools.defaultFontPixelWidth

    width: Math.max(0, Math.min(maximumWidth, ScreenTools.defaultFontPixelWidth * 50))
    height: warningLabel.implicitHeight + padding * 2
    visible: enabled && staleStreams.length > 0 && width > padding * 2
    color: qgcPal.window
    radius: padding / 2
    border.color: qgcPal.warningText

    QGCPalette { id: qgcPal }

    QGCLabel {
        id: warningLabel
        objectName: "boatTelemetryWarning"
        x: root.padding
        y: root.padding
        width: Math.max(0, root.width - root.padding * 2)
        wrapMode: Text.WordWrap
        color: qgcPal.warningText
        text: qsTr("Telemetry expired: %1. Waiting for new data.").arg(root.staleStreams.join(", "))
        Accessible.role: Accessible.StaticText
        Accessible.name: text
    }
}
