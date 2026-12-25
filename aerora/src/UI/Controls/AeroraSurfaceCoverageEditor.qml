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
            objectName: "surfaceCoveragePathProblem"
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: qgcPal.warningText
            visible: text !== ""
            text: root.missionItem ? root.missionItem.pathProblem : ""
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
            text: qsTr("Obstructions")
            font.bold: true
        }

        QGCLabel {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font.pointSize: ScreenTools.smallFontPointSize
            text: qsTr("The path is checked, not rerouted: a pass or a travel leg inside an obstruction's clearance blocks upload. Height is the top of the obstruction above launch, and everything below it counts as blocked.")
        }

        Repeater {
            model: root.missionItem ? root.missionItem.obstructions : null

            delegate: ColumnLayout {
                id: obstructionDelegate

                required property int index
                required property var object

                readonly property bool _editing: root.missionItem.editedObstruction === index

                Layout.fillWidth: true

                QGCLabel {
                    text: qsTr("Obstruction %1").arg(obstructionDelegate.index + 1)
                }

                FactTextFieldGrid {
                    Layout.fillWidth: true
                    factList: [ obstructionDelegate.object.height, obstructionDelegate.object.clearance ]
                    factLabels: [ qsTr("Top above launch"), qsTr("Clearance") ]
                }

                RowLayout {
                    Layout.fillWidth: true

                    QGCButton {
                        objectName: "surfaceCoverageEditObstruction"
                        Layout.fillWidth: true
                        text: obstructionDelegate._editing ? qsTr("Done") : qsTr("Edit on map")
                        onClicked: root.missionItem.editedObstruction = obstructionDelegate._editing ? -1 : obstructionDelegate.index
                    }

                    QGCButton {
                        objectName: "surfaceCoverageRemoveObstruction"
                        Layout.fillWidth: true
                        text: qsTr("Remove")
                        onClicked: root.missionItem.removeObstruction(obstructionDelegate.index)
                    }
                }
            }
        }

        QGCButton {
            objectName: "surfaceCoverageAddObstruction"
            Layout.fillWidth: true
            text: qsTr("Add obstruction")
            onClicked: root.missionItem.addObstruction()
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
