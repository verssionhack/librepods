#ifndef AACPSOCKET_H
#define AACPSOCKET_H

#include <QBluetoothAddress>
#include <QBluetoothSocket>
#include <QByteArray>
#include <QObject>
#include <QSocketNotifier>
#include <QTimer>
#include <cstdint>

class AacpSocket : public QObject
{
    Q_OBJECT
public:
    static constexpr quint16 kAacpPsm = 0x1001;
    static constexpr int kDefaultConnectTimeoutMs = 5000;

    explicit AacpSocket(QObject *parent = nullptr);
    ~AacpSocket() override;

    void connectToDevice(const QBluetoothAddress &address, int timeoutMs = kDefaultConnectTimeoutMs);
    void close();
    void abort();

    bool writePacket(const QByteArray &data);

    bool isConnected() const { return m_state == State::Connected; }
    bool isConnecting() const { return m_state == State::Connecting; }
    QBluetoothAddress peerAddress() const { return m_peerAddress; }

    // Converts "AA:BB:CC:DD:EE:FF" to BlueZ little-endian bdaddr bytes (FF, EE, DD, CC, BB, AA).
    static bool parseMacToBdaddr(const QString &mac, uint8_t out[6]);

signals:
    void connected();
    void disconnected();
    void packetReceived(const QByteArray &data);
    void errorOccurred(const QString &reason);

private slots:
    void onRawWriteReady();
    void onRawReadReady();
    void onConnectTimeout();

private:
    enum class State {
        Disconnected,
        Connecting,
        Connected
    };

    void cleanupRawSocket();
    void cleanupQtSocket();
    void connectViaQtFallback(const QBluetoothAddress &address, int timeoutMs);
    void handleDisconnect(bool emitSignal);
    void failConnection(const QString &reason);

    State m_state = State::Disconnected;
    QBluetoothAddress m_peerAddress;

    int m_rawFd = -1;
    QSocketNotifier *m_readNotifier = nullptr;
    QSocketNotifier *m_writeNotifier = nullptr;

    QBluetoothSocket *m_qtSocket = nullptr;
    QTimer *m_connectTimer = nullptr;
};

#endif // AACPSOCKET_H
