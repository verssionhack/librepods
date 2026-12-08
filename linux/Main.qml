pragma ComponentBehavior: Bound

import QtQuick 2.15
import QtQuick.Controls 2.15

ApplicationWindow {
    id: mainWindow
    visible: !airPodsTrayApp.hideOnStart
    width: 440
    height: 400
    title: "LibrePods"
    objectName: "mainWindowObject"

    onClosing: mainWindow.visible = false

    CasePopup {
        id: casePopup
    }

    Connections {
        target: airPodsTrayApp
        function onShowCasePopupRequested() { casePopup.showPopup() }
        function onHideCasePopupRequested() { casePopup.hidePopup() }
    }

    function reopen(pageToLoad) {
        if (pageToLoad == "settings")
        {
            if (stackView.depth == 1)
            {
                stackView.push(settingsPage)
            }
        }
        else
        {
            if (stackView.depth > 1)
            {
                stackView.pop()
            }
        }

        if (!mainWindow.visible) {
            mainWindow.visible = true
        }
        raise()
        requestActivate()
    }

    // Mouse area for handling back/forward navigation
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.BackButton | Qt.ForwardButton
        onClicked: (mouse) => {
            if (mouse.button === Qt.BackButton && stackView.depth > 1) {
                stackView.pop()
            } else if (mouse.button === Qt.ForwardButton) {
                console.log("Forward button pressed")
            }
        }
    }

    StackView {
        id: stackView
        anchors.fill: parent
        initialItem: mainPage
    }

    FontLoader {
        id: iconFont
        source: "qrc:/icons/assets/fonts/SF-Symbols-6.ttf"
    }

    Component {
        id: mainPage
        Item {
            Column {
                anchors.fill: parent
                spacing: 20
                padding: 20

                // Connection status indicator (Apple-like pill shape)
                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.topMargin: 10
                    width: 120
                    height: 24
                    radius: 12
                    color: airPodsTrayApp.airpodsConnected ? "#30D158" : "#FF453A"
                    opacity: 0.8
                    visible: !airPodsTrayApp.airpodsConnected

                    Label {
                        anchors.centerIn: parent
                        text: airPodsTrayApp.airpodsConnected ? qsTr("Connected") : qsTr("Disconnected")
                        color: "white"
                        font.pixelSize: 12
                        font.weight: Font.Medium
                    }
                }

                // Battery Indicator Row
                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 8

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

                SegmentedControl {
                    anchors.horizontalCenter: parent.horizontalCenter
                    model: [qsTr("Off"), qsTr("Noise Cancellation"), qsTr("Transparency"), qsTr("Adaptive")]
                    currentIndex: airPodsTrayApp.deviceInfo.noiseControlMode
                    onCurrentIndexChanged: airPodsTrayApp.setNoiseControlModeInt(currentIndex)
                    visible: airPodsTrayApp.airpodsConnected
                }

                Slider {
                    visible: airPodsTrayApp.deviceInfo.adaptiveModeActive
                    from: 0
                    to: 100
                    stepSize: 1
                    value: airPodsTrayApp.deviceInfo.adaptiveNoiseLevel

                    Timer {
                        id: debounceTimer
                        interval: 500
                        onTriggered: if (!parent.pressed) airPodsTrayApp.setAdaptiveNoiseLevel(parent.value)
                    }

                    onPressedChanged: if (!pressed) airPodsTrayApp.setAdaptiveNoiseLevel(value)
                    onValueChanged: if (pressed) debounceTimer.restart()

                    Label {
                        text: qsTr("Adaptive Noise Level: ") + parent.value
                        anchors.top: parent.bottom
                    }
                }

                Switch {
                    visible: airPodsTrayApp.airpodsConnected
                    text: qsTr("Conversational Awareness")
                    checked: airPodsTrayApp.deviceInfo.conversationalAwareness
                    onCheckedChanged: airPodsTrayApp.setConversationalAwareness(checked)
                }

                Switch {
                    visible: airPodsTrayApp.airpodsConnected
                    text: qsTr("Hearing Aid")
                    checked: airPodsTrayApp.deviceInfo.hearingAidEnabled
                    onCheckedChanged: airPodsTrayApp.setHearingAidEnabled(checked)
                }

                Column {
                    visible: airPodsTrayApp.airpodsConnected && (airPodsTrayApp.hasOtherConnectedDevices || !airPodsTrayApp.ownsConnection)
                    spacing: 6

                    Label {
                        visible: airPodsTrayApp.otherConnectedDevicesSummary !== ""
                        text: qsTr("Also connected: ") + airPodsTrayApp.otherConnectedDevicesSummary
                        font.pixelSize: 12
                        opacity: 0.75
                    }

                    Button {
                        text: airPodsTrayApp.ownsConnection ? qsTr("Reclaim Audio Here") : qsTr("Switch Audio Here")
                        onClicked: airPodsTrayApp.takeOverAudio(false)
                    }
                }
            }

            RoundButton {
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.margins: 10
                font.family: iconFont.name
                font.pixelSize: 18
                text: "\uf958"
                onClicked: stackView.push(settingsPage)
            }
        }
    }

    Component {
        id: settingsPage
        Page {
            id: settingsPageItem
            title: qsTr("Settings")

            ScrollView {
                anchors.fill: parent

                Column {
                    width: parent.width
                    spacing: 20
                    padding: 20

                    Label {
                        text: qsTr("Settings")
                        font.pixelSize: 24
                        // center the label
                        anchors.horizontalCenter: parent.horizontalCenter
                    }

                    Column {
                        spacing: 5 // Small gap between label and ComboBox

                        Label {
                            text: qsTr("Pause Behavior When Removing AirPods:")
                        }

                        ComboBox {
                            width: parent.width // Ensures full width
                            model: [qsTr("One Removed"), qsTr("Both Removed"), qsTr("Never")]
                            currentIndex: airPodsTrayApp.earDetectionBehavior
                            onActivated: airPodsTrayApp.earDetectionBehavior = currentIndex
                        }
                    }

                    Switch {
                        text: qsTr("Show Popup When Opening Case")
                        checked: airPodsTrayApp.showCasePopup
                        onToggled: airPodsTrayApp.showCasePopup = checked
                    }

                    Switch {
                        text: qsTr("Auto-Connect When Opening Case")
                        checked: airPodsTrayApp.autoConnectOnCaseOpen
                        onToggled: airPodsTrayApp.autoConnectOnCaseOpen = checked
                    }

                    Switch {
                        text: qsTr("Pause & Release Audio When Case Closes")
                        checked: airPodsTrayApp.pauseOnCaseClose
                        onToggled: airPodsTrayApp.pauseOnCaseClose = checked
                    }

                    Switch {
                        text: qsTr("Auto-Switch with Apple / Multi-Device")
                        checked: airPodsTrayApp.autoSwitchEnabled
                        onToggled: {
                            airPodsTrayApp.autoSwitchEnabled = checked
                        }
                    }

                    Label {
                        visible: airPodsTrayApp.autoSwitchEnabled && !airPodsTrayApp.vendorIdSpoofed
                        width: parent.width - 40
                        wrapMode: Text.WordWrap
                        font.pixelSize: 11
                        opacity: 0.75
                        text: qsTr("Requires Apple VendorID in /etc/bluetooth/main.conf (DeviceID = bluetooth:004C:0000:0000) and restarting bluetooth for iOS/macOS handoff.")
                    }

                    Switch {
                        text: qsTr("Cross-Device Connectivity with Android")
                        checked: airPodsTrayApp.crossDeviceEnabled
                        onToggled: {
                            airPodsTrayApp.setCrossDeviceEnabled(checked)
                        }
                    }

                    Switch {
                        text: qsTr("Stem Press Track Control (Double: Next, Triple: Prev)")
                        checked: airPodsTrayApp.stemTrackControlEnabled
                        onToggled: airPodsTrayApp.stemTrackControlEnabled = checked
                    }

                    Switch {
                        text: qsTr("Auto-Start on Login")
                        checked: airPodsTrayApp.autoStartManager.autoStartEnabled
                        onToggled: airPodsTrayApp.autoStartManager.autoStartEnabled = checked
                    }

                    Switch {
                        text: qsTr("Enable System Notifications")
                        checked: airPodsTrayApp.notificationsEnabled
                        onToggled: airPodsTrayApp.notificationsEnabled = checked
                    }

                    // --- AirPods Hardware & Accessibility Settings (when connected) ---
                    Column {
                        visible: airPodsTrayApp.airpodsConnected
                        width: parent.width - 40
                        spacing: 14

                        Label {
                            text: qsTr("AirPods Audio & Hardware")
                            font.pixelSize: 16
                            font.weight: Font.DemiBold
                        }

                        Column {
                            width: parent.width
                            spacing: 4
                            Label { text: qsTr("Microphone:") }
                            ComboBox {
                                width: parent.width
                                model: [qsTr("Automatic"), qsTr("Always Right"), qsTr("Always Left")]
                                currentIndex: airPodsTrayApp.deviceInfo.micMode
                                onActivated: airPodsTrayApp.setMicMode(currentIndex)
                            }
                        }

                        Column {
                            width: parent.width
                            spacing: 4
                            Label { text: qsTr("Call Controls:") }
                            ComboBox {
                                width: parent.width
                                model: [
                                    qsTr("Press Once: Mute / Press Twice: End Call"),
                                    qsTr("Press Once: End Call / Press Twice: Mute")
                                ]
                                currentIndex: airPodsTrayApp.deviceInfo.callControlsFlipped ? 1 : 0
                                onActivated: airPodsTrayApp.setCallControlsFlipped(currentIndex === 1)
                            }
                        }

                        Column {
                            width: parent.width
                            spacing: 4
                            Label { text: qsTr("Press & Hold Cycles Between:") }
                            Flow {
                                width: parent.width
                                spacing: 8
                                CheckBox {
                                    text: qsTr("Off")
                                    checked: (airPodsTrayApp.deviceInfo.listeningModeCycleMask & 0x01) !== 0
                                    onClicked: airPodsTrayApp.toggleListeningModeCycleBit(0x01)
                                }
                                CheckBox {
                                    text: qsTr("ANC")
                                    checked: (airPodsTrayApp.deviceInfo.listeningModeCycleMask & 0x02) !== 0
                                    onClicked: airPodsTrayApp.toggleListeningModeCycleBit(0x02)
                                }
                                CheckBox {
                                    text: qsTr("Transparency")
                                    checked: (airPodsTrayApp.deviceInfo.listeningModeCycleMask & 0x04) !== 0
                                    onClicked: airPodsTrayApp.toggleListeningModeCycleBit(0x04)
                                }
                                CheckBox {
                                    text: qsTr("Adaptive")
                                    checked: (airPodsTrayApp.deviceInfo.listeningModeCycleMask & 0x08) !== 0
                                    onClicked: airPodsTrayApp.toggleListeningModeCycleBit(0x08)
                                }
                            }
                        }

                        Switch {
                            text: qsTr("Personalized Volume")
                            checked: airPodsTrayApp.deviceInfo.adaptiveVolume
                            onToggled: airPodsTrayApp.setAdaptiveVolume(checked)
                        }

                        Switch {
                            text: qsTr("Loud Sound Reduction")
                            checked: airPodsTrayApp.deviceInfo.ppeEnabled
                            onToggled: airPodsTrayApp.setPpeEnabled(checked)
                        }

                        Switch {
                            text: qsTr("Allow 'Off' Listening Mode")
                            checked: airPodsTrayApp.deviceInfo.allowOffOption
                            onToggled: airPodsTrayApp.setAllowOffOption(checked)
                        }

                        Switch {
                            text: qsTr("Pause Media When Falling Asleep")
                            checked: airPodsTrayApp.deviceInfo.sleepDetection
                            onToggled: airPodsTrayApp.setSleepDetection(checked)
                        }

                        Switch {
                            text: qsTr("Case Charging Sounds")
                            checked: airPodsTrayApp.deviceInfo.inCaseTone
                            onToggled: airPodsTrayApp.setInCaseTone(checked)
                        }

                        Switch {
                            text: qsTr("Optimized Charge Limit")
                            checked: airPodsTrayApp.deviceInfo.dynamicEndOfCharge
                            onToggled: airPodsTrayApp.setDynamicEndOfCharge(checked)
                        }

                        Switch {
                            text: qsTr("Hardware Automatic Ear Detection")
                            checked: airPodsTrayApp.deviceInfo.hwEarDetection
                            onToggled: airPodsTrayApp.setHwEarDetection(checked)
                        }

                        Switch {
                            text: qsTr("Hardware Automatic Connection")
                            checked: airPodsTrayApp.deviceInfo.hwAutoConnect
                            onToggled: airPodsTrayApp.setHwAutoConnect(checked)
                        }

                        Column {
                            width: parent.width
                            spacing: 4
                            Label { text: qsTr("Tone Volume: ") + Math.round(toneSlider.value) + "%" }
                            Slider {
                                id: toneSlider
                                width: parent.width
                                from: 0
                                to: 100
                                stepSize: 1
                                value: airPodsTrayApp.deviceInfo.toneVolume
                                onMoved: toneDebounce.restart()
                                onPressedChanged: if (!pressed) airPodsTrayApp.setToneVolume(Math.round(value))
                                Timer {
                                    id: toneDebounce
                                    interval: 300
                                    onTriggered: airPodsTrayApp.setToneVolume(Math.round(toneSlider.value))
                                }
                            }
                        }

                        Label {
                            text: qsTr("Accessibility & Gestures")
                            font.pixelSize: 16
                            font.weight: Font.DemiBold
                        }

                        Switch {
                            text: qsTr("One Bud ANC Mode")
                            checked: airPodsTrayApp.deviceInfo.oneBudANCMode
                            onToggled: airPodsTrayApp.setOneBudANCMode(checked)

                            ToolTip {
                                visible: parent.hovered
                                text: qsTr("Enable ANC when using one AirPod\n(More noise reduction, but uses more battery)")
                                delay: 500
                            }
                        }

                        Column {
                            width: parent.width
                            spacing: 4
                            Label { text: qsTr("Press Speed:") }
                            ComboBox {
                                width: parent.width
                                model: [qsTr("Default"), qsTr("Slower"), qsTr("Slowest")]
                                currentIndex: airPodsTrayApp.deviceInfo.pressSpeed
                                onActivated: airPodsTrayApp.setPressSpeed(currentIndex)
                            }
                        }

                        Column {
                            width: parent.width
                            spacing: 4
                            Label { text: qsTr("Press & Hold Duration:") }
                            ComboBox {
                                width: parent.width
                                model: [qsTr("Default"), qsTr("Slower"), qsTr("Slowest")]
                                currentIndex: airPodsTrayApp.deviceInfo.pressHoldDuration
                                onActivated: airPodsTrayApp.setPressHoldDuration(currentIndex)
                            }
                        }

                        Switch {
                            text: qsTr("Volume Control on Swipe")
                            checked: airPodsTrayApp.deviceInfo.volumeSwipeEnabled
                            onToggled: airPodsTrayApp.setVolumeSwipeEnabled(checked)
                        }

                        Column {
                            visible: airPodsTrayApp.deviceInfo.volumeSwipeEnabled
                            width: parent.width
                            spacing: 4
                            Label { text: qsTr("Volume Swipe Speed:") }
                            ComboBox {
                                width: parent.width
                                model: [qsTr("Default"), qsTr("Longer"), qsTr("Longest")]
                                currentIndex: Math.max(0, Math.min(2, airPodsTrayApp.deviceInfo.volumeSwipeSpeed - 1))
                                onActivated: airPodsTrayApp.setVolumeSwipeSpeed(currentIndex + 1)
                            }
                        }
                    }

                    Row {
                        spacing: 5
                        Label {
                            text: qsTr("Bluetooth Retry Attempts:")
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        SpinBox {
                            from: 1
                            to: 10
                            value: airPodsTrayApp.retryAttempts
                            onValueChanged: airPodsTrayApp.retryAttempts = value
                        }
                    }

                    Row {
                        spacing: 10
                        visible: airPodsTrayApp.airpodsConnected

                        TextField {
                            id: newNameField
                            placeholderText: airPodsTrayApp.deviceInfo.deviceName
                            maximumLength: 32
                        }

                        Button {
                            text: qsTr("Rename")
                            onClicked: airPodsTrayApp.renameAirPods(newNameField.text)
                        }
                    }

                    Row {
                        spacing: 10
                        visible: airPodsTrayApp.airpodsConnected

                        TextField {
                            id: newPhoneMacField
                            placeholderText: (PHONE_MAC_ADDRESS !== "" ? PHONE_MAC_ADDRESS : "00:00:00:00:00:00")
                            maximumLength: 32
                        }

                        Button {
                            text: qsTr("Change Phone MAC")
                            onClicked: airPodsTrayApp.setPhoneMac(newPhoneMacField.text)
                        }
                    }


                    Button {
                        text: qsTr("Show Magic Cloud Keys QR")
                        onClicked: keysQrDialog.show()
                    }

                    KeysQRDialog {
                        id: keysQrDialog
                        encKey: airPodsTrayApp.deviceInfo.magicAccEncKey
                        irk: airPodsTrayApp.deviceInfo.magicAccIRK
                    }
                }
            }

            // Floating back button
            RoundButton {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.margins: 10
                font.family: iconFont.name
                font.pixelSize: 18
                text: "\uecb1" // U+ECB1
                onClicked: stackView.pop()
            }
        }
    }
}
