import QtQuick
import QtQml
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

    objectName: "aeroraSurfaceCoverageMapVisual"

    property var map                ///< Map control to place item in
    property var vehicle            ///< Unused, set by MissionItemMapVisual
    property bool interactive: true

    /// MissionItemMapVisual supplies the item as the `object` role of its delegate context rather than as a
    /// property, which is how every stock visual reads it.
    // qmllint disable unqualified
    property var missionItem: typeof object !== "undefined" ? object : null
    // qmllint enable unqualified

    readonly property bool _editable: root.interactive && root.missionItem !== null
                                      && root.missionItem.isCurrentItem && !root.missionItem.flyView
    readonly property int _editedObstruction: root.missionItem ? root.missionItem.editedObstruction : -1
    readonly property bool _pathBlocked: root.missionItem !== null && root.missionItem.obstructionProblem !== ""

    QGCPalette {
        id: qgcPal
        colorGroupEnabled: true
    }

    // Loaded only with an item: QGCMapPolygonVisuals dereferences its polygon unconditionally.
    Loader {
        active: root.missionItem !== null

        sourceComponent: Item {
            // The worked surface, which the operator edits. Released while an obstruction is being edited so
            // that two polygon toolbars never overlap.
            QGCMapPolygonVisuals {
                objectName: "aeroraSurfaceOutlineVisual"
                mapControl: root.map
                mapPolygon: root.missionItem.surfacePolygon
                interactive: root._editable && root._editedObstruction < 0
                borderWidth: 2
                borderColor: "white"
                interiorColor: "transparent"
            }

            // The standoff path, which the aircraft flies.
            QGCMapPolygonVisuals {
                mapControl: root.map
                mapPolygon: root.missionItem.flightPolygon
                interactive: false
                borderWidth: 2
                borderColor: root._pathBlocked ? qgcPal.colorRed : qgcPal.colorGreen
                interiorColor: "transparent"
            }
        }
    }

    // Parented explicitly for the reason GeoFenceMapVisuals records: a menu inside an Instantiator delegate
    // without a visual parent crashes.
    Instantiator {
        model: root.missionItem ? root.missionItem.obstructions : null

        delegate: QGCMapPolygonVisuals {
            required property int index
            required property var object

            objectName: "aeroraObstructionVisual"
            parent: root
            mapControl: root.map
            mapPolygon: object.polygon
            interactive: root._editable && root._editedObstruction === index
            borderWidth: 2
            borderColor: qgcPal.colorOrange
            interiorColor: qgcPal.colorOrange
            interiorOpacity: 0.4
        }
    }

    Component.onCompleted: {
        if (!root.missionItem) {
            console.warn("AeroraSurfaceCoverageMapVisual: no missionItem, nothing will be drawn")
        }
    }
}
