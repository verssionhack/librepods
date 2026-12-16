pragma ComponentBehavior: Bound

import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

ApplicationWindow {
    id: mainWindow
    visible: !airPodsTrayApp.hideOnStart
    width: 740
    height: 540
    minimumWidth: 620
    minimumHeight: 440
    title: airPodsTrayApp.deviceInfo.deviceName !== "" ? airPodsTrayApp.deviceInfo.deviceName : "LibrePods"
    objectName: "mainWindowObject"

    SystemPalette { id: sysPal }
    readonly property bool darkMode: sysPal.window.hslLightness < sysPal.windowText.hslLightness
    readonly property color windowBg: darkMode ? "#1E1E20" : "#F5F5F7"
    readonly property color sidebarBg: darkMode ? "#252528" : "#ECECEF"
    readonly property color separatorColor: darkMode ? "#36363A" : "#D6D6DC"
    readonly property color textPrimary: darkMode ? "#F5F5F7" : "#1D1D1F"
    readonly property color textSecondary: darkMode ? "#98989F" : "#6E6E73"
    readonly property color accentBlue: darkMode ? "#0A84FF" : "#007AFF"
    readonly property color cardBg: darkMode ? "#2B2B2E" : "#FFFFFF"
    readonly property color cardBorder: darkMode ? "#3A3A3D" : "#E2E2E7"

    property int selectedTab: 0

    color: windowBg
    onClosing: mainWindow.visible = false

    function reopen(pageToLoad) {
        if (pageToLoad === "settings") {
            selectedTab = 3
        } else {
            selectedTab = 0
        }

        if (!mainWindow.visible) {
            mainWindow.visible = true
        }
        raise()
        requestActivate()
    }

    CasePopup {
        id: casePopup
    }

    KeysQRDialog {
        id: keysQrDialog
        encKey: airPodsTrayApp.deviceInfo.magicAccEncKey
        irk: airPodsTrayApp.deviceInfo.magicAccIRK
    }

    Connections {
        target: airPodsTrayApp
        function onShowCasePopupRequested() { casePopup.showPopup() }
        function onHideCasePopupRequested() { casePopup.hidePopup() }
    }

    FontLoader {
        id: iconFont
        source: "qrc:/icons/assets/fonts/SF-Symbols-6.ttf"
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

    RowLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        spacing: 0

        // ============================================================
        // macOS System Settings Sidebar
        // ============================================================
        Rectangle {
            Layout.preferredWidth: 204
            Layout.fillHeight: true
            color: mainWindow.sidebarBg

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 12

                // Device Identity Header Card
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 62
                    radius: 10
                    color: mainWindow.darkMode ? "#2E2E32" : "#E2E2E7"
                    border.width: 1
                    border.color: mainWindow.darkMode ? "#3D3D42" : "#D4D4DA"

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 10

                        Image {
                            Layout.preferredWidth: 34
                            Layout.preferredHeight: 34
                            source: "qrc:/icons/assets/" + airPodsTrayApp.deviceInfo.podIcon
                            fillMode: Image.PreserveAspectFit
                            mipmap: true
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2

                            Label {
                                Layout.fillWidth: true
                                text: airPodsTrayApp.deviceInfo.deviceName !== ""
                                      ? airPodsTrayApp.deviceInfo.deviceName
                                      : qsTr("AirPods")
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                                color: mainWindow.textPrimary
                                elide: Text.ElideRight
                            }

                            RowLayout {
                                spacing: 5
                                Rectangle {
                                    width: 7
                                    height: 7
                                    radius: 3.5
                                    color: airPodsTrayApp.airpodsConnected ? "#30D158" : "#8E8E93"
                                }
                                Label {
                                    text: airPodsTrayApp.airpodsConnected ? qsTr("Connected") : qsTr("Disconnected")
                                    font.pixelSize: 11
                                    color: mainWindow.textSecondary
                                }
                            }
                        }
                    }
                }

                // Navigation List
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3

                    Repeater {
                        model: [
                            { label: qsTr("Overview"),        badge: "●", tint: "#0A84FF" },
                            { label: qsTr("Audio & Calls"),   badge: "♪", tint: "#FF375F" },
                            { label: qsTr("Controls"),        badge: "◎", tint: "#5E5CE6" },
                            { label: qsTr("Case & Handoff"),  badge: "⇄", tint: "#30D158" },
                            { label: qsTr("General"),         badge: "⚙", tint: "#8E8E93" }
                        ]

                        delegate: Rectangle {
                            id: navItem
                            required property int index
                            required property var modelData
                            readonly property bool active: mainWindow.selectedTab === index

                            Layout.fillWidth: true
                            height: 32
                            radius: 7
                            color: active
                                   ? mainWindow.accentBlue
                                   : (navHover.containsMouse
                                      ? (mainWindow.darkMode ? "#323236" : "#DFDFE5")
                                      : "transparent")

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 8
                                anchors.rightMargin: 8
                                spacing: 9

                                Rectangle {
                                    width: 20
                                    height: 20
                                    radius: 5
                                    color: navItem.active ? "#28FFFFFF" : navItem.modelData.tint

                                    Label {
                                        anchors.centerIn: parent
                                        text: navItem.modelData.badge
                                        font.pixelSize: 11
                                        font.weight: Font.Bold
                                        color: "#FFFFFF"
                                    }
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: navItem.modelData.label
                                    font.pixelSize: 13
                                    font.weight: navItem.active ? Font.Medium : Font.Normal
                                    color: navItem.active ? "#FFFFFF" : mainWindow.textPrimary
                                    elide: Text.ElideRight
                                }
                            }

                            MouseArea {
                                id: navHover
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: mainWindow.selectedTab = navItem.index
                            }
                        }
                    }
                }

                Item { Layout.fillHeight: true }

                // Sidebar Quick Action Footer
                MacButton {
                    visible: !airPodsTrayApp.airpodsConnected
                    Layout.fillWidth: true
                    primary: true
                    text: qsTr("Connect AirPods")
                    onClicked: airPodsTrayApp.connectSavedAirPods()
                }

                MacButton {
                    visible: airPodsTrayApp.airpodsConnected && (airPodsTrayApp.hasOtherConnectedDevices || !airPodsTrayApp.ownsConnection)
                    Layout.fillWidth: true
                    primary: true
                    text: airPodsTrayApp.ownsConnection ? qsTr("Reclaim Audio") : qsTr("Switch Audio Here")
                    onClicked: airPodsTrayApp.takeOverAudio(false)
                }
            }
        }

        // Hairline Vertical Divider
        Rectangle {
            Layout.preferredWidth: 1
            Layout.fillHeight: true
            color: mainWindow.separatorColor
        }

        // ============================================================
        // Right Detail Pane
        // ============================================================
        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth

            Item {
                width: parent.width
                implicitHeight: detailColumn.implicitHeight + 48

                Column {
                    id: detailColumn
                    width: Math.min(parent.width - 48, 500)
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.top: parent.top
                    anchors.topMargin: 24
                    spacing: 18

                    // ==================================================
                    // TAB 0: OVERVIEW
                    // ==================================================
                    Column {
                        visible: mainWindow.selectedTab === 0
                        width: parent.width
                        spacing: 18

                        Column {
                            width: parent.width
                            spacing: 2
                            Label {
                                text: airPodsTrayApp.deviceInfo.deviceName !== ""
                                      ? airPodsTrayApp.deviceInfo.deviceName
                                      : qsTr("AirPods")
                                font.pixelSize: 20
                                font.weight: Font.Bold
                                color: mainWindow.textPrimary
                            }
                            Label {
                                text: airPodsTrayApp.airpodsConnected
                                      ? (airPodsTrayApp.ownsConnection ? qsTr("Connected · Active Audio Output") : qsTr("Connected · Audio on Another Device"))
                                      : (airPodsTrayApp.bleNearbyInEar
                                         ? qsTr("Nearby via BLE (In Ear) · Play media to switch here automatically")
                                         : qsTr("Not connected — open your AirPods case near this computer"))
                                font.pixelSize: 12
                                color: mainWindow.textSecondary
                            }
                        }

                        // Hero Battery Card
                        MacSectionCard {
                            width: parent.width

                            Item {
                                width: parent.width
                                height: 146

                                Row {
                                    anchors.centerIn: parent
                                    spacing: 18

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

                                Column {
                                    visible: !airPodsTrayApp.deviceInfo.battery.leftPodAvailable &&
                                             !airPodsTrayApp.deviceInfo.battery.rightPodAvailable &&
                                             !airPodsTrayApp.deviceInfo.battery.caseAvailable &&
                                             !airPodsTrayApp.deviceInfo.battery.headsetAvailable
                                    anchors.centerIn: parent
                                    spacing: 8

                                    Image {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        width: 56
                                        height: 56
                                        source: "qrc:/icons/assets/airpods.png"
                                        fillMode: Image.PreserveAspectFit
                                        opacity: 0.75
                                    }
                                    Label {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        text: qsTr("Waiting for AirPods…")
                                        font.pixelSize: 13
                                        color: mainWindow.textSecondary
                                    }
                                }
                            }
                        }

                        // Noise Control Card
                        MacSectionCard {
                            visible: airPodsTrayApp.airpodsConnected
                            width: parent.width
                            title: qsTr("Noise Control")

                            Item {
                                width: parent.width
                                height: 54

                                SegmentedControl {
                                    anchors.centerIn: parent
                                    width: parent.width - 24
                                    model: [qsTr("Off"), qsTr("ANC"), qsTr("Transparency"), qsTr("Adaptive")]
                                    currentIndex: airPodsTrayApp.deviceInfo.noiseControlMode
                                    onCurrentIndexChanged: airPodsTrayApp.setNoiseControlModeInt(currentIndex)
                                }
                            }

                            MacSettingRow {
                                visible: airPodsTrayApp.deviceInfo.adaptiveModeActive
                                title: qsTr("Adaptive Audio Strength")
                                subtitle: qsTr("Less noise ↔ More noise")
                                showDivider: false

                                Label {
                                    text: Math.round(adaptiveSlider.value) + "%"
                                    font.pixelSize: 12
                                    color: mainWindow.textSecondary
                                    anchors.verticalCenter: parent.verticalCenter
                                }

                                MacSlider {
                                    id: adaptiveSlider
                                    width: 140
                                    from: 0
                                    to: 100
                                    stepSize: 1
                                    value: airPodsTrayApp.deviceInfo.adaptiveNoiseLevel
                                    onMoved: adaptiveDebounce.restart()
                                    onPressedChanged: if (!pressed) airPodsTrayApp.setAdaptiveNoiseLevel(Math.round(value))

                                    Timer {
                                        id: adaptiveDebounce
                                        interval: 400
                                        onTriggered: if (!adaptiveSlider.pressed) airPodsTrayApp.setAdaptiveNoiseLevel(Math.round(adaptiveSlider.value))
                                    }
                                }
                            }
                        }

                        // Headphone Audio Level (dB SPL) Live Meter Card (iOS Control Center Hearing style)
                        MacSectionCard {
                            visible: airPodsTrayApp.airpodsConnected
                            width: parent.width
                            title: qsTr("Headphone Audio Level (dB SPL)")

                            Item {
                                id: splCard
                                width: parent.width
                                height: 118

                                readonly property int liveDb: airPodsTrayApp.soundLevelMonitor.currentDb
                                readonly property int capDb: airPodsTrayApp.soundLevelMonitor.capLevelDb
                                readonly property string cat: airPodsTrayApp.soundLevelMonitor.levelCategory
                                readonly property color badgeColor: cat === "High" ? "#FF453A"
                                                                  : (cat === "Loud" ? "#FF9F0A"
                                                                  : (cat === "OK" ? "#30D158" : "#8E8E93"))

                                ColumnLayout {
                                    anchors.fill: parent
                                    anchors.margins: 14
                                    spacing: 10

                                    // Top row: Live dB number + OK/Loud/High pill + stats
                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 10

                                        Label {
                                            text: splCard.liveDb > 0
                                                  ? (splCard.liveDb + " dB")
                                                  : "— dB"
                                            font.pixelSize: 22
                                            font.weight: Font.Bold
                                            color: mainWindow.textPrimary
                                        }

                                        Rectangle {
                                            height: 22
                                            width: splCatLbl.implicitWidth + 16
                                            radius: 11
                                            color: Qt.rgba(
                                                splCard.badgeColor.r,
                                                splCard.badgeColor.g,
                                                splCard.badgeColor.b,
                                                0.18)

                                            Label {
                                                id: splCatLbl
                                                anchors.centerIn: parent
                                                text: splCard.cat
                                                font.pixelSize: 11
                                                font.weight: Font.DemiBold
                                                color: splCard.badgeColor
                                            }
                                        }

                                        Item { Layout.fillWidth: true }

                                        Label {
                                            text: qsTr("Peak ") + (airPodsTrayApp.soundLevelMonitor.peakDb > 0 ? airPodsTrayApp.soundLevelMonitor.peakDb + " dB" : "—")
                                                  + "  ·  " + qsTr("Avg ") + (airPodsTrayApp.soundLevelMonitor.averageDb > 0 ? airPodsTrayApp.soundLevelMonitor.averageDb + " dB" : "—")
                                            font.pixelSize: 11
                                            color: mainWindow.textSecondary
                                        }
                                    }

                                    // Segmented 24-bar real-time dB SPL meter (30..110 dB) with Cap marker
                                    Item {
                                        id: meterTrack
                                        Layout.fillWidth: true
                                        height: 22

                                        readonly property int barCount: 24
                                        readonly property real minDb: 30.0
                                        readonly property real maxDb: 110.0

                                        Row {
                                            anchors.fill: parent
                                            spacing: 3

                                            Repeater {
                                                model: meterTrack.barCount

                                                delegate: Rectangle {
                                                    id: barRect
                                                    required property int index
                                                    readonly property real segDb: meterTrack.minDb + ((index + 0.5) / meterTrack.barCount) * (meterTrack.maxDb - meterTrack.minDb)
                                                    readonly property bool lit: airPodsTrayApp.soundLevelMonitor.currentDb >= segDb
                                                    readonly property color barColor: segDb >= 90 ? "#FF453A"
                                                                                    : (segDb >= 80 ? "#FF9F0A" : "#30D158")

                                                    width: (meterTrack.width - (meterTrack.barCount - 1) * 3) / meterTrack.barCount
                                                    height: parent.height
                                                    radius: 3
                                                    color: lit ? barColor : (mainWindow.darkMode ? "#3A3A3E" : "#E5E5EA")

                                                    Behavior on color {
                                                        ColorAnimation { duration: 90 }
                                                    }
                                                }
                                            }
                                        }

                                        // Vertical marker line at configured Loud Sound Cap dB
                                        Rectangle {
                                            width: 2
                                            height: parent.height + 4
                                            y: -2
                                            radius: 1
                                            x: Math.max(0, Math.min(parent.width - 2,
                                               ((airPodsTrayApp.soundLevelMonitor.capLevelDb - meterTrack.minDb) / (meterTrack.maxDb - meterTrack.minDb)) * parent.width))
                                            color: mainWindow.darkMode ? "#FFFFFF" : "#1D1D1F"
                                            opacity: 0.85
                                        }
                                    }

                                    // Bottom info strip: Source + Cap indicator
                                    RowLayout {
                                        Layout.fillWidth: true

                                        Label {
                                            text: airPodsTrayApp.soundLevelMonitor.sourceLabel
                                            font.pixelSize: 11
                                            color: mainWindow.textSecondary
                                        }

                                        Item { Layout.fillWidth: true }

                                        Label {
                                            text: qsTr("Cap: ") + airPodsTrayApp.soundLevelMonitor.capLevelDb + " dB"
                                                  + (airPodsTrayApp.soundLevelMonitor.autoLimitEnabled ? qsTr(" (Auto-Limit)") : "")
                                            font.pixelSize: 11
                                            font.weight: airPodsTrayApp.soundLevelMonitor.capExceeded ? Font.DemiBold : Font.Normal
                                            color: airPodsTrayApp.soundLevelMonitor.capExceeded ? "#FF453A" : mainWindow.textSecondary
                                        }
                                    }
                                }
                            }
                        }

                        // Smart Features Quick Card
                        MacSectionCard {
                            visible: airPodsTrayApp.airpodsConnected
                            width: parent.width
                            title: qsTr("Smart Features")

                            MacSettingRow {
                                title: qsTr("Conversation Awareness")
                                subtitle: qsTr("Lowers media volume and enhances voices when you speak")

                                MacSwitch {
                                    checked: airPodsTrayApp.deviceInfo.conversationalAwareness
                                    onToggled: airPodsTrayApp.setConversationalAwareness(checked)
                                }
                            }

                            MacSettingRow {
                                title: qsTr("Hearing Aid")
                                subtitle: qsTr("Enable configured audiogram amplification")
                                showDivider: false

                                MacSwitch {
                                    checked: airPodsTrayApp.deviceInfo.hearingAidEnabled
                                    onToggled: airPodsTrayApp.setHearingAidEnabled(checked)
                                }
                            }
                        }

                        // Multi-Device Active Session Card
                        MacSectionCard {
                            visible: airPodsTrayApp.airpodsConnected && (airPodsTrayApp.hasOtherConnectedDevices || !airPodsTrayApp.ownsConnection)
                            width: parent.width
                            title: qsTr("Multi-Device Handoff")

                            MacSettingRow {
                                title: airPodsTrayApp.otherConnectedDevicesSummary !== ""
                                       ? qsTr("Also connected to ") + airPodsTrayApp.otherConnectedDevicesSummary
                                       : qsTr("Audio currently routed to another device")
                                subtitle: qsTr("Switch playback seamlessly to this computer")
                                showDivider: false

                                MacButton {
                                    primary: true
                                    text: airPodsTrayApp.ownsConnection ? qsTr("Reclaim Audio") : qsTr("Switch Here")
                                    onClicked: airPodsTrayApp.takeOverAudio(false)
                                }
                            }
                        }
                    }

                    // ==================================================
                    // TAB 1: AUDIO & CALLS
                    // ==================================================
                    Column {
                        visible: mainWindow.selectedTab === 1
                        width: parent.width
                        spacing: 18

                        Column {
                            width: parent.width
                            spacing: 2
                            Label {
                                text: qsTr("Audio & Calls")
                                font.pixelSize: 20
                                font.weight: Font.Bold
                                color: mainWindow.textPrimary
                            }
                            Label {
                                text: airPodsTrayApp.airpodsConnected
                                      ? qsTr("Configure microphone routing, call actions, and sound protection")
                                      : qsTr("Connect your AirPods to modify hardware audio settings")
                                font.pixelSize: 12
                                color: mainWindow.textSecondary
                            }
                        }

                        MacSectionCard {
                            width: parent.width
                            title: qsTr("Microphone & Calls")
                            enabled: airPodsTrayApp.airpodsConnected
                            opacity: airPodsTrayApp.airpodsConnected ? 1.0 : 0.55

                            MacSettingRow {
                                title: qsTr("Microphone")
                                subtitle: qsTr("Choose which AirPod microphone is used")

                                MacComboBox {
                                    width: 150
                                    model: [qsTr("Automatically Switch"), qsTr("Always Right"), qsTr("Always Left")]
                                    currentIndex: airPodsTrayApp.deviceInfo.micMode
                                    onActivated: airPodsTrayApp.setMicMode(currentIndex)
                                }
                            }

                            MacSettingRow {
                                title: qsTr("Call Controls")
                                subtitle: qsTr("Single vs double press behavior during a call")
                                showDivider: false

                                MacComboBox {
                                    width: 200
                                    model: [
                                        qsTr("1× Mute · 2× End Call"),
                                        qsTr("1× End Call · 2× Mute")
                                    ]
                                    currentIndex: airPodsTrayApp.deviceInfo.callControlsFlipped ? 1 : 0
                                    onActivated: airPodsTrayApp.setCallControlsFlipped(currentIndex === 1)
                                }
                            }
                        }

                        MacSectionCard {
                            width: parent.width
                            title: qsTr("Sound & Protection")
                            enabled: airPodsTrayApp.airpodsConnected
                            opacity: airPodsTrayApp.airpodsConnected ? 1.0 : 0.55

                            MacSettingRow {
                                title: qsTr("Personalized Volume")
                                subtitle: qsTr("Adjusts media volume in response to your environment")
                                MacSwitch {
                                    checked: airPodsTrayApp.deviceInfo.adaptiveVolume
                                    onToggled: airPodsTrayApp.setAdaptiveVolume(checked)
                                }
                            }

                            MacSettingRow {
                                title: qsTr("Loud Sound Reduction")
                                subtitle: qsTr("Reduces loud environmental noise (requires Apple VendorID)")
                                MacSwitch {
                                    checked: airPodsTrayApp.deviceInfo.ppeEnabled
                                    onToggled: airPodsTrayApp.setPpeEnabled(checked)
                                }
                            }

                            MacSettingRow {
                                title: qsTr("Loud Sound Cap (dB SPL)")
                                subtitle: qsTr("Hardware PPE cap (0x38) and visual safety threshold (75–100 dB)")

                                Label {
                                    text: Math.round(capSlider.value) + " dB"
                                    font.pixelSize: 12
                                    font.weight: Font.Medium
                                    color: mainWindow.textPrimary
                                    anchors.verticalCenter: parent.verticalCenter
                                }

                                MacSlider {
                                    id: capSlider
                                    width: 140
                                    from: 75
                                    to: 100
                                    stepSize: 1
                                    value: airPodsTrayApp.deviceInfo.ppeCapLevel
                                    onMoved: capDebounce.restart()
                                    onPressedChanged: if (!pressed) airPodsTrayApp.setPpeCapLevel(Math.round(value))

                                    Timer {
                                        id: capDebounce
                                        interval: 300
                                        onTriggered: airPodsTrayApp.setPpeCapLevel(Math.round(capSlider.value))
                                    }
                                }
                            }

                            MacSettingRow {
                                title: qsTr("Auto-Limit Volume at Cap")
                                subtitle: qsTr("Automatically lowers AirPods volume when live dB SPL exceeds the cap")
                                MacSwitch {
                                    checked: airPodsTrayApp.soundLevelMonitor.autoLimitEnabled
                                    onToggled: airPodsTrayApp.soundLevelMonitor.autoLimitEnabled = checked
                                }
                            }

                            MacSettingRow {
                                title: qsTr("Hardware SPL0 Sensor Telemetry")
                                subtitle: qsTr("Request RTBuddy SPL0 sound pressure packets from AirPods when supported")
                                MacSwitch {
                                    checked: airPodsTrayApp.hardwareSplEnabled
                                    onToggled: airPodsTrayApp.hardwareSplEnabled = checked
                                }
                            }

                            MacSettingRow {
                                title: qsTr("Off Listening Mode")
                                subtitle: qsTr("Allow switching noise control completely Off")
                                MacSwitch {
                                    checked: airPodsTrayApp.deviceInfo.allowOffOption
                                    onToggled: airPodsTrayApp.setAllowOffOption(checked)
                                }
                            }

                            MacSettingRow {
                                title: qsTr("Pause Media When Falling Asleep")
                                subtitle: qsTr("Automatically pauses audio when sleep is detected")
                                MacSwitch {
                                    checked: airPodsTrayApp.deviceInfo.sleepDetection
                                    onToggled: airPodsTrayApp.setSleepDetection(checked)
                                }
                            }

                            MacSettingRow {
                                title: qsTr("Tone Volume")
                                subtitle: qsTr("Volume of AirPods sound effects and chimes")
                                showDivider: false

                                Label {
                                    text: Math.round(toneSlider.value) + "%"
                                    font.pixelSize: 12
                                    color: mainWindow.textSecondary
                                    anchors.verticalCenter: parent.verticalCenter
                                }

                                MacSlider {
                                    id: toneSlider
                                    width: 140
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
                        }
                    }

                    // ==================================================
                    // TAB 2: CONTROLS & ACCESSIBILITY
                    // ==================================================
                    Column {
                        visible: mainWindow.selectedTab === 2
                        width: parent.width
                        spacing: 18

                        Column {
                            width: parent.width
                            spacing: 2
                            Label {
                                text: qsTr("Controls & Accessibility")
                                font.pixelSize: 20
                                font.weight: Font.Bold
                                color: mainWindow.textPrimary
                            }
                            Label {
                                text: qsTr("Customize stem presses, hold gestures, and volume swipe")
                                font.pixelSize: 12
                                color: mainWindow.textSecondary
                            }
                        }

                        MacSectionCard {
                            width: parent.width
                            title: qsTr("Stem Controls")

                            MacSettingRow {
                                title: qsTr("Stem Press Track Control")
                                subtitle: qsTr("Double-press for next track, triple-press for previous track via MPRIS")
                                showDivider: false

                                MacSwitch {
                                    checked: airPodsTrayApp.stemTrackControlEnabled
                                    onToggled: airPodsTrayApp.stemTrackControlEnabled = checked
                                }
                            }
                        }

                        MacSectionCard {
                            width: parent.width
                            title: qsTr("Press & Hold Noise Control Cycle")
                            footer: qsTr("At least two listening modes must remain enabled.")
                            enabled: airPodsTrayApp.airpodsConnected
                            opacity: airPodsTrayApp.airpodsConnected ? 1.0 : 0.55

                            MacSettingRow {
                                title: qsTr("Off")
                                MacSwitch {
                                    checked: (airPodsTrayApp.deviceInfo.listeningModeCycleMask & 0x01) !== 0
                                    onToggled: airPodsTrayApp.toggleListeningModeCycleBit(0x01)
                                }
                            }
                            MacSettingRow {
                                title: qsTr("Noise Cancellation")
                                MacSwitch {
                                    checked: (airPodsTrayApp.deviceInfo.listeningModeCycleMask & 0x02) !== 0
                                    onToggled: airPodsTrayApp.toggleListeningModeCycleBit(0x02)
                                }
                            }
                            MacSettingRow {
                                title: qsTr("Transparency")
                                MacSwitch {
                                    checked: (airPodsTrayApp.deviceInfo.listeningModeCycleMask & 0x04) !== 0
                                    onToggled: airPodsTrayApp.toggleListeningModeCycleBit(0x04)
                                }
                            }
                            MacSettingRow {
                                title: qsTr("Adaptive")
                                showDivider: false
                                MacSwitch {
                                    checked: (airPodsTrayApp.deviceInfo.listeningModeCycleMask & 0x08) !== 0
                                    onToggled: airPodsTrayApp.toggleListeningModeCycleBit(0x08)
                                }
                            }
                        }

                        MacSectionCard {
                            width: parent.width
                            title: qsTr("Accessibility & Touch")
                            enabled: airPodsTrayApp.airpodsConnected
                            opacity: airPodsTrayApp.airpodsConnected ? 1.0 : 0.55

                            MacSettingRow {
                                title: qsTr("Noise Cancellation with One AirPod")
                                subtitle: qsTr("Allow ANC while wearing only a single AirPod")
                                MacSwitch {
                                    checked: airPodsTrayApp.deviceInfo.oneBudANCMode
                                    onToggled: airPodsTrayApp.setOneBudANCMode(checked)
                                }
                            }

                            MacSettingRow {
                                title: qsTr("Press Speed")
                                MacComboBox {
                                    width: 130
                                    model: [qsTr("Default"), qsTr("Slower"), qsTr("Slowest")]
                                    currentIndex: airPodsTrayApp.deviceInfo.pressSpeed
                                    onActivated: airPodsTrayApp.setPressSpeed(currentIndex)
                                }
                            }

                            MacSettingRow {
                                title: qsTr("Press & Hold Duration")
                                MacComboBox {
                                    width: 130
                                    model: [qsTr("Default"), qsTr("Slower"), qsTr("Slowest")]
                                    currentIndex: airPodsTrayApp.deviceInfo.pressHoldDuration
                                    onActivated: airPodsTrayApp.setPressHoldDuration(currentIndex)
                                }
                            }

                            MacSettingRow {
                                title: qsTr("Volume Control on Swipe")
                                subtitle: qsTr("Swipe up or down on the AirPods stem to adjust volume")
                                showDivider: airPodsTrayApp.deviceInfo.volumeSwipeEnabled
                                MacSwitch {
                                    checked: airPodsTrayApp.deviceInfo.volumeSwipeEnabled
                                    onToggled: airPodsTrayApp.setVolumeSwipeEnabled(checked)
                                }
                            }

                            MacSettingRow {
                                visible: airPodsTrayApp.deviceInfo.volumeSwipeEnabled
                                title: qsTr("Volume Swipe Speed")
                                showDivider: false
                                MacComboBox {
                                    width: 130
                                    model: [qsTr("Default"), qsTr("Longer"), qsTr("Longest")]
                                    currentIndex: Math.max(0, Math.min(2, airPodsTrayApp.deviceInfo.volumeSwipeSpeed - 1))
                                    onActivated: airPodsTrayApp.setVolumeSwipeSpeed(currentIndex + 1)
                                }
                            }
                        }
                    }

                    // ==================================================
                    // TAB 3: CASE & MULTI-DEVICE HANDOFF
                    // ==================================================
                    Column {
                        visible: mainWindow.selectedTab === 3
                        width: parent.width
                        spacing: 18

                        Column {
                            width: parent.width
                            spacing: 2
                            Label {
                                text: qsTr("Case & Multi-Device")
                                font.pixelSize: 20
                                font.weight: Font.Bold
                                color: mainWindow.textPrimary
                            }
                            Label {
                                text: qsTr("Control case open/close responses and seamless switching with iOS & Android")
                                font.pixelSize: 12
                                color: mainWindow.textSecondary
                            }
                        }

                        MacSectionCard {
                            width: parent.width
                            title: qsTr("Case Open & Close")

                            MacSettingRow {
                                title: qsTr("Show Popup When Opening Case")
                                subtitle: qsTr("Display floating battery card when the AirPods lid opens")
                                MacSwitch {
                                    checked: airPodsTrayApp.showCasePopup
                                    onToggled: airPodsTrayApp.showCasePopup = checked
                                }
                            }

                            MacSettingRow {
                                title: qsTr("Auto-Connect When Opening Case")
                                subtitle: qsTr("Automatically connect Bluetooth when your paired case opens")
                                MacSwitch {
                                    checked: airPodsTrayApp.autoConnectOnCaseOpen
                                    onToggled: airPodsTrayApp.autoConnectOnCaseOpen = checked
                                }
                            }

                            MacSettingRow {
                                title: qsTr("Pause & Release Audio When Case Closes")
                                subtitle: qsTr("Immediately pause media and release A2DP when both buds are closed in case")
                                MacSwitch {
                                    checked: airPodsTrayApp.pauseOnCaseClose
                                    onToggled: airPodsTrayApp.pauseOnCaseClose = checked
                                }
                            }

                            MacSettingRow {
                                title: qsTr("Case Popup Preview")
                                subtitle: qsTr("Test the floating battery popup window")
                                showDivider: false
                                MacButton {
                                    text: qsTr("Show Popup")
                                    onClicked: casePopup.showPopup()
                                }
                            }
                        }

                        MacSectionCard {
                            width: parent.width
                            title: qsTr("Apple Multi-Device Auto-Switch (iOS / macOS)")
                            footer: airPodsTrayApp.vendorIdSpoofed
                                    ? qsTr("Apple VendorID spoofing (004C) is active in /etc/bluetooth/main.conf.")
                                    : qsTr("Set DeviceID = bluetooth:004C:0000:0000 under [General] in /etc/bluetooth/main.conf and restart bluetooth for iOS/macOS Smart Routing.")

                            MacSettingRow {
                                title: qsTr("Automatic Switching with Apple Devices")
                                subtitle: qsTr("Seamlessly switch audio between Linux and iPhone / iPad / Mac")
                                MacSwitch {
                                    checked: airPodsTrayApp.autoSwitchEnabled
                                    onToggled: airPodsTrayApp.autoSwitchEnabled = checked
                                }
                            }

                            MacSettingRow {
                                title: qsTr("Unlimited Devices Mode (3+ Devices via BLE)")
                                subtitle: qsTr("Auto-reconnect and take over when playing media on Linux even if 2 other devices hold the AirPods slots")
                                MacSwitch {
                                    checked: airPodsTrayApp.unlimitedDevicesMode
                                    onToggled: airPodsTrayApp.unlimitedDevicesMode = checked
                                }
                            }

                            MacSettingRow {
                                title: qsTr("Auto-Disconnect Idle Slot (Optional)")
                                subtitle: qsTr("Disconnect Classic BT 60s after another device takes audio to proactively free a slot (off by default to prevent reconnect loops)")
                                MacSwitch {
                                    checked: airPodsTrayApp.autoReleaseIdleSlot
                                    onToggled: airPodsTrayApp.autoReleaseIdleSlot = checked
                                }
                            }

                            MacSettingRow {
                                title: qsTr("VendorID Status")
                                showDivider: false
                                Rectangle {
                                    height: 22
                                    width: vendorBadgeLabel.implicitWidth + 16
                                    radius: 11
                                    color: airPodsTrayApp.vendorIdSpoofed
                                           ? (mainWindow.darkMode ? "#1E3324" : "#E8F8ED")
                                           : (mainWindow.darkMode ? "#3B2F1B" : "#FFF4E0")

                                    Label {
                                        id: vendorBadgeLabel
                                        anchors.centerIn: parent
                                        text: airPodsTrayApp.vendorIdSpoofed ? qsTr("004C Active") : qsTr("Not Configured")
                                        font.pixelSize: 11
                                        font.weight: Font.Medium
                                        color: airPodsTrayApp.vendorIdSpoofed ? "#30D158" : "#FF9F0A"
                                    }
                                }
                            }
                        }

                        MacSectionCard {
                            width: parent.width
                            title: qsTr("Android Cross-Device Handoff")

                            MacSettingRow {
                                title: qsTr("Cross-Device Connectivity with Android")
                                subtitle: qsTr("Direct L2CAP handoff with LibrePods for Android")
                                showDivider: airPodsTrayApp.crossDeviceEnabled
                                MacSwitch {
                                    checked: airPodsTrayApp.crossDeviceEnabled
                                    onToggled: airPodsTrayApp.setCrossDeviceEnabled(checked)
                                }
                            }

                            MacSettingRow {
                                visible: airPodsTrayApp.crossDeviceEnabled
                                title: qsTr("Android Phone MAC")
                                showDivider: false

                                TextField {
                                    id: newPhoneMacField
                                    width: 155
                                    height: 28
                                    font.pixelSize: 12
                                    placeholderText: (PHONE_MAC_ADDRESS !== "" ? PHONE_MAC_ADDRESS : "AA:BB:CC:DD:EE:FF")
                                    maximumLength: 32
                                }

                                MacButton {
                                    text: qsTr("Save")
                                    onClicked: airPodsTrayApp.setPhoneMac(newPhoneMacField.text)
                                }
                            }
                        }
                    }

                    // ==================================================
                    // TAB 4: GENERAL
                    // ==================================================
                    Column {
                        visible: mainWindow.selectedTab === 4
                        width: parent.width
                        spacing: 18

                        Column {
                            width: parent.width
                            spacing: 2
                            Label {
                                text: qsTr("General")
                                font.pixelSize: 20
                                font.weight: Font.Bold
                                color: mainWindow.textPrimary
                            }
                            Label {
                                text: qsTr("Device identity, charging, ear detection, and desktop integration")
                                font.pixelSize: 12
                                color: mainWindow.textSecondary
                            }
                        }

                        MacSectionCard {
                            visible: airPodsTrayApp.airpodsConnected
                            width: parent.width
                            title: qsTr("Device Name")

                            MacSettingRow {
                                title: qsTr("Name")
                                showDivider: false

                                TextField {
                                    id: newNameField
                                    width: 180
                                    height: 28
                                    font.pixelSize: 12
                                    placeholderText: airPodsTrayApp.deviceInfo.deviceName
                                    maximumLength: 32
                                }

                                MacButton {
                                    primary: true
                                    text: qsTr("Rename")
                                    onClicked: airPodsTrayApp.renameAirPods(newNameField.text)
                                }
                            }
                        }

                        MacSectionCard {
                            width: parent.width
                            title: qsTr("Ear Detection & Charging")

                            MacSettingRow {
                                title: qsTr("Pause When Removing AirPods")
                                MacComboBox {
                                    width: 145
                                    model: [qsTr("One Removed"), qsTr("Both Removed"), qsTr("Never")]
                                    currentIndex: airPodsTrayApp.earDetectionBehavior
                                    onActivated: airPodsTrayApp.earDetectionBehavior = currentIndex
                                }
                            }

                            MacSettingRow {
                                visible: airPodsTrayApp.airpodsConnected
                                title: qsTr("Hardware Automatic Ear Detection")
                                MacSwitch {
                                    checked: airPodsTrayApp.deviceInfo.hwEarDetection
                                    onToggled: airPodsTrayApp.setHwEarDetection(checked)
                                }
                            }

                            MacSettingRow {
                                visible: airPodsTrayApp.airpodsConnected
                                title: qsTr("Hardware Automatic Connection")
                                MacSwitch {
                                    checked: airPodsTrayApp.deviceInfo.hwAutoConnect
                                    onToggled: airPodsTrayApp.setHwAutoConnect(checked)
                                }
                            }

                            MacSettingRow {
                                visible: airPodsTrayApp.airpodsConnected
                                title: qsTr("Case Charging Sounds")
                                MacSwitch {
                                    checked: airPodsTrayApp.deviceInfo.inCaseTone
                                    onToggled: airPodsTrayApp.setInCaseTone(checked)
                                }
                            }

                            MacSettingRow {
                                visible: airPodsTrayApp.airpodsConnected
                                title: qsTr("Optimized Charge Limit")
                                showDivider: false
                                MacSwitch {
                                    checked: airPodsTrayApp.deviceInfo.dynamicEndOfCharge
                                    onToggled: airPodsTrayApp.setDynamicEndOfCharge(checked)
                                }
                            }
                        }

                        MacSectionCard {
                            width: parent.width
                            title: qsTr("Application")

                            MacSettingRow {
                                title: qsTr("Status Bar Display")
                                subtitle: qsTr("What to show on the system tray / panel status icon")
                                MacComboBox {
                                    width: 175
                                    model: [
                                        qsTr("Auto (Battery + dB Alert)"),
                                        qsTr("Battery Percentage"),
                                        qsTr("Live Sound Level (dB)"),
                                        qsTr("Icon Only")
                                    ]
                                    currentIndex: airPodsTrayApp.statusBarMode
                                    onActivated: airPodsTrayApp.statusBarMode = currentIndex
                                }
                            }

                            MacSettingRow {
                                title: qsTr("Start at Login")
                                MacSwitch {
                                    checked: airPodsTrayApp.autoStartManager.autoStartEnabled
                                    onToggled: airPodsTrayApp.autoStartManager.autoStartEnabled = checked
                                }
                            }

                            MacSettingRow {
                                title: qsTr("Desktop Notifications")
                                MacSwitch {
                                    checked: airPodsTrayApp.notificationsEnabled
                                    onToggled: airPodsTrayApp.notificationsEnabled = checked
                                }
                            }

                            MacSettingRow {
                                title: qsTr("Bluetooth Retry Attempts")
                                SpinBox {
                                    from: 1
                                    to: 10
                                    value: airPodsTrayApp.retryAttempts
                                    onValueModified: airPodsTrayApp.retryAttempts = value
                                }
                            }

                            MacSettingRow {
                                title: qsTr("Magic Cloud Keys")
                                subtitle: qsTr("Transfer AirPods BLE decryption keys via QR code")
                                showDivider: false
                                MacButton {
                                    text: qsTr("Show QR")
                                    onClicked: keysQrDialog.show()
                                }
                            }
                        }
                    }
                }
            }
        }
    }

        // Hairline Horizontal Divider above macOS Window Status Bar
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: mainWindow.separatorColor
        }

        // ============================================================
        // macOS Bottom Window Status Bar
        // ============================================================
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 28
            color: mainWindow.sidebarBg

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                spacing: 12

                // Connection status
                RowLayout {
                    spacing: 6
                    Rectangle {
                        width: 7
                        height: 7
                        radius: 3.5
                        color: airPodsTrayApp.airpodsConnected ? "#30D158" : "#8E8E93"
                    }
                    Label {
                        text: airPodsTrayApp.airpodsConnected
                              ? ((airPodsTrayApp.deviceInfo.deviceName !== "" ? airPodsTrayApp.deviceInfo.deviceName : qsTr("AirPods"))
                                 + " · " + (airPodsTrayApp.ownsConnection ? qsTr("Active") : qsTr("Other Device")))
                              : qsTr("Disconnected")
                        font.pixelSize: 11
                        font.weight: Font.Medium
                        color: mainWindow.textPrimary
                    }
                }

                // Battery compact readout
                Label {
                    visible: airPodsTrayApp.deviceInfo.batteryStatus !== ""
                    text: airPodsTrayApp.deviceInfo.batteryStatus
                    font.pixelSize: 11
                    color: mainWindow.textSecondary
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }

                Item {
                    visible: airPodsTrayApp.deviceInfo.batteryStatus === ""
                    Layout.fillWidth: true
                }

                // Active Noise Control mode pill
                Label {
                    visible: airPodsTrayApp.airpodsConnected
                    text: {
                        var m = airPodsTrayApp.deviceInfo.noiseControlMode
                        if (m === 1) return qsTr("ANC")
                        if (m === 2) return qsTr("Transparency")
                        if (m === 3) return qsTr("Adaptive")
                        return qsTr("Off")
                    }
                    font.pixelSize: 11
                    font.weight: Font.Medium
                    color: {
                        var m = airPodsTrayApp.deviceInfo.noiseControlMode
                        if (m === 1) return "#0A84FF"
                        if (m === 2) return "#30D158"
                        if (m === 3) return "#BF5AF2"
                        return mainWindow.textSecondary
                    }
                }

                // Live dB SPL indicator pill
                Rectangle {
                    visible: airPodsTrayApp.airpodsConnected
                    readonly property string cat: airPodsTrayApp.soundLevelMonitor.levelCategory
                    readonly property color col: cat === "High" ? "#FF453A"
                                               : (cat === "Loud" ? "#FF9F0A"
                                               : (cat === "OK" ? "#30D158" : "#8E8E93"))
                    height: 18
                    width: statusBarSplText.implicitWidth + 12
                    radius: 9
                    color: Qt.rgba(col.r, col.g, col.b, 0.16)

                    Label {
                        id: statusBarSplText
                        anchors.centerIn: parent
                        text: airPodsTrayApp.soundLevelMonitor.currentDb > 0
                              ? (airPodsTrayApp.soundLevelMonitor.currentDb + " dB · " + parent.cat)
                              : qsTr("— dB")
                        font.pixelSize: 10
                        font.weight: Font.DemiBold
                        color: parent.col
                    }
                }
            }
        }
    }
}
