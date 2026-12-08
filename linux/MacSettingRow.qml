import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Item {
    id: root

    property string title: ""
    property string subtitle: ""
    property bool showDivider: true
    default property alias trailing: trailingSlot.data

    SystemPalette { id: sysPal }
    readonly property bool darkMode: sysPal.window.hslLightness < sysPal.windowText.hslLightness

    width: parent ? parent.width : 420
    implicitHeight: Math.max(42, rowLayout.implicitHeight + 18)

    RowLayout {
        id: rowLayout
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        spacing: 12

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2

            Label {
                Layout.fillWidth: true
                text: root.title
                font.pixelSize: 13
                color: root.darkMode ? "#F5F5F7" : "#1D1D1F"
                elide: Text.ElideRight
            }

            Label {
                visible: root.subtitle !== ""
                Layout.fillWidth: true
                text: root.subtitle
                font.pixelSize: 11
                color: root.darkMode ? "#8E8E93" : "#6E6E73"
                wrapMode: Text.WordWrap
            }
        }

        Row {
            id: trailingSlot
            Layout.alignment: Qt.AlignVCenter | Qt.AlignRight
            spacing: 8
        }
    }

    Rectangle {
        visible: root.showDivider
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        height: 1
        color: root.darkMode ? "#38383B" : "#E8E8EC"
    }
}
