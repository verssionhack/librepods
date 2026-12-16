#include <QCoreApplication>
#include <QEventLoop>
#include <QList>
#include <QPair>
#include <QTemporaryFile>
#include <QTextStream>
#include <QTimer>
#include <iostream>

#include "airpods_packets.h"
#include "ble/blemanager.h"
#include "media/soundlevelmonitor.h"
#include "logger.h"
#include "smartroutingcontroller.h"
#include "aacpsocket.h"

Q_LOGGING_CATEGORY(librepods, "librepods")

#define CHECK(cond, msg)                                                           \
    do                                                                             \
    {                                                                              \
        if (!(cond))                                                               \
        {                                                                          \
            std::cerr << "FAIL [" << __LINE__ << "]: " << (msg) << std::endl;      \
            return 1;                                                              \
        }                                                                          \
    } while (0)

using namespace AirPodsPackets;
using namespace AirPodsPackets::SmartRouting;

static int testPacketBuildersAndParsers()
{
    // 1. OwnsConnection control command
    CHECK(OwnsConnection::OWN == QByteArray::fromHex("0400040009000601000000"),
          "OwnsConnection::OWN hex mismatch");
    CHECK(OwnsConnection::RELEASE == QByteArray::fromHex("0400040009000600000000"),
          "OwnsConnection::RELEASE hex mismatch");
    CHECK(OwnsConnection::parseState(OwnsConnection::OWN) == std::optional<bool>(true),
          "OwnsConnection::parseState(OWN) should be true");
    CHECK(OwnsConnection::parseState(OwnsConnection::RELEASE) == std::optional<bool>(false),
          "OwnsConnection::parseState(RELEASE) should be false");

    // 2. Parse ConnectedDevices (0x2E): 2 devices
    // Header(6) + 2 bytes + count(2) + dev1(6 MAC + 2 info) + dev2(6 MAC + 2 info)
    QByteArray connectedPkt = QByteArray::fromHex(
        "040004002e00"
        "0000"
        "02"
        "1122334455660102"
        "aabbccddeeff0304");
    auto devices = parseConnectedDevices(connectedPkt);
    CHECK(devices.has_value(), "parseConnectedDevices should succeed");
    CHECK(devices->size() == 2, "Expected 2 connected devices");
    CHECK(devices->at(0).mac == "11:22:33:44:55:66", "Device 0 MAC mismatch");
    CHECK(devices->at(0).info1 == 0x01 && devices->at(0).info2 == 0x02, "Device 0 info mismatch");
    CHECK(devices->at(1).mac == "AA:BB:CC:DD:EE:FF", "Device 1 MAC mismatch");
    CHECK(devices->at(1).info1 == 0x03 && devices->at(1).info2 == 0x04, "Device 1 info mismatch");

    // 3. Parse AudioSource (0x0E): MAC is reversed on the wire
    // Target MAC AA:BB:CC:DD:EE:FF -> wire bytes FF EE DD CC BB AA, type = Media (0x02)
    QByteArray audioSourcePkt = QByteArray::fromHex("040004000e00ffeeddccbbaa02");
    auto source = parseAudioSource(audioSourcePkt);
    CHECK(source.has_value(), "parseAudioSource should succeed");
    CHECK(source->mac == "AA:BB:CC:DD:EE:FF", "AudioSource reversed MAC mismatch");
    CHECK(source->type == AudioSourceType::Media, "AudioSource type should be Media");

    // 4. Outgoing SmartRouting packet payload length & reversed target MAC verification
    const QString selfMac = QStringLiteral("11:22:33:44:55:66");
    const QString iosMac = QStringLiteral("AA:BB:CC:DD:EE:FF");

    auto verifyRelayEnvelope = [&](const QByteArray &pkt, const char *name) -> bool {
        if (!pkt.startsWith(RELAY_HEADER))
        {
            std::cerr << name << " missing RELAY_HEADER" << std::endl;
            return false;
        }
        if (pkt.mid(6, 6) != QByteArray::fromHex("ffeeddccbbaa"))
        {
            std::cerr << name << " target MAC not reversed" << std::endl;
            return false;
        }
        quint16 declaredLen = static_cast<quint8>(pkt.at(12)) |
                              (static_cast<quint16>(static_cast<quint8>(pkt.at(13))) << 8);
        int actualLen = pkt.size() - 14;
        if (declaredLen != actualLen)
        {
            std::cerr << name << " length mismatch: declared=" << declaredLen
                      << " actual=" << actualLen << std::endl;
            return false;
        }
        return true;
    };

    const QByteArray newDevPkt = createMediaInformationNewDevicePacket(selfMac, iosMac, "Mac");
    CHECK(verifyRelayEnvelope(newDevPkt, "MediaInformationNewDevice"), "NewDevice envelope invalid");
    CHECK(newDevPkt.size() == 6 + 6 + 2 + 104, "MediaInformationNewDevice total size should be 118 bytes");
    CHECK(extractOpackBtName(newDevPkt.mid(14)) == "Mac", "extractOpackBtName should decode Mac");

    const QByteArray tipiPkt = createAddTiPiDevicePacket(selfMac, iosMac, "Mac");
    CHECK(verifyRelayEnvelope(tipiPkt, "AddTiPiDevice"), "AddTiPi envelope invalid");
    CHECK(tipiPkt.size() == 6 + 6 + 2 + 78, "AddTiPiDevice total size should be 92 bytes");
    CHECK(tipiPkt.contains("idleTime") && !tipiPkt.contains("iidleTime"), "AddTiPiDevice idleTime tag must be clean");

    const QByteArray mediaYesPkt = createMediaInformationPacket(selfMac, iosMac, true, "Mac");
    CHECK(verifyRelayEnvelope(mediaYesPkt, "MediaInformation(YES)"), "MediaInfo YES envelope invalid");
    CHECK(mediaYesPkt.size() == 6 + 6 + 2 + 126, "MediaInformation(YES) total size should be 140 bytes");
    CHECK(mediaYesPkt.contains(QByteArray("\x43" "YES", 4)), "YES must have OPACK length tag 0x43");
    CHECK(mediaYesPkt.contains(QByteArray("\x46" "btName" "\x43" "Mac", 11)), "btName must have OPACK tag 0x46");

    const QByteArray showUiPkt = createSmartRoutingShowUIPacket(iosMac);
    CHECK(verifyRelayEnvelope(showUiPkt, "ShowUI"), "ShowUI envelope invalid");
    CHECK(showUiPkt.size() == 6 + 6 + 2 + 126, "ShowUI total size should be 140 bytes");

    const QByteArray hijackPkt = createHijackRequestPacket(iosMac);
    CHECK(verifyRelayEnvelope(hijackPkt, "HijackRequest"), "HijackRequest envelope invalid");
    CHECK(hijackPkt.size() == 6 + 6 + 2 + 98, "HijackRequest total size should be 112 bytes");

    const QByteArray reversePkt = createHijackReversedPacket(iosMac);
    CHECK(verifyRelayEnvelope(reversePkt, "HijackReversed"), "HijackReversed envelope invalid");
    CHECK(reversePkt.size() == 6 + 6 + 2 + 89, "HijackReversed total size should be 103 bytes");

    // 5. Parse SmartRoutingResponse (0x11) from iPhone
    QByteArray respPayload;
    respPayload.append(RESPONSE_HEADER);
    respPayload.append(QByteArray::fromHex("ffeeddccbbaa")); // iPhone MAC reversed
    respPayload.append(QByteArray::fromHex("0000"));
    appendOpackString(respPayload, "btName");
    appendOpackString(respPayload, "iPhone");
    appendOpackString(respPayload, "audioRoutingSetOwnershipToFalse");
    respPayload.append(static_cast<char>(0x01));

    auto parsedResp = parseSmartRoutingResponse(respPayload);
    CHECK(parsedResp.has_value(), "parseSmartRoutingResponse should succeed");
    CHECK(parsedResp->senderMac == iosMac, "Response sender MAC mismatch");
    CHECK(parsedResp->detectedDeviceType == "iPhone", "Response should detect iPhone");
    CHECK(parsedResp->setOwnershipToFalse, "Response should detect SetOwnershipToFalse");
    CHECK(!parsedResp->reverseBannerTapped, "Response should not mark reverseBannerTapped");

    // 6. splitAacpPackets splits concatenated incoming L2CAP frames cleanly
    const QByteArray combined = OwnsConnection::OWN + connectedPkt + audioSourcePkt;
    const QList<QByteArray> split = Parse::splitAacpPackets(combined);
    CHECK(split.size() == 3, "splitAacpPackets should split 3 concatenated packets");
    CHECK(split.at(0) == OwnsConnection::OWN, "split packet 0 mismatch");
    CHECK(split.at(1) == connectedPkt, "split packet 1 mismatch");
    CHECK(split.at(2) == audioSourcePkt, "split packet 2 mismatch");

    const QByteArray ackAndData = Parse::HANDSHAKE_ACK + QByteArray::fromHex("0000") + OwnsConnection::RELEASE;
    const QList<QByteArray> splitAck = Parse::splitAacpPackets(ackAndData);
    CHECK(splitAck.size() == 2, "splitAacpPackets should split HANDSHAKE_ACK + data packet");
    CHECK(splitAck.at(1) == OwnsConnection::RELEASE, "split packet after ack mismatch");

    // 7. New AACP hardware & accessibility control commands + StemPress
    CHECK(MicMode::parseMode(MicMode::getPacket(2)) == std::optional<quint8>(2), "MicMode roundtrip failed");
    CHECK(DoubleClickInterval::parseValue(DoubleClickInterval::getPacket(1)) == std::optional<quint8>(1), "DoubleClickInterval roundtrip failed");
    CHECK(ClickHoldInterval::parseValue(ClickHoldInterval::getPacket(2)) == std::optional<quint8>(2), "ClickHoldInterval roundtrip failed");
    CHECK(ListeningModeConfigs::parseBitmask(ListeningModeConfigs::getPacket(0x0F)) == std::optional<quint8>(0x0F), "ListeningModeConfigs roundtrip failed");
    CHECK(ChimeVolume::parseVolume(ChimeVolume::getPacket(75)) == std::optional<quint8>(75), "ChimeVolume roundtrip failed");
    CHECK(VolumeSwipe::parseInterval(VolumeSwipe::getIntervalPacket(2)) == std::optional<quint8>(2), "VolumeSwipe interval roundtrip failed");
    CHECK(CallManagement::parseFlipped(CallManagement::getPacket(true)) == std::optional<bool>(true), "CallManagement flipped roundtrip failed");
    CHECK(CallManagement::parseFlipped(CallManagement::getPacket(false)) == std::optional<bool>(false), "CallManagement default roundtrip failed");
    CHECK(SleepDetection::parseState(SleepDetection::ENABLED) == std::optional<bool>(true), "SleepDetection roundtrip failed");
    CHECK(InCaseTone::parseState(InCaseTone::DISABLED) == std::optional<bool>(false), "InCaseTone roundtrip failed");
    CHECK(PpeToggle::parseState(PpeToggle::ENABLED) == std::optional<bool>(true), "PpeToggle roundtrip failed");
    CHECK(DynamicEndOfCharge::parseState(DynamicEndOfCharge::ENABLED) == std::optional<bool>(true), "DynamicEndOfCharge roundtrip failed");
    CHECK(StemConfig::parseBitmask(StemConfig::getPacket(0x06)) == std::optional<quint8>(0x06), "StemConfig roundtrip failed");
    CHECK(AdaptiveNoise::parseLevel(AdaptiveNoise::getPacket(65)) == std::optional<int>(65), "AdaptiveNoise parseLevel failed");

    auto stemEv = StemPress::parsePacket(QByteArray::fromHex("0400040019000602"));
    CHECK(stemEv.has_value(), "StemPress parse failed");
    CHECK(stemEv->pressType == StemPress::PressType::DoublePress, "StemPress DoublePress mismatch");
    CHECK(stemEv->bud == StemPress::Bud::Right, "StemPress Right bud mismatch");

    // 8. BLE Proximity Pairing case lid OPEN vs CLOSED parsing
    // AirPods Pro 2 USB-C (0x2420), paired=0x01, status=0x64 (thisInCase|primaryLeft|bothInCase),
    // podsBattery=0x98 (L=80%, R=90%), flagsAndCase=0x7A (L+R+Case charging, case=100%), lid=0x01 (open), color=0x00, conn=0x00
    QByteArray bleOpen = QByteArray::fromHex("071901242064987a010000") + QByteArray(16, '\0');
    auto parsedOpen = BleManager::parseProximityData("AA:BB:CC:DD:EE:FF", "AirPods Pro", bleOpen);
    CHECK(parsedOpen.has_value(), "BLE lid open packet should parse");
    CHECK(parsedOpen->modelName == AirpodsTrayApp::Enums::AirPodsModel::AirPodsPro2USBC, "BLE model should be AirPodsPro2USBC");
    CHECK(parsedOpen->lidState == BleInfo::LidState::OPEN, "BLE lid bit 3 == 0 should be OPEN");
    CHECK(parsedOpen->leftPodBattery == 80 && parsedOpen->rightPodBattery == 90 && parsedOpen->caseBattery == 100,
          "BLE nibble batteries mismatch");
    CHECK(parsedOpen->leftCharging && parsedOpen->rightCharging && parsedOpen->caseCharging,
          "BLE charging flags mismatch");

    // Same packet with lid bit 3 set (0x09) -> CLOSED
    QByteArray bleClosed = QByteArray::fromHex("071901242064987a090000") + QByteArray(16, '\0');
    auto parsedClosed = BleManager::parseProximityData("AA:BB:CC:DD:EE:FF", "AirPods Pro", bleClosed);
    CHECK(parsedClosed.has_value(), "BLE lid closed packet should parse");
    CHECK(parsedClosed->lidState == BleInfo::LidState::CLOSED, "BLE lid bit 3 == 1 should be CLOSED");
    CHECK(parsedClosed->areBothPodsInCase, "BLE bothPodsInCase flag mismatch");

    // 9. PPE Cap Level (0x38) & RTBuddy SPL0 (0x17) & SoundLevelMonitor calibration
    CHECK(PpeCapLevel::getPacket(82) == QByteArray::fromHex("0400040009003852000000"),
          "PPE Cap Level 82 dB packet hex mismatch");
    CHECK(PpeCapLevel::parseLevel(PpeCapLevel::getPacket(85)) == std::optional<quint8>(85),
          "PPE Cap Level roundtrip failed");
    CHECK(PpeCapLevel::parseLevel(PpeCapLevel::getPacket(60)) == std::optional<quint8>(75),
          "PPE Cap Level should clamp low values to 75 dB");

    const QByteArray splSub = SoundPressure::createSplSubscriptionPacket(1, 500000u);
    CHECK(splSub.startsWith(QByteArray::fromHex("04000400170000001000")),
          "SPL0 RTBuddy subscription header/descriptor mismatch");
    const quint16 subLen = static_cast<quint8>(splSub.at(10)) |
                           (static_cast<quint16>(static_cast<quint8>(splSub.at(11))) << 8);
    CHECK(splSub.size() == 12 + subLen, "SPL0 RTBuddy length field mismatch");

    // Construct an incoming RTBuddy SENSOR_DATA_WX packet carrying SPL0 (service=17) with 76.5 dB float
    float sampleDb = 76.5f;
    QByteArray splFloatBytes(reinterpret_cast<const char *>(&sampleDb), sizeof(float));
    QByteArray cmdProto;
    cmdProto.append(static_cast<char>(0x08)); // field 1: service
    cmdProto.append(static_cast<char>(17));   // SPL0
    cmdProto.append(static_cast<char>(0x1A)); // field 3: payload
    cmdProto.append(static_cast<char>(splFloatBytes.size()));
    cmdProto.append(splFloatBytes);
    QByteArray wxProto;
    wxProto.append(static_cast<char>(0x08)); // field 1: seq
    wxProto.append(static_cast<char>(5));
    wxProto.append(static_cast<char>(0x3A)); // field 7: command
    wxProto.append(static_cast<char>(cmdProto.size()));
    wxProto.append(cmdProto);
    QByteArray incomingSpl = QByteArray::fromHex("04000400170000001000");
    incomingSpl.append(static_cast<char>(wxProto.size() & 0xFF));
    incomingSpl.append(static_cast<char>((wxProto.size() >> 8) & 0xFF));
    incomingSpl.append(wxProto);

    auto parsedSpl = SoundPressure::parseSplTelemetry(incomingSpl);
    CHECK(parsedSpl.has_value(), "SPL0 RTBuddy telemetry should parse");
    CHECK(parsedSpl->seq == 5, "SPL0 seq mismatch");
    CHECK(parsedSpl->dbSpl.has_value() && *parsedSpl->dbSpl > 76.0 && *parsedSpl->dbSpl < 77.0,
          "SPL0 float dB decoding mismatch");

    // SoundLevelMonitor calibrated dB math (true RMS) & categories
    CHECK(SoundLevelMonitor::computeCalibratedSplDb(0.0, 50) == 0.0, "Silence should report 0 dB");
    const double quietDb = SoundLevelMonitor::computeCalibratedSplDb(0.06, 36);
    const double midDb = SoundLevelMonitor::computeCalibratedSplDb(0.12, 50);
    const double highDb = SoundLevelMonitor::computeCalibratedSplDb(0.12, 100);
    CHECK(quietDb > 50.0 && quietDb < 65.0, "36% volume music should sit in quiet OK range (~57 dB)");
    CHECK(midDb > 65.0 && midDb < 78.0, "50% volume music should sit in OK range (~71 dB)");
    CHECK(highDb > 85.0 && highDb < 95.0, "100% volume music should sit in Loud/High range (~90 dB)");
    CHECK(SoundLevelMonitor::categoryForDb(0) == "Silent", "Category 0 mismatch");
    CHECK(SoundLevelMonitor::categoryForDb(72) == "OK", "Category 72 mismatch");
    CHECK(SoundLevelMonitor::categoryForDb(84) == "Loud", "Category 84 mismatch");
    CHECK(SoundLevelMonitor::categoryForDb(93) == "High", "Category 93 mismatch");

    return 0;
}

static int testStateMachineFlows()
{
    SmartRoutingController ctrl;
    ctrl.setLocalMac("11:22:33:44:55:66");

    QList<QByteArray> sentPackets;
    QStringList yieldedPeers;
    int activateCount = 0;
    QList<QPair<QString, QString>> notifications;

    QObject::connect(&ctrl, &SmartRoutingController::sendPacketRequested,
                     [&](const QByteArray &pkt, const QString &) { sentPackets.append(pkt); });
    QObject::connect(&ctrl, &SmartRoutingController::yieldAudioRequested,
                     [&](const QString &peer) { yieldedPeers.append(peer); });
    QObject::connect(&ctrl, &SmartRoutingController::activateAudioRequested,
                     [&]() { activateCount++; });
    QObject::connect(&ctrl, &SmartRoutingController::showNotificationRequested,
                     [&](const QString &t, const QString &m) { notifications.append({t, m}); });

    // Step 1: AirPods report Linux + iPhone connected -> Linux sends MediaInfoNewDevice + AddTiPi to iPhone
    QByteArray connectedPkt = QByteArray::fromHex(
        "040004002e00000002"
        "1122334455660100"
        "aabbccddeeff0100");
    CHECK(ctrl.handlePacket(connectedPkt), "ConnectedDevices should be handled");
    CHECK(ctrl.hasOtherConnectedDevices(), "Should detect other connected device");
    CHECK(sentPackets.size() == 2, "Should send MediaInfoNewDevice + AddTiPi for new peer");
    sentPackets.clear();

    // Step 2: iPhone sends SmartRouting SetOwnershipToFalse -> Linux yields audio & sends OWNS=0
    QByteArray iosHijack = RESPONSE_HEADER + QByteArray::fromHex("ffeeddccbbaa0000");
    appendOpackString(iosHijack, "btName");
    appendOpackString(iosHijack, "iPhone");
    appendOpackString(iosHijack, "audioRoutingSetOwnershipToFalse");
    iosHijack.append(static_cast<char>(0x01));

    CHECK(ctrl.handlePacket(iosHijack), "SmartRoutingResponse should be handled");
    CHECK(!ctrl.ownsConnection(), "Should no longer own connection");
    CHECK(!ctrl.shouldActivateAudioOnEarDetection(), "Should not activate A2DP on ear detection while iOS owns");
    CHECK(sentPackets.size() == 1 && sentPackets.first() == OwnsConnection::RELEASE,
          "Should send OwnsConnection::RELEASE");
    CHECK(yieldedPeers.size() == 1 && yieldedPeers.first() == "iPhone", "Should yield audio to iPhone");
    CHECK(notifications.size() == 1 && notifications.first().second.contains("iPhone"),
          "Should notify switched to iPhone");
    CHECK(ctrl.otherConnectedDevicesSummary().contains("iPhone"), "Summary should remember iPhone label");
    sentPackets.clear();

    // Step 3: Automatic takeover during cooldown should be skipped
    CHECK(!ctrl.requestTakeOver(/*manual=*/false, /*reverse=*/false, /*budsInEar=*/true),
          "Auto takeover should respect ownership-loss cooldown");

    // Step 4: Manual takeover bypasses cooldown and sends OWNS=1 + MediaInfo + ShowUI + Hijack
    // before delayed A2DP activation fires
    CHECK(ctrl.requestTakeOver(/*manual=*/true, /*reverse=*/false, /*budsInEar=*/true),
          "Manual takeover should succeed");
    CHECK(ctrl.ownsConnection(), "Should now own connection");
    CHECK(activateCount == 0, "A2DP activation should wait for hijack packets when peers exist");
    CHECK(sentPackets.size() == 4, "Manual takeover should send OWNS=1, MediaInfo, ShowUI, Hijack");
    CHECK(sentPackets.at(0) == OwnsConnection::OWN, "First packet should be OWNS=1");

    // Wait for delayed A2DP activation timer (450ms)
    QEventLoop loop;
    QTimer::singleShot(550, &loop, &QEventLoop::quit);
    loop.exec();
    CHECK(activateCount == 1, "Delayed A2DP activation should fire after takeover packets");
    sentPackets.clear();

    // Step 5: iPhone taps Reverse Banner -> Linux sets disconnectedBecauseReversed
    QByteArray iosReverse = RESPONSE_HEADER + QByteArray::fromHex("ffeeddccbbaa0000");
    appendOpackString(iosReverse, "audioRoutingSetOwnershipToFalse");
    appendOpackString(iosReverse, "ReverseBannerTapped");
    CHECK(ctrl.handlePacket(iosReverse), "Reverse packet should be handled");
    CHECK(ctrl.disconnectedBecauseReversed(), "disconnectedBecauseReversed should be true");
    sentPackets.clear();

    // Step 6: AudioSource = None clears disconnectedBecauseReversed
    QByteArray audioNone = QByteArray::fromHex("040004000e00ffeeddccbbaa00");
    CHECK(ctrl.handlePacket(audioNone), "AudioSource None should be handled");
    CHECK(!ctrl.disconnectedBecauseReversed(), "AudioSource None should clear reversed flag");

    // Step 7: VendorID spoofing config detection
    QTemporaryFile conf;
    CHECK(conf.open(), "Temp conf should open");
    {
        QTextStream out(&conf);
        out << "[General]\n"
            << "# DeviceID = bluetooth:004C:0000:0000\n";
    }
    conf.flush();
    CHECK(!SmartRoutingController::isVendorIdSpoofed(conf.fileName()),
          "Commented DeviceID should not count as spoofed");

    {
        QTextStream out(&conf);
        out << "DeviceID = bluetooth:004C:0000:0000\n";
    }
    conf.flush();
    CHECK(SmartRoutingController::isVendorIdSpoofed(conf.fileName()),
          "Active Apple DeviceID should be detected");

    // Step 8: Direct L2CAP bdaddr parsing (little-endian byte order for Linux AF_BLUETOOTH)
    {
        uint8_t bdaddr[6] = {};
        CHECK(AacpSocket::parseMacToBdaddr(QStringLiteral("68:3E:C0:A8:82:91"), bdaddr),
              "Valid MAC should parse into bdaddr");
        CHECK(bdaddr[0] == 0x91 && bdaddr[1] == 0x82 && bdaddr[2] == 0xA8 &&
                  bdaddr[3] == 0xC0 && bdaddr[4] == 0x3E && bdaddr[5] == 0x68,
              "bdaddr bytes should be reversed (little-endian)");
        CHECK(AacpSocket::parseMacToBdaddr(QStringLiteral("aa:bb:cc:dd:ee:ff"), bdaddr),
              "Lowercase MAC should parse");
        CHECK(!AacpSocket::parseMacToBdaddr(QStringLiteral("68:3E:C0:A8:82"), bdaddr),
              "Short MAC should be rejected");
        CHECK(!AacpSocket::parseMacToBdaddr(QStringLiteral("ZZ:3E:C0:A8:82:91"), bdaddr),
              "Invalid hex MAC should be rejected");
    }

    return 0;
}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    if (int rc = testPacketBuildersAndParsers(); rc != 0)
        return rc;
    if (int rc = testStateMachineFlows(); rc != 0)
        return rc;

    std::cout << "All SmartRouting tests passed!" << std::endl;
    return 0;
}
