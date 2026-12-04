import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls
import QGroundControl.FactControls

/// The Plan view editor for the Surface Coverage item: the nine parameters `DG-MIS` settles.
///
/// \section zeros Why every field starts at zero and the editor says so
///
/// `DG-MIS` settles which parameters exist and settles that **no limit on any of them is settled**.
/// The metadata carries units and decimal places and no min, max or default, so each field starts
/// at zero. A working distance of zero is not a usable standoff, so the editor states that the plan
/// is not flyable rather than presenting zeros as a configuration.
Rectangle {
    id: root

    height: editorColumn.height + (_margin * 2)
    width: availableWidth
    color: qgcPal.windowShadeDark
    radius: _radius

    property var missionItem
    property real availableWidth: ScreenTools.defaultFontPixelWidth * 30

    readonly property real _margin: ScreenTools.defaultFontPixelWidth / 2
    readonly property real _radius: ScreenTools.defaultFontPixelWidth / 2
    readonly property bool _hasPasses: root.missionItem && root.missionItem.layerCount > 0

    QGCPalette {
        id: qgcPal
        colorGroupEnabled: true
    }

    ColumnLayout {
        id: editorColumn
        anchors.margins: root._margin
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        spacing: ScreenTools.defaultFontPixelHeight / 2

        QGCLabel {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font.pointSize: ScreenTools.smallFontPointSize
            color: qgcPal.warningText
            visible: !root._hasPasses
            text: qsTr("No passes: set a surface height and a pass interval. This plan is not flyable.")
        }

        QGCLabel {
            text: qsTr("Geometry")
            font.bold: true
        }

        FactTextFieldGrid {
            Layout.fillWidth: true
            factList: root.missionItem
                      ? [ root.missionItem.surfaceHeight,
                          root.missionItem.workingDistance,
                          root.missionItem.passInterval ]
                      : []
        }

        QGCLabel {
            text: qsTr("Altitudes")
            font.bold: true
        }

        FactTextFieldGrid {
            Layout.fillWidth: true
            factList: root.missionItem
                      ? [ root.missionItem.entryAltitude,
                          root.missionItem.startAltitude ]
                      : []
        }

        QGCLabel {
            text: qsTr("Pass")
            font.bold: true
        }

        FactTextFieldGrid {
            Layout.fillWidth: true
            factList: root.missionItem
                      ? [ root.missionItem.passSpeed,
                          root.missionItem.passDirection,
                          root.missionItem.actionInterval ]
                      : []
        }

        QGCLabel {
            text: qsTr("Payload capability")
            font.bold: true
        }

        FactTextFieldGrid {
            Layout.fillWidth: true
            factList: root.missionItem ? [ root.missionItem.capabilityRequired ] : []
        }

        QGCLabel {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font.pointSize: ScreenTools.smallFontPointSize
            // States the boundary rather than implying the station actuates: DG-MIS routes payload
            // action through a capability token the payload controller resolves.
            text: qsTr("A capability token the payload controller resolves. The station does not actuate the payload.")
        }
    }
}
