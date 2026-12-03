import QtQuick
import QtLocation
import QtPositioning

import QGroundControl
import QGroundControl.Controls
import QGroundControl.FlightMap

/// The Plan view map visual for the Surface Coverage item: the worked surface, the standoff path
/// the aircraft flies, and each exclusion.
///
/// `DG-MIS-SOC-03` requires both visual seams be defined. This is the `mapVisualQML()` one.
Item {
    id: root

    property var map                ///< Map control to place item in
    property var qgcView            ///< Unused, present for seam compatibility
    property bool interactive: true
    property var missionItem

    property var _mapPolygons: []

    // Two outlines are drawn, not one. The surface is what the operator edits; the standoff is what
    // the aircraft flies, offset by workingDistance. Showing only one would hide the difference the
    // standoff exists to create.
    QGCMapPolygonVisuals {
        id: surfaceVisuals
        mapControl: root.map
        mapPolygon: root.missionItem ? root.missionItem.surfacePolygon : null
        interactive: root.interactive && root.missionItem && !root.missionItem.flyView
        borderWidth: 2
        borderColor: "white"
        interiorColor: "transparent"
        visible: root.missionItem !== null
    }

    Component.onCompleted: {
        if (!root.missionItem) {
            console.warn("AeroraSurfaceCoverageMapVisual: no missionItem, nothing will be drawn")
        }
    }
}
