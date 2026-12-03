import QtQuick

import QGroundControl
import QGroundControl.Controls

/// The GeoMap-native visual for the Surface Coverage item.
///
/// Supplied rather than inherited, and that is the point of its existence. `GeoMapMissionItems.qml`
/// guards on a non-empty `geoMapVisualQML()`, so an item without one is invisible on the GeoMap
/// engine with no error of any kind. The engine is selected by `flyViewSettings.useGeoMapEngine`
/// and needs a restart to change, so an item missing this works for one operator and is invisible
/// to another. Every upstream coverage pattern inherits the empty default.
Item {
    id: root

    property var map
    property var missionItem
    property bool interactive: false

    // Deliberately minimal rather than a second full editor. The GeoMap engine is a viewer here: it
    // shows where the worked surface is, and editing stays on the Plan view visual.
    Repeater {
        model: root.missionItem && root.missionItem.surfacePolygon
               ? root.missionItem.surfacePolygon.pathModel
               : null

        delegate: Item {}
    }

    Component.onCompleted: {
        if (!root.missionItem) {
            console.warn("AeroraSurfaceCoverageGeoMapVisual: no missionItem, nothing will be drawn")
        }
    }
}
