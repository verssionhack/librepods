pragma ComponentBehavior: Bound

import QtQuick 2.15
import QtQuick.Controls 2.15

Control {
    id: root

    property var model: ["Option 1", "Option 2"]
    property int currentIndex: 0

    SystemPalette { id: sysPal }
    readonly property bool darkMode: sysPal.window.hslLightness < sysPal.windowText.hslLightness

    readonly property color trackColor: darkMode ? "#1C1C1E" : "#E5E5EA"
    readonly property color thumbColor: darkMode ? "#3A3A3E" : "#FFFFFF"
    readonly property color thumbBorderColor: darkMode ? "#525258" : "#D2D2D7"
    readonly property color textColor: darkMode ? "#AEAEB2" : "#6E6E73"
    readonly property color selectedTextColor: darkMode ? "#FFFFFF" : "#1D1D1F"

    padding: 3
    implicitHeight: 32
    implicitWidth: Math.max(240, model.length * 100)

    focusPolicy: Qt.StrongFocus
    activeFocusOnTab: true

    background: Rectangle {
        radius: 8
        color: root.trackColor
        border.width: 1
        border.color: root.darkMode ? "#323236" : "#D8D8DE"
    }

    contentItem: Item {
        id: trackArea
        readonly property int segCount: Math.max(1, root.model.length)
        readonly property real segWidth: width / segCount

        // Sliding macOS indicator thumb
        Rectangle {
            id: thumb
            y: 0
            x: Math.max(0, Math.min(trackArea.segCount - 1, root.currentIndex)) * trackArea.segWidth
            width: trackArea.segWidth
            height: trackArea.height
            radius: 6
            color: root.thumbColor
            border.width: 1
            border.color: root.thumbBorderColor

            Behavior on x {
                NumberAnimation { duration: 180; easing.type: Easing.OutCubic }
            }
        }

        Row {
            anchors.fill: parent
            spacing: 0

            Repeater {
                model: root.model

                delegate: MouseArea {
                    id: segItem
                    required property int index
                    required property string modelData
                    width: trackArea.segWidth
                    height: trackArea.height
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor

                    onClicked: {
                        if (root.currentIndex !== index) {
                            root.currentIndex = index
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        width: parent.width - 8
                        text: segItem.modelData
                        font.pixelSize: 12
                        font.weight: root.currentIndex === segItem.index ? Font.DemiBold : Font.Normal
                        color: root.currentIndex === segItem.index
                               ? root.selectedTextColor
                               : (segItem.containsMouse ? (root.darkMode ? "#E5E5EA" : "#1D1D1F") : root.textColor)
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight

                        Behavior on color {
                            ColorAnimation { duration: 120 }
                        }
                    }
                }
            }
        }
    }

    Keys.onPressed: event => {
        if (event.key === Qt.Key_Left && root.currentIndex > 0) {
            root.currentIndex--
            event.accepted = true
        } else if (event.key === Qt.Key_Right && root.currentIndex < root.model.length - 1) {
            root.currentIndex++
            event.accepted = true
        } else if (event.key === Qt.Key_Home) {
            root.currentIndex = 0
            event.accepted = true
        } else if (event.key === Qt.Key_End) {
            root.currentIndex = root.model.length - 1
            event.accepted = true
        }
    }
}
