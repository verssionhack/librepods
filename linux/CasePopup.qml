pragma ComponentBehavior: Bound

import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Window 2.15

Window {
    id: popupWindow
    width: 348
    height: 272
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.Tool
    color: "transparent"
    visible: false
    title: "LibrePods Case"

    SystemPalette { id: sysPal }
    readonly property bool darkMode: sysPal.window.hslLightness < sysPal.windowText.hslLightness

    function showPopup() {
        var scr = Screen
        if (scr) {
            popupWindow.x = scr.desktopAvailableWidth - popupWindow.width - 20
            popupWindow.y = scr.desktopAvailableHeight - popupWindow.height - 20
        }
        card.opacity = 0
        card.scale = 0.94
        autoHideTimer.restart()
        popupWindow.visible = true
        popupWindow.raise()
        appearAnim.restart()
    }

    function hidePopup() {
        autoHideTimer.stop()
        popupWindow.visible = false
    }

    ParallelAnimation {
        id: appearAnim
        NumberAnimation { target: card; property: "opacity"; to: 1.0; duration: 180; easing.type: Easing.OutCubic }
        NumberAnimation { target: card; property: "scale"; to: 1.0; duration: 180; easing.type: Easing.OutCubic }
    }

    Timer {
        id: autoHideTimer
        interval: 8000
        onTriggered: popupWindow.visible = false
    }

    Rectangle {
        id: card
        anchors.fill: parent
        anchors.margins: 6
        radius: 20
        color: popupWindow.darkMode ? "#F2242428" : "#F5FAFAFC"
        border.width: 1
        border.color: popupWindow.darkMode ? "#45FFFFFF" : "#25000000"

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 18
            spacing: 14

            // macOS popover title row
            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Rectangle {
                    width: 8
                    height: 8
                    radius: 4
                    color: airPodsTrayApp.airpodsConnected ? "#30D158" : "#8E8E93"
                }

                Label {
                    Layout.fillWidth: true
                    text: airPodsTrayApp.deviceInfo.deviceName !== "" ? airPodsTrayApp.deviceInfo.deviceName : qsTr("AirPods")
                    color: popupWindow.darkMode ? "#FFFFFF" : "#1D1D1F"
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }

                Rectangle {
                    width: 22
                    height: 22
                    radius: 11
                    color: closeArea.containsMouse
                           ? (popupWindow.darkMode ? "#4A4A4F" : "#D8D8DE")
                           : (popupWindow.darkMode ? "#36363A" : "#E5E5EA")

                    Label {
                        anchors.centerIn: parent
                        text: "✕"
                        font.pixelSize: 10
                        font.weight: Font.Bold
                        color: popupWindow.darkMode ? "#D1D1D6" : "#6E6E73"
                    }

                    MouseArea {
                        id: closeArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: popupWindow.hidePopup()
                    }
                }
            }

            // Battery visual card
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 12
                color: popupWindow.darkMode ? "#2E2E32" : "#FFFFFF"
                border.width: 1
                border.color: popupWindow.darkMode ? "#3C3C40" : "#E5E5EA"

                Row {
                    anchors.centerIn: parent
                    spacing: 10

                    PodColumn {
                        visible: airPodsTrayApp.deviceInfo.battery.leftPodAvailable
                        inEar: airPodsTrayApp.deviceInfo.leftPodInEar
                        iconSource: "qrc:/icons/assets/" + airPodsTrayApp.deviceInfo.podIcon
                        batteryLevel: airPodsTrayApp.deviceInfo.battery.leftPodLevel
                        isCharging: airPodsTrayApp.deviceInfo.battery.leftPodCharging
                        indicator: "L"
                    }

                    PodColumn {
                        visible: airPodsTrayApp.deviceInfo.battery.rightPodAvailable
                        inEar: airPodsTrayApp.deviceInfo.rightPodInEar
                        iconSource: "qrc:/icons/assets/" + airPodsTrayApp.deviceInfo.podIcon
                        batteryLevel: airPodsTrayApp.deviceInfo.battery.rightPodLevel
                        isCharging: airPodsTrayApp.deviceInfo.battery.rightPodCharging
                        indicator: "R"
                    }

                    PodColumn {
                        visible: airPodsTrayApp.deviceInfo.battery.caseAvailable
                        inEar: true
                        iconSource: "qrc:/icons/assets/" + airPodsTrayApp.deviceInfo.caseIcon
                        batteryLevel: airPodsTrayApp.deviceInfo.battery.caseLevel
                        isCharging: airPodsTrayApp.deviceInfo.battery.caseCharging
                    }

                    PodColumn {
                        visible: airPodsTrayApp.deviceInfo.battery.headsetAvailable
                        inEar: true
                        iconSource: "qrc:/icons/assets/" + airPodsTrayApp.deviceInfo.podIcon
                        batteryLevel: airPodsTrayApp.deviceInfo.battery.headsetLevel
                        isCharging: airPodsTrayApp.deviceInfo.battery.headsetCharging
                    }

                    Label {
                        visible: !airPodsTrayApp.deviceInfo.battery.leftPodAvailable &&
                                 !airPodsTrayApp.deviceInfo.battery.rightPodAvailable &&
                                 !airPodsTrayApp.deviceInfo.battery.caseAvailable &&
                                 !airPodsTrayApp.deviceInfo.battery.headsetAvailable
                        text: qsTr("Open case near PC to read battery")
                        font.pixelSize: 12
                        color: popupWindow.darkMode ? "#8E8E93" : "#6E6E73"
                    }
                }
            }

            // Action footer
            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                MacButton {
                    visible: !airPodsTrayApp.airpodsConnected
                    Layout.fillWidth: true
                    primary: true
                    text: qsTr("Connect")
                    onClicked: {
                        airPodsTrayApp.connectSavedAirPods()
                        autoHideTimer.restart()
                    }
                }

                MacButton {
                    visible: airPodsTrayApp.airpodsConnected && (airPodsTrayApp.hasOtherConnectedDevices || !airPodsTrayApp.ownsConnection)
                    Layout.fillWidth: true
                    primary: true
                    text: qsTr("Switch Audio Here")
                    onClicked: {
                        airPodsTrayApp.takeOverAudio(false)
                        autoHideTimer.restart()
                    }
                }

                Rectangle {
                    visible: airPodsTrayApp.airpodsConnected && !airPodsTrayApp.hasOtherConnectedDevices && airPodsTrayApp.ownsConnection
                    Layout.fillWidth: true
                    height: 28
                    radius: 8
                    color: popupWindow.darkMode ? "#1E3324" : "#E8F8ED"

                    Label {
                        anchors.centerIn: parent
                        text: qsTr("Connected to This Mac/PC")
                        color: "#30D158"
                        font.pixelSize: 12
                        font.weight: Font.Medium
                    }
                }
            }
        }
    }
}
