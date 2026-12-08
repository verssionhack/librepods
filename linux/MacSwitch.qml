import QtQuick 2.15
import QtQuick.Controls 2.15

Switch {
    id: control

    SystemPalette { id: sysPal }
    readonly property bool darkMode: sysPal.window.hslLightness < sysPal.windowText.hslLightness

    implicitWidth: 38
    implicitHeight: 22
    padding: 0

    indicator: Rectangle {
        implicitWidth: 38
        implicitHeight: 22
        x: control.leftPadding
        y: (control.height - height) / 2
        radius: 11
        color: control.checked
               ? (control.darkMode ? "#0A84FF" : "#007AFF")
               : (control.darkMode ? "#3A3A3D" : "#D1D1D6")
        opacity: control.enabled ? 1.0 : 0.45

        Behavior on color {
            ColorAnimation { duration: 150; easing.type: Easing.OutCubic }
        }

        Rectangle {
            x: control.checked ? parent.width - width - 2 : 2
            y: 2
            width: 18
            height: 18
            radius: 9
            color: "#FFFFFF"
            border.width: 0.5
            border.color: Qt.rgba(0, 0, 0, 0.16)

            Behavior on x {
                NumberAnimation { duration: 150; easing.type: Easing.OutCubic }
            }
        }
    }

    contentItem: Item {}
}
