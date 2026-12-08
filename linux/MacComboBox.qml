pragma ComponentBehavior: Bound

import QtQuick 2.15
import QtQuick.Controls 2.15

ComboBox {
    id: control

    SystemPalette { id: sysPal }
    readonly property bool darkMode: sysPal.window.hslLightness < sysPal.windowText.hslLightness

    implicitHeight: 26
    leftPadding: 10
    rightPadding: 26

    contentItem: Label {
        text: control.displayText
        font.pixelSize: 12
        color: control.darkMode ? "#F5F5F7" : "#1D1D1F"
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    indicator: Rectangle {
        x: control.width - width - 4
        y: (control.height - height) / 2
        width: 18
        height: 18
        radius: 4
        color: control.darkMode ? "#0A84FF" : "#007AFF"

        Label {
            anchors.centerIn: parent
            text: "↕"
            font.pixelSize: 10
            font.weight: Font.Bold
            color: "#FFFFFF"
        }
    }

    background: Rectangle {
        radius: 6
        color: control.down
               ? (control.darkMode ? "#46464B" : "#DCDCE1")
               : (control.darkMode ? "#3A3A3E" : "#FFFFFF")
        border.width: 1
        border.color: control.darkMode ? "#4D4D52" : "#CFCFD5"
    }

    delegate: ItemDelegate {
        id: itemDel
        required property int index
        required property var modelData
        width: control.popup.width - 8
        height: 26
        highlighted: control.highlightedIndex === index

        contentItem: Label {
            text: itemDel.modelData
            font.pixelSize: 12
            color: itemDel.highlighted
                   ? "#FFFFFF"
                   : (control.darkMode ? "#F5F5F7" : "#1D1D1F")
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }

        background: Rectangle {
            radius: 5
            color: itemDel.highlighted
                   ? (control.darkMode ? "#0A84FF" : "#007AFF")
                   : "transparent"
        }
    }

    popup: Popup {
        y: control.height + 4
        width: Math.max(control.width, 160)
        padding: 4

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.popup.visible ? control.delegateModel : null
            currentIndex: control.highlightedIndex
            spacing: 1
        }

        background: Rectangle {
            radius: 8
            color: control.darkMode ? "#2E2E32" : "#FFFFFF"
            border.width: 1
            border.color: control.darkMode ? "#4A4A4F" : "#D2D2D7"
        }
    }
}
