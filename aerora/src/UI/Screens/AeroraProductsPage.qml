pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls
import QGroundControl.AnalyzeView

/// `SCR-FLT-03` - the products this station knows, and a form that adds one.
///
/// A product is a station record used to check a connected aircraft against what the operator expects. Adding
/// one sends nothing to an aircraft and enables no control.
AnalyzePage {
    id: root

    pageComponent: pageComponent
    pageDescription: qsTr("The aircraft products this station knows. Add a product by giving it a name and "
                          + "choosing its airframe.")
    allowPopout: true

    objectName: "aeroraProductsPage"

    readonly property var _vehicle: QGroundControl.multiVehicleManager.activeVehicle
    readonly property string _airframe: root._vehicle ? AeroraProducts.airframeName(root._vehicle) : ""

    /// Reads `products` so that it is worked out again when the list changes.
    readonly property var _matches: AeroraProducts.products && root._vehicle ? AeroraProducts.matching(root._vehicle)
                                                                              : []

    function _connectedText() {
        if (!root._vehicle) {
            return qsTr("No aircraft is connected.")
        }
        if (root._airframe === "") {
            return qsTr("The connected aircraft reports a type this station has no airframe for: %1")
                .arg(root._vehicle.vehicleTypeString)
        }
        if (root._matches.length === 0) {
            return qsTr("%1. No product here has this airframe.").arg(root._airframe)
        }
        return qsTr("%1. Matches: %2").arg(root._airframe).arg(root._matches.join(", "))
    }

    Component {
        id: pageComponent

        QGCFlickable {
            objectName: "aeroraProducts_flickable"

            width: root.availableWidth
            height: root.availableHeight
            contentHeight: productsColumn.height
            flickableDirection: Flickable.VerticalFlick

            ColumnLayout {
                id: productsColumn

                width: root.availableWidth
                spacing: ScreenTools.defaultFontPixelHeight

                AeroraSelfReportRow {
                    objectName: "aeroraProducts_connected"
                    Layout.fillWidth: true
                    label: qsTr("Connected aircraft")
                    warning: !!root._vehicle && root._matches.length === 0
                    statusText: root._connectedText()
                    basis: qsTr("Compared by the airframe type the aircraft reports.")
                }

                QGCLabel {
                    text: qsTr("Products")
                    font.bold: true
                }

                Repeater {
                    model: AeroraProducts.products

                    RowLayout {
                        id: productRow

                        required property var modelData

                        Layout.fillWidth: true
                        spacing: ScreenTools.defaultFontPixelWidth

                        QGCLabel {
                            objectName: "aeroraProducts_row"
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: (productRow.modelData.tether ? qsTr("%1 - %2, battery and tether")
                                                               : qsTr("%1 - %2, battery only"))
                                .arg(productRow.modelData.name).arg(productRow.modelData.airframeName)
                        }

                        QGCButton {
                            objectName: "aeroraProducts_removeButton"
                            text: qsTr("Remove")
                            visible: !productRow.modelData.builtIn
                            onClicked: AeroraProducts.remove(productRow.modelData.name)
                        }
                    }
                }

                QGCLabel {
                    text: qsTr("Add a product")
                    font.bold: true
                }

                QGCTextField {
                    id: nameField

                    objectName: "aeroraProducts_nameField"
                    Layout.fillWidth: true
                    placeholderText: qsTr("Name")
                    maximumLength: 40
                }

                QGCComboBox {
                    id: airframeCombo

                    objectName: "aeroraProducts_airframeCombo"
                    Layout.fillWidth: true
                    model: AeroraProducts.airframes
                    textRole: "name"
                    valueRole: "id"
                }

                QGCLabel {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    visible: airframeCombo.currentIndex >= 0
                             && !AeroraProducts.airframes[airframeCombo.currentIndex].flightCommands
                    text: qsTr("This station cannot send take off, land and the other flight commands to this "
                               + "airframe yet.")
                }

                QGCCheckBox {
                    id: tetherCheck

                    objectName: "aeroraProducts_tetherCheck"
                    text: qsTr("Can fly on the tether")
                }

                QGCLabel {
                    id: problemLabel

                    objectName: "aeroraProducts_problem"
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    visible: text !== ""
                }

                QGCButton {
                    objectName: "aeroraProducts_addButton"
                    text: qsTr("Add product")
                    onClicked: {
                        problemLabel.text =
                            AeroraProducts.add(nameField.text, airframeCombo.currentValue, tetherCheck.checked)
                        if (problemLabel.text === "") {
                            nameField.text = ""
                            tetherCheck.checked = false
                        }
                    }
                }
            }
        }
    }
}
