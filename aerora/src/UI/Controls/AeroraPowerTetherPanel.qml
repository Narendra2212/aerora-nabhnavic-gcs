pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

/// `SCR-LIV-04` - what the aircraft is configured for on a dual-power airframe, and whether the
/// configuration is coherent.
///
/// Design record: 05-product-completion/16-dual-power-tether-and-battery-contract.md. `P7-PWR-006`
/// recorded this panel as blocked on an undefined tether item set. The item set is now defined, and
/// it is defined by the aircraft rather than by the station - two flash parameters and their
/// consequence.
///
/// \section notagauge Why this is a configuration panel and not a tether gauge
///
/// The obvious shape for a tether panel is a live reading: voltage, current, continuity. **None of
/// that exists on this airframe.** The 800 V supply terminates at the onboard DC-DC converter and
/// never reaches the flight controller, which has no sensing on it (design §4.1), and the
/// controller's outbound set carries no tether message or field at all (design §3). So
/// `AeroraUi.power`'s tether attachment and supply items are never-observed and nothing here reads
/// them. The exception is the tether mode number, which the accepted `DG-TLM` record lets the
/// aircraft report; its row appears only once a value has arrived.
///
/// What the aircraft can be asked is how it is **configured**, through `AeroraUi.dualPower`. That
/// is a weaker statement than a live reading and it is the true one, so every row below is labelled
/// as configuration rather than as state.
///
/// \section interlock The row this panel exists for
///
/// There is no single tethered setting. `BAT_TETHERED` selects tether power and disables the
/// battery failsafe; `TETHER_MODE` clamps the geofence to the tether length. They are independent,
/// both set by hand while disarmed, and nothing on the aircraft enforces their agreement. The
/// dangerous disagreement is tether power with an untethered fence: the energy failsafe is disarmed
/// while the fence still permits flight beyond tether length.
///
/// Before this panel that disagreement was invisible, because nothing read either parameter.
///
/// \section reserve Why the reserve row can only report an unknown
///
/// The battery is carried for safe landing, and the two sources are diode-OR'd, so failover is
/// passive, automatic and unreported. But tether power disables the battery sensor, so while the
/// battery is serving as a reserve its charge is not tracked (design §4.4). This panel therefore
/// states that the reserve is not tracked instead of showing a last-known figure, which would read
/// as a live reserve. Whether flight may proceed on that basis is a product judgement recorded in
/// design §7; the station reports the unknown either way.
///
/// \section shape Why this roots at QGCGroupBox
///
/// The same control `AeroraLinkStatePanel` and `AeroraMissionProgressPanel` root at, and for more
/// than consistency. `QGCGroupBox` supplies the background, the title label and the `qgcPal`
/// instance, and it sizes itself from its content as a `Control`. An earlier version of this file
/// hand-rolled a `Rectangle` with its own colour, opacity and `implicitHeight` bound to the inner
/// layout, which reimplemented all of that and failed the Linux integration leg; rooting at the
/// control the siblings use removes the geometry question entirely.
///
/// \section readonly Read-only
///
/// Nothing here writes a parameter, corrects the interlock or sends anything to the aircraft. The
/// station cannot know which of the two parameters is the mistaken one, and the aircraft accepts a
/// parameter write only while disarmed.
QGCGroupBox {
    id: root

    objectName: "aeroraPowerTetherPanel"

    /// The dual-power configuration service, or null. Null is a normal, displayable state - a
    /// vehicle that is not this firmware has none - and the panel says so rather than hiding, which
    /// is the convention `AeroraLinkStatePanel` sets for a null service.
    ///
    /// Defaulted rather than `required`: the foundation suite creates every module document
    /// straight out of the resource to check it loads, and a required property turns that into a
    /// creation failure.
    property var dualPower: null

    /// Supplies the one tether value the aircraft reports, `aeroraPower.tetherMode`.
    property var vehicle: null

    title: qsTr("Power configuration")

    readonly property var _tetherMode: root.vehicle && (root.vehicle.factGroupNames.indexOf("aeroraPower") !== -1)
                                       ? root.vehicle.getFactGroup("aeroraPower").stateValue("tetherMode")
                                       : null

    /// True only when the aircraft is known to be on tether power. Never derived from the fence
    /// mode, which is a different parameter with a different meaning.
    readonly property bool _tethered: !!root.dualPower && root.dualPower.powerSourceKnown
                                      && root.dualPower.tetherPowerConfigured

    /// The interlock disagreement. Requires both parameters to have been read: with nothing read
    /// both default to false and a raw comparison would report agreement.
    readonly property bool _interlockBroken: !!root.dualPower && root.dualPower.interlockKnown
                                             && !root.dualPower.interlockConsistent

    /// Declared here even though `QGCGroupBox` has one of its own. Its `qgcPal` is an id inside
    /// that document's scope, so a derived document cannot reach it - `qmllint` reports every
    /// `qgcPal` read in this file as unqualified without this, which is the same class of name as
    /// `vehicleComponent` on the setup pages. The Analyze screens declare their own for the same
    /// reason.
    QGCPalette {
        id: qgcPal
        colorGroupEnabled: root.enabled
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        QGCLabel {
            Layout.fillWidth: true
            visible: !root.dualPower
            text: qsTr("No power configuration is reported for this vehicle.")
            color: qgcPal.warningText
            font.pointSize: ScreenTools.smallFontPointSize
            wrapMode: Text.WordWrap
        }

        // ------------------------------------------------------------------ Configured source

        AeroraOverlayValueRow {
            Layout.fillWidth: true
            visible: !!root.dualPower
            label: qsTr("Configured source")
            unknown: !root.dualPower || !root.dualPower.powerSourceKnown
            valueText: root._tethered ? qsTr("Tether") : qsTr("Battery")
        }

        // ------------------------------------------------------------------ The reserve

        AeroraOverlayValueRow {
            Layout.fillWidth: true
            visible: !!root.dualPower
            label: qsTr("Landing reserve")
            // Unknown and cautioned together while tethered: this is the state in which the
            // aircraft is relying on a reserve nobody is measuring.
            unknown: !root.dualPower || root.dualPower.reserveCapacityUnknown
            caution: root._tethered
            valueText: qsTr("Tracked")
        }

        // ------------------------------------------------------------------ Configured fence

        AeroraOverlayValueRow {
            Layout.fillWidth: true
            visible: !!root.dualPower
            label: qsTr("Tether fence")
            unknown: !root.dualPower || !root.dualPower.fenceModeKnown
            valueText: {
                if (!root.dualPower || !root.dualPower.tetherFenceConfigured) {
                    return qsTr("Not applied")
                }
                if (!root.dualPower.fenceRadiusKnown) {
                    return qsTr("Applied, radius unread")
                }
                // "unconfirmed" is not editorial: the firmware marks this parameter's default a
                // PLACEHOLDER, so presenting the number alone would promote it to a settled limit.
                return qsTr("%1 m (unconfirmed)").arg(root.dualPower.tetherFenceRadiusMetres.toFixed(0))
            }
        }

        // ------------------------------------------------------------------ Reported mode

        AeroraOverlayValueRow {
            Layout.fillWidth: true
            visible: !!root._tetherMode && root._tetherMode.observed
            label: qsTr("Reported tether mode")
            // The number only: the DG-TLM record leaves the meaning of each mode unsettled.
            valueText: root._tetherMode ? root._tetherMode.fact.valueString : ""
        }

        // ------------------------------------------------------------------ The interlock

        AeroraOverlayValueRow {
            Layout.fillWidth: true
            visible: !!root.dualPower
            label: qsTr("Interlock")
            unknown: !root.dualPower || !root.dualPower.interlockKnown
            caution: root._interlockBroken
            valueText: root._interlockBroken ? qsTr("Disagree") : qsTr("Agree")
        }

        QGCLabel {
            Layout.fillWidth: true
            visible: root._interlockBroken
            // Names which combination is set, because the two disagreements have very different
            // consequences and an operator has to know which one they are looking at.
            text: root._tethered
                  ? qsTr("Tether power with an untethered fence: no battery failsafe is armed and the "
                         + "fence does not hold the aircraft within tether length.")
                  : qsTr("Battery power with a tethered fence: the fence is clamped to tether length "
                         + "while running on the battery.")
            color: qgcPal.warningText
            font.pointSize: ScreenTools.smallFontPointSize
            wrapMode: Text.WordWrap
        }

        // No standing prose, and no basis text. `SCR-LIV-01` publishes this column's bounds to the
        // map as a keep-out rect, and `AeroraFlyViewOverlayUITest` requires that rect to fit inside
        // the view and to stay clear of the view centre the map recenters on. Every panel here is
        // therefore charged for its height, and an explanatory paragraph that is always visible
        // spends the budget the next panel needs. `AeroraOverlayValueRow` carries no `basis` field
        // for the same reason, unlike `AeroraSelfReportRow` on the pages - the overlay is
        // glanceable and the page is where the reasoning lives. The only prose here is the
        // interlock line above, which appears solely when the interlock is broken.
    }
}
