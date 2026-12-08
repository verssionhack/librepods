import QtQuick 2.15
import QtQuick.Controls 2.15

Column {
    id: root

    property string title: ""
    property string footer: ""
    default property alias content: innerColumn.data

    SystemPalette { id: sysPal }
    readonly property bool darkMode: sysPal.window.hslLightness < sysPal.windowText.hslLightness

    width: parent ? parent.width : 420
    spacing: 6

    Label {
        visible: root.title !== ""
        text: root.title
        font.pixelSize: 12
        font.weight: Font.DemiBold
        color: root.darkMode ? "#AEAEB2" : "#6E6E73"
        leftPadding: 10
    }

    Rectangle {
        width: root.width
        height: innerColumn.implicitHeight + 2
        radius: 10
        color: root.darkMode ? "#2B2B2E" : "#FFFFFF"
        border.width: 1
        border.color: root.darkMode ? "#3A3A3D" : "#E2E2E7"

        Column {
            id: innerColumn
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.topMargin: 1
            spacing: 0
        }
    }

    Label {
        visible: root.footer !== ""
        text: root.footer
        width: root.width
        wrapMode: Text.WordWrap
        font.pixelSize: 11
        color: root.darkMode ? "#8E8E93" : "#6E6E73"
        leftPadding: 10
        rightPadding: 10
    }
}
