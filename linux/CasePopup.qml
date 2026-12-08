pragma ComponentBehavior: Bound

import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Window 2.15

Window {
    id: popupWindow
    width: 340
    height: 250
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.Tool
    color: "transparent"
    visible: false
    title: "LibrePods Case"

    function showPopup() {
        // Position near bottom-right of primary screen
        var scr = Screen
        if (scr) {
            popupWindow.x = scr.desktopAvailableWidth - popupWindow.width - 24
            popupWindow.y = scr.desktopAvailableHeight - popupWindow.height - 24
        }
        autoHideTimer.restart()
        popupWindow.visible = true
        popupWindow.raise()
    }

    function hidePopup() {
        autoHideTimer.stop()
        popupWindow.visible = false
    }

    Timer {
        id: autoHideTimer
        interval: 8000
        onTriggered: popupWindow.visible = false
    }

    Rectangle {
        anchors.fill: parent
        radius: 20
        color: "#F01E1E22"
        border.color: "#38FFFFFF"
        border.width: 1

        Column {
            anchors.fill: parent
            anchors.margins: 16
            spacing: 12

            Row {
                width: parent.width

                Label {
                    text: airPodsTrayApp.deviceInfo.deviceName !== "" ? airPodsTrayApp.deviceInfo.deviceName : qsTr("AirPods")
                    color: "white"
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                    width: parent.width - closeBtn.width
                    elide: Text.ElideRight
                    anchors.verticalCenter: parent.verticalCenter
                }

                Button {
                    id: closeBtn
                    text: "✕"
                    width: 28
                    height: 28
                    flat: true
                    onClicked: popupWindow.hidePopup()
                }
            }

            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 12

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
            }

            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 10

                Button {
                    visible: !airPodsTrayApp.airpodsConnected
                    text: qsTr("Connect")
                    onClicked: {
                        airPodsTrayApp.connectSavedAirPods()
                        autoHideTimer.restart()
                    }
                }

                Button {
                    visible: airPodsTrayApp.airpodsConnected && (airPodsTrayApp.hasOtherConnectedDevices || !airPodsTrayApp.ownsConnection)
                    text: qsTr("Switch Audio Here")
                    onClicked: {
                        airPodsTrayApp.takeOverAudio(false)
                        autoHideTimer.restart()
                    }
                }

                Label {
                    visible: airPodsTrayApp.airpodsConnected && !airPodsTrayApp.hasOtherConnectedDevices && airPodsTrayApp.ownsConnection
                    text: qsTr("Connected")
                    color: "#30D158"
                    font.pixelSize: 13
                    font.weight: Font.Medium
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
        }
    }
}
