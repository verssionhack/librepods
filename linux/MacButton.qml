import QtQuick 2.15
import QtQuick.Controls 2.15

Button {
    id: control

    property bool primary: false

    SystemPalette { id: sysPal }
    readonly property bool darkMode: sysPal.window.hslLightness < sysPal.windowText.hslLightness

    implicitHeight: 28
    leftPadding: 12
    rightPadding: 12

    contentItem: Label {
        text: control.text
        font.pixelSize: 12
        font.weight: Font.Medium
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        color: control.primary
               ? "#FFFFFF"
               : (control.darkMode ? "#F5F5F7" : "#1D1D1F")
    }

    background: Rectangle {
        radius: 6
        color: {
            if (control.primary) {
                if (control.down) return control.darkMode ? "#0066CC" : "#005EC4"
                if (control.hovered) return control.darkMode ? "#2693FF" : "#1A86FF"
                return control.darkMode ? "#0A84FF" : "#007AFF"
            } else {
                if (control.down) return control.darkMode ? "#48484D" : "#D4D4D9"
                if (control.hovered) return control.darkMode ? "#424247" : "#DFDFE4"
                return control.darkMode ? "#3A3A3E" : "#E8E8ED"
            }
        }
        border.width: control.primary ? 0 : 1
        border.color: control.darkMode ? "#4A4A4F" : "#D2D2D7"

        Behavior on color {
            ColorAnimation { duration: 100 }
        }
    }
}
