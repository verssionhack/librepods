import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Window 2.15

Window {
    id: root
    title: qsTr("Magic Cloud Keys")
    flags: Qt.Dialog
    modality: Qt.WindowModal

    SystemPalette { id: systemPalette }
    readonly property bool darkMode: systemPalette.window.hslLightness < systemPalette.windowText.hslLightness
    color: darkMode ? "#1E1E20" : "#F5F5F7"

    width: 310
    height: 370
    minimumWidth: 280
    minimumHeight: 340

    property string irk: ""
    property string encKey: ""

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 14

        Label {
            Layout.fillWidth: true
            text: qsTr("Magic Cloud Keys")
            horizontalAlignment: Text.AlignHCenter
            font.pixelSize: 15
            font.weight: Font.DemiBold
            color: root.darkMode ? "#FFFFFF" : "#1D1D1F"
        }

        Rectangle {
            id: qrContainer
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 14
            color: "#FFFFFF"
            border.width: 1
            border.color: root.darkMode ? "#3A3A3D" : "#E2E2E7"

            Image {
                id: qrCodeImage
                anchors.centerIn: parent
                width: Math.min(parent.width - 24, parent.height - 24)
                height: width
                fillMode: Image.PreserveAspectFit
                source: "image://qrcode/" + root.encKey + ";" + root.irk

                BusyIndicator {
                    anchors.centerIn: parent
                    running: qrCodeImage.status === Image.Loading
                }

                Label {
                    anchors.centerIn: parent
                    visible: qrCodeImage.status === Image.Error
                    text: qsTr("Failed to generate QR code")
                    color: "#6E6E73"
                }
            }
        }

        Label {
            Layout.fillWidth: true
            text: qsTr("Scan this QR code to transfer your AirPods keys to another device.")
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            color: root.darkMode ? "#98989F" : "#6E6E73"
            font.pixelSize: 12
        }

        MacButton {
            Layout.alignment: Qt.AlignHCenter
            primary: true
            text: qsTr("Done")
            onClicked: root.close()
        }
    }
}
