pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

/// `SCR-LIV-03` - what the aircraft reports about its paint and sprayer.
///
/// Read-only: the payload controller on the aircraft owns the sprayer and its emergency stop, and the station
/// has no path to either. Values come from the vehicle's `aeroraPayload` fact group.
///
/// Hidden until the first value arrives, because this column covers the map and an aircraft without a sprayer
/// would otherwise show a block of unknowns for the whole flight. Once shown it stays, so a sprayer that stops
/// reporting is seen as old or unknown rather than disappearing.
QGCGroupBox {
    id: root

    objectName: "aeroraPayloadPanel"

    property var vehicle: null

    title: qsTr("Paint and spray")

    readonly property var _group: root.vehicle && (root.vehicle.factGroupNames.indexOf("aeroraPayload") !== -1)
                                  ? root.vehicle.getFactGroup("aeroraPayload")
                                  : null
    readonly property var _paint: root._group ? root._group.stateValue("paintRemainingVolume") : null
    readonly property var _flow: root._group ? root._group.stateValue("sprayRate") : null
    readonly property var _spray: root._group ? root._group.stateValue("sprayEnabled") : null
    readonly property var _stop: root._group ? root._group.stateValue("payloadEmergencyStop") : null

    visible: !!root._group && root._group.telemetryAvailable

    function _old(item) {
        return !!item && (item.stateClass === AeroraTelemetryState.Stale)
    }

    /// An empty string for a value never reported, which AeroraOverlayValueRow shows as Unknown. `names` gives
    /// the words for a coded value; a code without one is shown as its number.
    function _text(item, names) {
        if (!item || !item.observed) {
            return ""
        }
        const name = names[item.fact.rawValue]
        const text = name !== undefined ? name : (item.fact.valueString + " " + item.fact.units).trim()
        return root._old(item) ? qsTr("%1 (old)").arg(text) : text
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        AeroraOverlayValueRow {
            Layout.fillWidth: true
            label: qsTr("Paint left")
            unknown: !root._paint || !root._paint.observed
            caution: root._old(root._paint)
            valueText: root._text(root._paint, [])
        }

        AeroraOverlayValueRow {
            Layout.fillWidth: true
            label: qsTr("Flow")
            unknown: !root._flow || !root._flow.observed
            caution: root._old(root._flow)
            valueText: root._text(root._flow, [])
        }

        AeroraOverlayValueRow {
            Layout.fillWidth: true
            label: qsTr("Spray")
            unknown: !root._spray || !root._spray.observed
            caution: root._old(root._spray)
            valueText: root._text(root._spray, [qsTr("Off"), qsTr("On")])
        }

        AeroraOverlayValueRow {
            Layout.fillWidth: true
            label: qsTr("Emergency stop")
            unknown: !root._stop || !root._stop.observed
            // Anything but a current "inactive" needs the operator's attention.
            caution: !!root._stop && root._stop.observed && (root._old(root._stop) || (root._stop.fact.rawValue !== 0))
            valueText: root._text(root._stop, [qsTr("Inactive"), qsTr("Active")])
        }
    }
}
