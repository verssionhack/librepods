// airpods_packets.h
#ifndef AIRPODS_PACKETS_H
#define AIRPODS_PACKETS_H

#include <QByteArray>
#include <QList>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <optional>
#include <climits>
#include <cstring>

#include "enums.h"
#include "BasicControlCommand.hpp"

namespace AirPodsPackets
{
    // Noise Control Mode Packets
    namespace NoiseControl
    {
        using NoiseControlMode = AirpodsTrayApp::Enums::NoiseControlMode;
        static const QByteArray HEADER = ControlCommand::HEADER + 0x0D;
        static const QByteArray OFF = ControlCommand::createCommand(0x0D, 0x01);
        static const QByteArray NOISE_CANCELLATION = ControlCommand::createCommand(0x0D, 0x02);
        static const QByteArray TRANSPARENCY = ControlCommand::createCommand(0x0D, 0x03);
        static const QByteArray ADAPTIVE = ControlCommand::createCommand(0x0D, 0x04);

        static const QByteArray getPacketForMode(AirpodsTrayApp::Enums::NoiseControlMode mode)
        {
            switch (mode)
            {
            case NoiseControlMode::Off:
                return OFF;
            case NoiseControlMode::NoiseCancellation:
                return NOISE_CANCELLATION;
            case NoiseControlMode::Transparency:
                return TRANSPARENCY;
            case NoiseControlMode::Adaptive:
                return ADAPTIVE;
            default:
                return QByteArray();
            }
        }

        inline std::optional<NoiseControlMode> parseMode(const QByteArray &data)
        {
            char mode = ControlCommand::parseActive(data).value_or(CHAR_MAX) - 1;
            if (mode < static_cast<quint8>(NoiseControlMode::MinValue) ||
                mode > static_cast<quint8>(NoiseControlMode::MaxValue))
            {
                return std::nullopt;
            }
            return static_cast<NoiseControlMode>(mode);
        }
    }

    // One Bud ANC Mode
    namespace OneBudANCMode
    {
        using Type = BasicControlCommand<0x1B>;
        static const QByteArray ENABLED = Type::ENABLED;
        static const QByteArray DISABLED = Type::DISABLED;
        static const QByteArray HEADER = Type::HEADER;
        inline std::optional<bool> parseState(const QByteArray &data) { return Type::parseState(data); }
    }

    // Volume Swipe
    namespace VolumeSwipe
    {
        using Type = BasicControlCommand<0x25>;
        static const QByteArray ENABLED = Type::ENABLED;
        static const QByteArray DISABLED = Type::DISABLED;
        static const QByteArray HEADER = Type::HEADER;
        inline std::optional<bool> parseState(const QByteArray &data) { return Type::parseState(data); }

        static const QByteArray INTERVAL_HEADER = ControlCommand::HEADER + static_cast<char>(0x23);
        static QByteArray getIntervalPacket(quint8 interval)
        {
            return ControlCommand::createCommand(0x23, interval);
        }
        inline std::optional<quint8> parseInterval(const QByteArray &data)
        {
            if (!data.startsWith(INTERVAL_HEADER) || data.size() < INTERVAL_HEADER.size() + 1)
                return std::nullopt;
            return static_cast<quint8>(data.at(INTERVAL_HEADER.size()));
        }
    }

    // Adaptive Volume Config
    namespace AdaptiveVolume
    {
        using Type = BasicControlCommand<0x26>;
        static const QByteArray ENABLED = Type::ENABLED;
        static const QByteArray DISABLED = Type::DISABLED;
        static const QByteArray HEADER = Type::HEADER;
        inline std::optional<bool> parseState(const QByteArray &data) { return Type::parseState(data); }
    }

    // Conversational Awareness
    namespace ConversationalAwareness
    {
        using Type = BasicControlCommand<0x28>;
        static const QByteArray ENABLED = Type::ENABLED;
        static const QByteArray DISABLED = Type::DISABLED;
        static const QByteArray HEADER = Type::HEADER;
        static const QByteArray DATA_HEADER = QByteArray::fromHex("040004004B00020001");
        inline std::optional<bool> parseState(const QByteArray &data) { return Type::parseState(data); }
    }

    // Hearing Assist
    namespace HearingAssist
    {
        using Type = BasicControlCommand<0x33>;
        static const QByteArray ENABLED = Type::ENABLED;
        static const QByteArray DISABLED = Type::DISABLED;
        static const QByteArray HEADER = Type::HEADER;
        inline std::optional<bool> parseState(const QByteArray &data) { return Type::parseState(data); }
    }

    // Hearing Aid
    namespace HearingAid
    {
        static const QByteArray HEADER = ControlCommand::HEADER + static_cast<char>(0x2C);
        static const QByteArray ENABLED = ControlCommand::createCommand(0x2C, 0x01, 0x01);
        static const QByteArray DISABLED = ControlCommand::createCommand(0x2C, 0x02, 0x02);

        inline std::optional<bool> parseState(const QByteArray &data)
        {
            if (!data.startsWith(HEADER) || data.size() < HEADER.size() + 2)
                return std::nullopt;

            QByteArray value = data.mid(HEADER.size(), 2);
            if (value.size() != 2)
                return std::nullopt;

            char b1 = value.at(0);
            char b2 = value.at(1);

            if (b1 == 0x01 && b2 == 0x01)
                return true;
            if (b1 == 0x02 || b2 == 0x02)
                return false;

            return std::nullopt;
        }
    }

    // Allow Off Option
    namespace AllowOffOption
    {
        using Type = BasicControlCommand<0x34>;
        static const QByteArray ENABLED = Type::ENABLED;
        static const QByteArray DISABLED = Type::DISABLED;
        static const QByteArray HEADER = Type::HEADER;
        inline std::optional<bool> parseState(const QByteArray &data) { return Type::parseState(data); }
    }

    // Microphone Mode (0x01: 0=Auto, 1=Right, 2=Left)
    namespace MicMode
    {
        static const QByteArray HEADER = ControlCommand::HEADER + static_cast<char>(0x01);
        inline QByteArray getPacket(quint8 mode) { return ControlCommand::createCommand(0x01, mode); }
        inline std::optional<quint8> parseMode(const QByteArray &data)
        {
            if (!data.startsWith(HEADER) || data.size() < HEADER.size() + 1)
                return std::nullopt;
            quint8 v = static_cast<quint8>(data.at(HEADER.size()));
            return (v <= 2) ? std::optional<quint8>(v) : std::nullopt;
        }
    }

    // Hardware Ear Detection Config (0x0A)
    namespace EarDetectionConfig
    {
        using Type = BasicControlCommand<0x0A>;
        static const QByteArray ENABLED = Type::ENABLED;
        static const QByteArray DISABLED = Type::DISABLED;
        static const QByteArray HEADER = Type::HEADER;
        inline std::optional<bool> parseState(const QByteArray &data) { return Type::parseState(data); }
    }

    // Press Speed / Double-Click Interval (0x17: 0=Default, 1=Slower, 2=Slowest)
    namespace DoubleClickInterval
    {
        static const QByteArray HEADER = ControlCommand::HEADER + static_cast<char>(0x17);
        inline QByteArray getPacket(quint8 interval) { return ControlCommand::createCommand(0x17, interval); }
        inline std::optional<quint8> parseValue(const QByteArray &data)
        {
            if (!data.startsWith(HEADER) || data.size() < HEADER.size() + 1)
                return std::nullopt;
            quint8 v = static_cast<quint8>(data.at(HEADER.size()));
            return (v <= 2) ? std::optional<quint8>(v) : std::nullopt;
        }
    }

    // Press & Hold Duration / Click-Hold Interval (0x18: 0=Default, 1=Slower, 2=Slowest)
    namespace ClickHoldInterval
    {
        static const QByteArray HEADER = ControlCommand::HEADER + static_cast<char>(0x18);
        inline QByteArray getPacket(quint8 interval) { return ControlCommand::createCommand(0x18, interval); }
        inline std::optional<quint8> parseValue(const QByteArray &data)
        {
            if (!data.startsWith(HEADER) || data.size() < HEADER.size() + 1)
                return std::nullopt;
            quint8 v = static_cast<quint8>(data.at(HEADER.size()));
            return (v <= 2) ? std::optional<quint8>(v) : std::nullopt;
        }
    }

    // Listening Mode Cycle Bitmask (0x1A: Off=0x01, ANC=0x02, Transparency=0x04, Adaptive=0x08)
    namespace ListeningModeConfigs
    {
        static const QByteArray HEADER = ControlCommand::HEADER + static_cast<char>(0x1A);
        inline QByteArray getPacket(quint8 bitmask) { return ControlCommand::createCommand(0x1A, bitmask); }
        inline std::optional<quint8> parseBitmask(const QByteArray &data)
        {
            if (!data.startsWith(HEADER) || data.size() < HEADER.size() + 1)
                return std::nullopt;
            return static_cast<quint8>(data.at(HEADER.size()));
        }
    }

    // Tone / Chime Volume (0x1F: [0..100, 0x50])
    namespace ChimeVolume
    {
        static const QByteArray HEADER = ControlCommand::HEADER + static_cast<char>(0x1F);
        inline QByteArray getPacket(quint8 volume) { return ControlCommand::createCommand(0x1F, qBound<quint8>(0, volume, 100), 0x50); }
        inline std::optional<quint8> parseVolume(const QByteArray &data)
        {
            if (!data.startsWith(HEADER) || data.size() < HEADER.size() + 1)
                return std::nullopt;
            quint8 v = static_cast<quint8>(data.at(HEADER.size()));
            return (v <= 100) ? std::optional<quint8>(v) : std::nullopt;
        }
    }

    // Automatic Connection Hardware Config (0x20)
    namespace AutomaticConnectionConfig
    {
        using Type = BasicControlCommand<0x20>;
        static const QByteArray ENABLED = Type::ENABLED;
        static const QByteArray DISABLED = Type::DISABLED;
        static const QByteArray HEADER = Type::HEADER;
        inline std::optional<bool> parseState(const QByteArray &data) { return Type::parseState(data); }
    }

    // Call Management Config (0x24: [0x00, 0x02] = flipped (press twice mute / once hang up), [0x00, 0x03] = default)
    namespace CallManagement
    {
        static const QByteArray HEADER = ControlCommand::HEADER + static_cast<char>(0x24);
        static const QByteArray DEFAULT_ORDER = ControlCommand::createCommand(0x24, 0x00, 0x03);
        static const QByteArray FLIPPED_ORDER = ControlCommand::createCommand(0x24, 0x00, 0x02);
        inline QByteArray getPacket(bool flipped) { return flipped ? FLIPPED_ORDER : DEFAULT_ORDER; }
        inline std::optional<bool> parseFlipped(const QByteArray &data)
        {
            if (!data.startsWith(HEADER) || data.size() < HEADER.size() + 2)
                return std::nullopt;
            quint8 b2 = static_cast<quint8>(data.at(HEADER.size() + 1));
            if (b2 == 0x02) return true;
            if (b2 == 0x03) return false;
            return std::nullopt;
        }
    }

    // In-Case Charging Sounds / Tone (0x31)
    namespace InCaseTone
    {
        using Type = BasicControlCommand<0x31>;
        static const QByteArray ENABLED = Type::ENABLED;
        static const QByteArray DISABLED = Type::DISABLED;
        static const QByteArray HEADER = Type::HEADER;
        inline std::optional<bool> parseState(const QByteArray &data) { return Type::parseState(data); }
    }

    // Sleep Detection / Pause When Falling Asleep (0x35)
    namespace SleepDetection
    {
        using Type = BasicControlCommand<0x35>;
        static const QByteArray ENABLED = Type::ENABLED;
        static const QByteArray DISABLED = Type::DISABLED;
        static const QByteArray HEADER = Type::HEADER;
        inline std::optional<bool> parseState(const QByteArray &data) { return Type::parseState(data); }
    }

    // Loud Sound Reduction / Workspace Use PPE Toggle (0x37)
    namespace PpeToggle
    {
        using Type = BasicControlCommand<0x37>;
        static const QByteArray ENABLED = Type::ENABLED;
        static const QByteArray DISABLED = Type::DISABLED;
        static const QByteArray HEADER = Type::HEADER;
        inline std::optional<bool> parseState(const QByteArray &data) { return Type::parseState(data); }
    }

    // Personal Protective Equipment / Loud Sound Cap Level (0x38: dB SPL, e.g. 75..100, default 82 = 0x52)
    namespace PpeCapLevel
    {
        static const QByteArray HEADER = ControlCommand::HEADER + static_cast<char>(0x38);
        inline QByteArray getPacket(quint8 dbLevel)
        {
            return ControlCommand::createCommand(0x38, qBound<quint8>(75, dbLevel, 100));
        }
        inline std::optional<quint8> parseLevel(const QByteArray &data)
        {
            if (!data.startsWith(HEADER) || data.size() < HEADER.size() + 1)
                return std::nullopt;
            quint8 v = static_cast<quint8>(data.at(HEADER.size()));
            return (v >= 50 && v <= 120) ? std::optional<quint8>(v) : std::nullopt;
        }
    }

    // RTBuddy (Opcode 0x17) SensorDataWX (descriptor 0x00100000) SPL0 (service 17) Sound Pressure Telemetry
    namespace SoundPressure
    {
        static const QByteArray RTBUDDY_HEADER = QByteArray::fromHex("040004001700");
        static constexpr quint32 DESCRIPTOR_SENSOR_DATA_WX = 0x00100000u;
        static constexpr quint32 SENSOR_SERVICE_SPL0 = 17u;

        struct SplTelemetry
        {
            quint32 seq = 0;
            QByteArray rawPayload;
            std::optional<double> dbSpl;
        };

        inline void appendVarint(QByteArray &out, quint64 value)
        {
            while (value >= 0x80)
            {
                out.append(static_cast<char>((value & 0x7F) | 0x80));
                value >>= 7;
            }
            out.append(static_cast<char>(value & 0x7F));
        }

        inline bool readVarint(const QByteArray &buf, int &pos, quint64 &value)
        {
            value = 0;
            int shift = 0;
            while (pos < buf.size() && shift < 64)
            {
                quint8 b = static_cast<quint8>(buf.at(pos++));
                value |= static_cast<quint64>(b & 0x7F) << shift;
                if ((b & 0x80) == 0)
                    return true;
                shift += 7;
            }
            return false;
        }

        inline QByteArray createSplSubscriptionPacket(quint32 seq, quint32 intervalMicros = 500000u)
        {
            // Configuration: [enable(0x01 or 0x00), intervalMicros uint32 LE]
            QByteArray config;
            config.append(static_cast<char>(intervalMicros > 0 ? 0x01 : 0x00));
            config.append(static_cast<char>(intervalMicros & 0xFF));
            config.append(static_cast<char>((intervalMicros >> 8) & 0xFF));
            config.append(static_cast<char>((intervalMicros >> 16) & 0xFF));
            config.append(static_cast<char>((intervalMicros >> 24) & 0xFF));

            // Inner protobuf: SensorServiceSetting { service=17(SPL0), setting=2, configuration=config }
            QByteArray settingProto;
            settingProto.append(static_cast<char>(0x08)); // field 1, varint
            appendVarint(settingProto, SENSOR_SERVICE_SPL0);
            settingProto.append(static_cast<char>(0x10)); // field 2, varint
            appendVarint(settingProto, 2);
            settingProto.append(static_cast<char>(0x1A)); // field 3, length-delimited
            appendVarint(settingProto, static_cast<quint64>(config.size()));
            settingProto.append(config);

            // Outer protobuf: SensorDataWX { seq=seq, service_settings=settingProto }
            QByteArray wxProto;
            if (seq > 0)
            {
                wxProto.append(static_cast<char>(0x08)); // field 1, varint
                appendVarint(wxProto, seq);
            }
            wxProto.append(static_cast<char>(0x42)); // field 8, length-delimited
            appendVarint(wxProto, static_cast<quint64>(settingProto.size()));
            wxProto.append(settingProto);

            // RTBuddy frame: header(6) + descriptor(4 LE) + length(2 LE) + wxProto
            QByteArray packet;
            packet.reserve(RTBUDDY_HEADER.size() + 6 + wxProto.size());
            packet.append(RTBUDDY_HEADER);
            packet.append(static_cast<char>(DESCRIPTOR_SENSOR_DATA_WX & 0xFF));
            packet.append(static_cast<char>((DESCRIPTOR_SENSOR_DATA_WX >> 8) & 0xFF));
            packet.append(static_cast<char>((DESCRIPTOR_SENSOR_DATA_WX >> 16) & 0xFF));
            packet.append(static_cast<char>((DESCRIPTOR_SENSOR_DATA_WX >> 24) & 0xFF));
            const quint16 len = static_cast<quint16>(wxProto.size());
            packet.append(static_cast<char>(len & 0xFF));
            packet.append(static_cast<char>((len >> 8) & 0xFF));
            packet.append(wxProto);
            return packet;
        }

        inline std::optional<SplTelemetry> parseSplTelemetry(const QByteArray &data)
        {
            if (!data.startsWith(RTBUDDY_HEADER) || data.size() < 12)
                return std::nullopt;

            const quint32 descriptor =
                static_cast<quint32>(static_cast<quint8>(data.at(6))) |
                (static_cast<quint32>(static_cast<quint8>(data.at(7))) << 8) |
                (static_cast<quint32>(static_cast<quint8>(data.at(8))) << 16) |
                (static_cast<quint32>(static_cast<quint8>(data.at(9))) << 24);
            if (descriptor != DESCRIPTOR_SENSOR_DATA_WX)
                return std::nullopt;

            const quint16 payloadLen =
                static_cast<quint16>(static_cast<quint8>(data.at(10))) |
                (static_cast<quint16>(static_cast<quint8>(data.at(11))) << 8);
            if (data.size() < 12 + payloadLen)
                return std::nullopt;

            const QByteArray wx = data.mid(12, payloadLen);
            quint32 seq = 0;
            QByteArray commandBytes;

            int pos = 0;
            while (pos < wx.size())
            {
                quint64 tag = 0;
                if (!readVarint(wx, pos, tag))
                    break;
                const quint32 fieldNum = static_cast<quint32>(tag >> 3);
                const quint32 wireType = static_cast<quint32>(tag & 0x07);
                if (wireType == 0)
                {
                    quint64 val = 0;
                    if (!readVarint(wx, pos, val))
                        break;
                    if (fieldNum == 1)
                        seq = static_cast<quint32>(val);
                }
                else if (wireType == 2)
                {
                    quint64 len = 0;
                    if (!readVarint(wx, pos, len) || pos + static_cast<int>(len) > wx.size())
                        break;
                    if (fieldNum == 7)
                        commandBytes = wx.mid(pos, static_cast<int>(len));
                    pos += static_cast<int>(len);
                }
                else if (wireType == 5)
                {
                    pos += 4;
                }
                else if (wireType == 1)
                {
                    pos += 8;
                }
                else
                {
                    break;
                }
            }

            if (commandBytes.isEmpty())
                return std::nullopt;

            // Parse SensorCommand { service = field 1, payload = field 3 }
            quint32 service = 0;
            QByteArray sensorPayload;
            int cpos = 0;
            while (cpos < commandBytes.size())
            {
                quint64 tag = 0;
                if (!readVarint(commandBytes, cpos, tag))
                    break;
                const quint32 fieldNum = static_cast<quint32>(tag >> 3);
                const quint32 wireType = static_cast<quint32>(tag & 0x07);
                if (wireType == 0)
                {
                    quint64 val = 0;
                    if (!readVarint(commandBytes, cpos, val))
                        break;
                    if (fieldNum == 1)
                        service = static_cast<quint32>(val);
                }
                else if (wireType == 2)
                {
                    quint64 len = 0;
                    if (!readVarint(commandBytes, cpos, len) || cpos + static_cast<int>(len) > commandBytes.size())
                        break;
                    if (fieldNum == 3)
                        sensorPayload = commandBytes.mid(cpos, static_cast<int>(len));
                    cpos += static_cast<int>(len);
                }
                else if (wireType == 5)
                {
                    cpos += 4;
                }
                else if (wireType == 1)
                {
                    cpos += 8;
                }
                else
                {
                    break;
                }
            }

            if (service != SENSOR_SERVICE_SPL0 || sensorPayload.isEmpty())
                return std::nullopt;

            SplTelemetry out;
            out.seq = seq;
            out.rawPayload = sensorPayload;

            // Decode dB SPL if payload carries a 4-byte LE IEEE-754 float or direct byte level
            if (sensorPayload.size() >= 4)
            {
                float f = 0.0f;
                memcpy(&f, sensorPayload.constData(), sizeof(float));
                if (f >= 20.0f && f <= 130.0f)
                {
                    out.dbSpl = static_cast<double>(f);
                }
            }
            if (!out.dbSpl.has_value() && sensorPayload.size() >= 2)
            {
                quint8 b = static_cast<quint8>(sensorPayload.at(1));
                if (b >= 20 && b <= 125)
                    out.dbSpl = static_cast<double>(b);
            }
            else if (!out.dbSpl.has_value() && sensorPayload.size() == 1)
            {
                quint8 b = static_cast<quint8>(sensorPayload.at(0));
                if (b >= 20 && b <= 125)
                    out.dbSpl = static_cast<double>(b);
            }

            return out;
        }
    }

    // Stem Raw Gesture Config (0x39: single=0x01, double=0x02, triple=0x04, long=0x08)
    namespace StemConfig
    {
        static const QByteArray HEADER = ControlCommand::HEADER + static_cast<char>(0x39);
        inline QByteArray getPacket(quint8 bitmask) { return ControlCommand::createCommand(0x39, bitmask); }
        inline std::optional<quint8> parseBitmask(const QByteArray &data)
        {
            if (!data.startsWith(HEADER) || data.size() < HEADER.size() + 1)
                return std::nullopt;
            return static_cast<quint8>(data.at(HEADER.size()));
        }
    }

    // Dynamic End of Charge / Optimized Charge Limit (0x3B)
    namespace DynamicEndOfCharge
    {
        using Type = BasicControlCommand<0x3B>;
        static const QByteArray ENABLED = Type::ENABLED;
        static const QByteArray DISABLED = Type::DISABLED;
        static const QByteArray HEADER = Type::HEADER;
        inline std::optional<bool> parseState(const QByteArray &data) { return Type::parseState(data); }
    }

    // Incoming Stem Press Notification (Opcode 0x19)
    namespace StemPress
    {
        static const QByteArray HEADER = QByteArray::fromHex("040004001900");

        enum class PressType : quint8
        {
            SinglePress = 0x05,
            DoublePress = 0x06,
            TriplePress = 0x07,
            LongPress = 0x08
        };

        enum class Bud : quint8
        {
            Left = 0x01,
            Right = 0x02
        };

        struct Event
        {
            PressType pressType;
            Bud bud;
        };

        inline std::optional<Event> parsePacket(const QByteArray &data)
        {
            if (!data.startsWith(HEADER) || data.size() < 8)
                return std::nullopt;
            quint8 pressByte = static_cast<quint8>(data.at(6));
            quint8 budByte = static_cast<quint8>(data.at(7));
            if (pressByte < 0x05 || pressByte > 0x08)
                return std::nullopt;
            if (budByte != 0x01 && budByte != 0x02)
                return std::nullopt;
            return Event{static_cast<PressType>(pressByte), static_cast<Bud>(budByte)};
        }
    }

    // Connection Packets
    namespace Connection
    {
        static const QByteArray HANDSHAKE = QByteArray::fromHex("00000400010002000000000000000000");
        static const QByteArray SET_SPECIFIC_FEATURES = QByteArray::fromHex("040004004d00ff00000000000000");
        static const QByteArray REQUEST_NOTIFICATIONS = QByteArray::fromHex("040004000f00ffffffff");
        static const QByteArray HOST_CAPABILITIES = QByteArray::fromHex("04000400290000ffffffffffffff");
        static const QByteArray AIRPODS_DISCONNECTED = QByteArray::fromHex("00010000");
    }

    // Connection Ownership (Control Command 0x06)
    namespace OwnsConnection
    {
        static const QByteArray HEADER = ControlCommand::HEADER + static_cast<char>(0x06);
        static const QByteArray OWN = ControlCommand::createCommand(0x06, 0x01);
        static const QByteArray RELEASE = ControlCommand::createCommand(0x06, 0x00);

        inline std::optional<bool> parseState(const QByteArray &data)
        {
            if (!data.startsWith(HEADER) || data.size() < HEADER.size() + 1)
                return std::nullopt;
            return static_cast<quint8>(data.at(HEADER.size())) != 0x00;
        }
    }

    // Apple Multi-Device / Smart Routing (TiPi) Packets
    namespace SmartRouting
    {
        static const QByteArray CONNECTED_DEVICES_HEADER = QByteArray::fromHex("040004002e00");
        static const QByteArray AUDIO_SOURCE_HEADER = QByteArray::fromHex("040004000e00");
        static const QByteArray RELAY_HEADER = QByteArray::fromHex("040004001000");
        static const QByteArray RESPONSE_HEADER = QByteArray::fromHex("040004001100");

        enum class AudioSourceType : quint8
        {
            None = 0x00,
            Call = 0x01,
            Media = 0x02
        };

        struct AudioSource
        {
            QString mac;
            AudioSourceType type = AudioSourceType::None;
        };

        struct ConnectedDevice
        {
            QString mac;
            quint8 info1 = 0;
            quint8 info2 = 0;
            QString deviceType;
        };

        struct SmartRoutingResponse
        {
            QString senderMac;
            QString detectedDeviceType;
            bool setOwnershipToFalse = false;
            bool reverseBannerTapped = false;
            bool showNearbyUI = false;
        };

        inline bool isValidMac(const QString &mac)
        {
            static const QRegularExpression re(QStringLiteral("^([0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}$"));
            return re.match(mac).hasMatch();
        }

        inline QString normalizeMac(const QString &mac)
        {
            return mac.trimmed().toUpper();
        }

        inline QByteArray macToReversedBytes(const QString &mac)
        {
            QString normalized = normalizeMac(mac);
            if (!isValidMac(normalized))
                return QByteArray();

            const QStringList parts = normalized.split(':');
            QByteArray bytes;
            bytes.reserve(6);
            for (int i = 5; i >= 0; --i)
            {
                bool ok = false;
                quint8 byteVal = static_cast<quint8>(parts.at(i).toUInt(&ok, 16));
                if (!ok)
                    return QByteArray();
                bytes.append(static_cast<char>(byteVal));
            }
            return bytes;
        }

        inline QString bytesToMac(const QByteArray &data, int offset, bool reversed)
        {
            if (offset < 0 || offset + 6 > data.size())
                return QString();

            QStringList parts;
            parts.reserve(6);
            for (int i = 0; i < 6; ++i)
            {
                int idx = reversed ? (offset + 5 - i) : (offset + i);
                parts.append(QStringLiteral("%1").arg(static_cast<quint8>(data.at(idx)), 2, 16, QChar('0')).toUpper());
            }
            return parts.join(':');
        }

        inline void appendOpackString(QByteArray &buf, const QByteArray &str)
        {
            const int len = str.size();
            if (len <= 32)
            {
                buf.append(static_cast<char>(0x40 + len));
            }
            else if (len <= 0xFF)
            {
                buf.append(static_cast<char>(0x61));
                buf.append(static_cast<char>(len));
            }
            else
            {
                buf.append(static_cast<char>(0x62));
                buf.append(static_cast<char>(len & 0xFF));
                buf.append(static_cast<char>((len >> 8) & 0xFF));
            }
            buf.append(str);
        }

        inline QByteArray buildRelayPacket(const QString &targetMac, const QByteArray &opackPayload)
        {
            const QByteArray targetBytes = macToReversedBytes(targetMac);
            if (targetBytes.size() != 6 || opackPayload.isEmpty())
                return QByteArray();

            const quint16 payloadLen = static_cast<quint16>(opackPayload.size());
            QByteArray packet;
            packet.reserve(RELAY_HEADER.size() + 6 + 2 + opackPayload.size());
            packet.append(RELAY_HEADER);
            packet.append(targetBytes);
            packet.append(static_cast<char>(payloadLen & 0xFF));
            packet.append(static_cast<char>((payloadLen >> 8) & 0xFF));
            packet.append(opackPayload);
            return packet;
        }

        inline QByteArray createMediaInformationNewDevicePacket(
            const QString &selfMac,
            const QString &targetMac,
            const QString &deviceLabel = QStringLiteral("Mac"))
        {
            const QString normSelf = normalizeMac(selfMac);
            if (!isValidMac(normSelf) || !isValidMac(normalizeMac(targetMac)))
                return QByteArray();

            QByteArray payload;
            payload.append(static_cast<char>(0x01));
            payload.append(static_cast<char>(0xE5));
            appendOpackString(payload, "playingApp");
            appendOpackString(payload, "NA");
            appendOpackString(payload, "hostStreamingState");
            appendOpackString(payload, "NO");
            appendOpackString(payload, "btAddress");
            appendOpackString(payload, normSelf.toUtf8());
            appendOpackString(payload, "btName");
            appendOpackString(payload, deviceLabel.toUtf8());
            appendOpackString(payload, "otherDeviceAudioCategory");
            payload.append(static_cast<char>(0x30));
            payload.append(static_cast<char>(0x64));

            return buildRelayPacket(targetMac, payload);
        }

        inline QByteArray createAddTiPiDevicePacket(
            const QString &selfMac,
            const QString &targetMac,
            const QString &deviceLabel = QStringLiteral("Mac"))
        {
            const QString normSelf = normalizeMac(selfMac);
            if (!isValidMac(normSelf) || !isValidMac(normalizeMac(targetMac)))
                return QByteArray();

            QByteArray payload;
            payload.append(static_cast<char>(0x01));
            payload.append(static_cast<char>(0xE5));
            appendOpackString(payload, "idleTime");
            payload.append(static_cast<char>(0x08)); // OPACK int 0
            appendOpackString(payload, "newTipi");
            payload.append(static_cast<char>(0x01)); // OPACK bool true
            appendOpackString(payload, "btAddress");
            appendOpackString(payload, normSelf.toUtf8());
            appendOpackString(payload, "btName");
            appendOpackString(payload, deviceLabel.toUtf8());
            appendOpackString(payload, "nearbyAudioScore");
            payload.append(static_cast<char>(0x0E)); // OPACK int 6

            return buildRelayPacket(targetMac, payload);
        }

        inline QByteArray createMediaInformationPacket(
            const QString &selfMac,
            const QString &targetMac,
            bool streamingState,
            const QString &deviceLabel = QStringLiteral("Mac"))
        {
            const QString normSelf = normalizeMac(selfMac);
            if (!isValidMac(normSelf) || !isValidMac(normalizeMac(targetMac)))
                return QByteArray();

            QByteArray payload;
            payload.append(static_cast<char>(0x01));
            payload.append(static_cast<char>(0xE5));
            appendOpackString(payload, "PlayingApp");
            appendOpackString(payload, "com.google.ios.youtube");
            appendOpackString(payload, "HostStreamingState");
            appendOpackString(payload, streamingState ? "YES" : "NO");
            appendOpackString(payload, "btAddress");
            appendOpackString(payload, normSelf.toUtf8());
            appendOpackString(payload, "btName");
            appendOpackString(payload, deviceLabel.toUtf8());
            appendOpackString(payload, "otherDeviceAudioCategory");
            payload.append(static_cast<char>(0x31));
            payload.append(static_cast<char>(0x2D));
            payload.append(static_cast<char>(0x01));

            return buildRelayPacket(targetMac, payload);
        }

        inline QByteArray createSmartRoutingShowUIPacket(const QString &targetMac)
        {
            if (!isValidMac(normalizeMac(targetMac)))
                return QByteArray();

            QByteArray payload;
            payload.append(static_cast<char>(0x01));
            payload.append(static_cast<char>(0xE6));
            appendOpackString(payload, "SmartRoutingKeyShowNearbyUI");
            payload.append(static_cast<char>(0x01));
            appendOpackString(payload, "localscore");
            payload.append(static_cast<char>(0x31));
            payload.append(static_cast<char>(0x2D));
            payload.append(static_cast<char>(0x01));
            appendOpackString(payload, "reason");
            appendOpackString(payload, "hijackv2");
            appendOpackString(payload, "audioRoutingScore");
            payload.append(static_cast<char>(0xA2));
            appendOpackString(payload, "audioRoutingSetOwnershipToFalse");
            payload.append(static_cast<char>(0x01));
            appendOpackString(payload, "remotescore");
            payload.append(static_cast<char>(0xA2));

            return buildRelayPacket(targetMac, payload);
        }

        inline QByteArray createHijackRequestPacket(const QString &targetMac)
        {
            if (!isValidMac(normalizeMac(targetMac)))
                return QByteArray();

            QByteArray payload;
            payload.append(static_cast<char>(0x01));
            payload.append(static_cast<char>(0xE5));
            appendOpackString(payload, "localscore");
            payload.append(static_cast<char>(0x30));
            payload.append(static_cast<char>(0x64));
            appendOpackString(payload, "reason");
            appendOpackString(payload, "Hijackv2");
            appendOpackString(payload, "audioRoutingScore");
            payload.append(static_cast<char>(0x31));
            payload.append(static_cast<char>(0x2D));
            payload.append(static_cast<char>(0x01));
            appendOpackString(payload, "audioRoutingSetOwnershipToFalse");
            payload.append(static_cast<char>(0x01));
            appendOpackString(payload, "remotescore");
            payload.append(static_cast<char>(0xA5));

            return buildRelayPacket(targetMac, payload);
        }

        inline QByteArray createHijackReversedPacket(const QString &targetMac)
        {
            if (!isValidMac(normalizeMac(targetMac)))
                return QByteArray();

            QByteArray payload;
            payload.append(static_cast<char>(0x01));
            payload.append(static_cast<char>(0xE3));
            appendOpackString(payload, "audioRoutingSetOwnershipToFalse");
            payload.append(static_cast<char>(0x01));
            appendOpackString(payload, "audioRoutingShowReverseUI");
            payload.append(static_cast<char>(0x01));
            appendOpackString(payload, "reason");
            appendOpackString(payload, "ReverseBannerTapped");

            return buildRelayPacket(targetMac, payload);
        }

        inline std::optional<QList<ConnectedDevice>> parseConnectedDevices(const QByteArray &data)
        {
            if (!data.startsWith(CONNECTED_DEVICES_HEADER) || data.size() < 9)
                return std::nullopt;

            const int deviceCount = static_cast<quint8>(data.at(8));
            QList<ConnectedDevice> devices;
            devices.reserve(deviceCount);

            int offset = 9;
            for (int i = 0; i < deviceCount; ++i)
            {
                if (offset + 8 > data.size())
                    break;

                ConnectedDevice dev;
                dev.mac = bytesToMac(data, offset, false);
                dev.info1 = static_cast<quint8>(data.at(offset + 6));
                dev.info2 = static_cast<quint8>(data.at(offset + 7));
                devices.append(dev);
                offset += 8;
            }
            return devices;
        }

        inline std::optional<AudioSource> parseAudioSource(const QByteArray &data)
        {
            if (!data.startsWith(AUDIO_SOURCE_HEADER) || data.size() < 13)
                return std::nullopt;

            const quint8 typeByte = static_cast<quint8>(data.at(12));
            AudioSourceType type = AudioSourceType::None;
            if (typeByte == 0x00)
                type = AudioSourceType::None;
            else if (typeByte == 0x01)
                type = AudioSourceType::Call;
            else if (typeByte == 0x02)
                type = AudioSourceType::Media;
            else
                return std::nullopt;

            AudioSource source;
            source.mac = bytesToMac(data, 6, true);
            source.type = type;
            return source;
        }

        inline QString extractOpackBtName(const QByteArray &data)
        {
            const QByteArray marker("btName");
            const int idx = data.indexOf(marker);
            if (idx < 0)
                return QString();

            const int tagPos = idx + marker.size();
            if (tagPos >= data.size())
                return QString();

            const quint8 tag = static_cast<quint8>(data.at(tagPos));
            int strLen = -1;
            int strPos = -1;
            if (tag >= 0x40 && tag <= 0x60)
            {
                strLen = tag - 0x40;
                strPos = tagPos + 1;
            }
            else if (tag == 0x61 && tagPos + 1 < data.size())
            {
                strLen = static_cast<quint8>(data.at(tagPos + 1));
                strPos = tagPos + 2;
            }

            if (strLen > 0 && strPos >= 0 && strPos + strLen <= data.size())
            {
                return QString::fromUtf8(data.mid(strPos, strLen)).trimmed();
            }
            return QString();
        }

        inline std::optional<SmartRoutingResponse> parseSmartRoutingResponse(const QByteArray &data)
        {
            if (!data.startsWith(RESPONSE_HEADER) || data.size() < 14)
                return std::nullopt;

            SmartRoutingResponse resp;
            resp.senderMac = bytesToMac(data, 6, true);

            const QByteArray payloadBytes = data.mid(12);
            const QString payloadText = QString::fromLatin1(payloadBytes);

            resp.detectedDeviceType = extractOpackBtName(payloadBytes);
            if (resp.detectedDeviceType.isEmpty())
            {
                if (payloadText.contains(QStringLiteral("iPhone")))
                    resp.detectedDeviceType = QStringLiteral("iPhone");
                else if (payloadText.contains(QStringLiteral("iPad")))
                    resp.detectedDeviceType = QStringLiteral("iPad");
                else if (payloadText.contains(QStringLiteral("Mac")))
                    resp.detectedDeviceType = QStringLiteral("Mac");
                else if (payloadText.contains(QStringLiteral("Watch")))
                    resp.detectedDeviceType = QStringLiteral("Apple Watch");
                else if (payloadText.contains(QStringLiteral("Linux")))
                    resp.detectedDeviceType = QStringLiteral("Linux");
                else if (payloadText.contains(QStringLiteral("Android")))
                    resp.detectedDeviceType = QStringLiteral("Android");
            }

            resp.setOwnershipToFalse = payloadText.contains(QStringLiteral("SetOwnershipToFalse"));
            resp.reverseBannerTapped = payloadText.contains(QStringLiteral("ReverseBannerTapped"));
            resp.showNearbyUI = payloadText.contains(QStringLiteral("ShowNearbyUI"));
            return resp;
        }
    }

    // Phone Communication Packets
    namespace Phone
    {
        static const QByteArray NOTIFICATION = QByteArray::fromHex("00040001");
        static const QByteArray CONNECTED = QByteArray::fromHex("00010001");
        static const QByteArray DISCONNECTED = QByteArray::fromHex("00010000");
        static const QByteArray STATUS_REQUEST = QByteArray::fromHex("00020003");
        static const QByteArray DISCONNECT_REQUEST = QByteArray::fromHex("00020000");
    }

    // Adaptive Noise Packets
    namespace AdaptiveNoise
    {
        const QByteArray HEADER = QByteArray::fromHex("0400040009002E");

        inline QByteArray getPacket(int level)
        {
            return HEADER + static_cast<char>(level) + QByteArray::fromHex("000000");
        }

        inline std::optional<int> parseLevel(const QByteArray &data)
        {
            if (!data.startsWith(HEADER) || data.size() < HEADER.size() + 1)
                return std::nullopt;
            int level = static_cast<quint8>(data.at(HEADER.size()));
            return (level <= 100) ? std::optional<int>(level) : std::nullopt;
        }
    }

    namespace Rename
    {
        static QByteArray getPacket(const QString &newName)
        {
            QByteArray nameBytes = newName.toUtf8();                   // Convert name to UTF-8
            quint8 size = static_cast<char>(nameBytes.size());         // Name length (1 byte)
            QByteArray packet = QByteArray::fromHex("040004001A0001"); // Header
            packet.append(size);                                       // Append size byte
            packet.append('\0');                                       // Append null byte
            packet.append(nameBytes);                                  // Append name bytes
            return packet;
        }
    }

    namespace MagicPairing {
        static const QByteArray REQUEST_MAGIC_CLOUD_KEYS = QByteArray::fromHex("0400040030000500");
        static const QByteArray MAGIC_CLOUD_KEYS_HEADER = QByteArray::fromHex("04000400310002");

        struct MagicCloudKeys {
            QByteArray magicAccIRK;      // 16 bytes
            QByteArray magicAccEncKey;    // 16 bytes
        };

        inline MagicCloudKeys parseMagicCloudKeysPacket(const QByteArray &data)
        {
            MagicCloudKeys keys;

            if (data.size() < 47 || !data.startsWith(MAGIC_CLOUD_KEYS_HEADER))
            {
                return keys;
            }

            int index = MAGIC_CLOUD_KEYS_HEADER.size();

            // First TLV block (MagicAccIRK)
            if (static_cast<quint8>(data.at(index)) != 0x01)
                return keys;
            index += 1;

            quint16 len1 = (static_cast<quint8>(data.at(index)) << 8) | static_cast<quint8>(data.at(index + 1));
            if (len1 != 16)
                return keys;
            index += 3; // Skip length (2 bytes) and reserved byte (1 byte)

            keys.magicAccIRK = data.mid(index, 16);
            index += 16;

            // Second TLV block (MagicAccEncKey)
            if (static_cast<quint8>(data.at(index)) != 0x04)
                return keys;
            index += 1;

            quint16 len2 = (static_cast<quint8>(data.at(index)) << 8) | static_cast<quint8>(data.at(index + 1));
            if (len2 != 16)
                return keys;
            index += 3; // Skip length (2 bytes) and reserved byte (1 byte)

            keys.magicAccEncKey = data.mid(index, 16);

            return keys;
        }
    }

    // Parsing Headers
    namespace Parse
    {
        static const QByteArray DATA_HEADER = QByteArray::fromHex("04000400");
        static const QByteArray EAR_DETECTION = QByteArray::fromHex("040004000600");
        static const QByteArray BATTERY_STATUS = QByteArray::fromHex("040004000400");
        static const QByteArray METADATA = QByteArray::fromHex("040004001d");
        static const QByteArray HANDSHAKE_ACK = QByteArray::fromHex("01000400");
        static const QByteArray FEATURES_ACK = QByteArray::fromHex("040004002b00"); // Note: Only tested with airpods pro 2

        // Splits concatenated AACP packets returned from a single QBluetoothSocket::readAll()
        inline QList<QByteArray> splitAacpPackets(const QByteArray &data)
        {
            QList<QByteArray> packets;
            if (data.isEmpty())
                return packets;

            QList<int> boundaries;
            int pos = 0;
            while (pos + 4 <= data.size())
            {
                const bool isDataHdr = (data.at(pos) == 0x04 && data.at(pos + 1) == 0x00 &&
                                        data.at(pos + 2) == 0x04 && data.at(pos + 3) == 0x00);
                const bool isAckHdr = (data.at(pos) == 0x01 && data.at(pos + 1) == 0x00 &&
                                       data.at(pos + 2) == 0x04 && data.at(pos + 3) == 0x00);
                if (isDataHdr || isAckHdr)
                {
                    boundaries.append(pos);
                    pos += 4;
                }
                else
                {
                    ++pos;
                }
            }

            if (boundaries.size() <= 1)
            {
                packets.append(data);
                return packets;
            }

            if (boundaries.first() > 0)
            {
                packets.append(data.left(boundaries.first()));
            }
            for (int i = 0; i < boundaries.size(); ++i)
            {
                const int start = boundaries.at(i);
                const int end = (i + 1 < boundaries.size()) ? boundaries.at(i + 1) : data.size();
                packets.append(data.mid(start, end - start));
            }
            return packets;
        }
    }
}

#endif // AIRPODS_PACKETS_H
