#include "aacpsocket.h"
#include "logger.h"

#include <QBluetoothUuid>
#include <QStringList>
#include <QtEndian>

#include <cerrno>
#include <cstring>
#include <sys/socket.h>
#include <unistd.h>

namespace {

constexpr int kAfBluetooth = 31;
constexpr int kBtProtoL2cap = 0;
constexpr int kSolBluetooth = 274;
constexpr int kBtSecurity = 4;
constexpr uint8_t kBtSecurityMedium = 2;
constexpr uint8_t kBdaddrBrEdr = 0;

struct BtBdAddr {
    uint8_t b[6];
};

struct BtSockAddrL2 {
    sa_family_t l2_family;
    uint16_t l2_psm;
    BtBdAddr l2_bdaddr;
    uint16_t l2_cid;
    uint8_t l2_bdaddr_type;
};

struct BtSecurity {
    uint8_t level;
    uint8_t key_size;
};

} // namespace

AacpSocket::AacpSocket(QObject *parent)
    : QObject(parent)
    , m_connectTimer(new QTimer(this))
{
    m_connectTimer->setSingleShot(true);
    connect(m_connectTimer, &QTimer::timeout, this, &AacpSocket::onConnectTimeout);
}

AacpSocket::~AacpSocket()
{
    abort();
}

bool AacpSocket::parseMacToBdaddr(const QString &mac, uint8_t out[6])
{
    const QStringList parts = mac.trimmed().split(':');
    if (parts.size() != 6)
        return false;

    for (int i = 0; i < 6; ++i)
    {
        bool ok = false;
        const uint val = parts[i].toUInt(&ok, 16);
        if (!ok || val > 0xFF)
            return false;
        out[5 - i] = static_cast<uint8_t>(val);
    }
    return true;
}

void AacpSocket::connectToDevice(const QBluetoothAddress &address, int timeoutMs)
{
    abort();

    m_peerAddress = address;
    const QString macStr = address.toString();

    uint8_t bdaddr[6] = {};
    if (!parseMacToBdaddr(macStr, bdaddr))
    {
        failConnection(QStringLiteral("Invalid Bluetooth address: %1").arg(macStr));
        return;
    }

    int fd = ::socket(kAfBluetooth, SOCK_SEQPACKET | SOCK_NONBLOCK | SOCK_CLOEXEC, kBtProtoL2cap);
    if (fd < 0)
    {
        const int err = errno;
        LOG_WARN("Raw L2CAP socket creation failed (" << std::strerror(err)
                 << "), falling back to Qt BlueZ socket");
        connectViaQtFallback(address, timeoutMs);
        return;
    }

    // Request encrypted L2CAP channel (BT_SECURITY_MEDIUM) on the bonded BR/EDR ACL link.
    BtSecurity sec{};
    sec.level = kBtSecurityMedium;
    sec.key_size = 0;
    if (::setsockopt(fd, kSolBluetooth, kBtSecurity, &sec, sizeof(sec)) < 0)
    {
        LOG_DEBUG("setsockopt(BT_SECURITY_MEDIUM) ignored: " << std::strerror(errno));
    }

    BtSockAddrL2 addr{};
    addr.l2_family = kAfBluetooth;
    addr.l2_psm = qToLittleEndian<quint16>(kAacpPsm);
    std::memcpy(addr.l2_bdaddr.b, bdaddr, 6);
    addr.l2_cid = 0;
    addr.l2_bdaddr_type = kBdaddrBrEdr;

    m_rawFd = fd;
    m_state = State::Connecting;

    const int rc = ::connect(m_rawFd, reinterpret_cast<const sockaddr *>(&addr), sizeof(addr));
    if (rc == 0)
    {
        LOG_INFO("Direct L2CAP PSM 0x1001 connected immediately to " << macStr);
        m_state = State::Connected;
        m_readNotifier = new QSocketNotifier(m_rawFd, QSocketNotifier::Read, this);
        connect(m_readNotifier, &QSocketNotifier::activated, this, &AacpSocket::onRawReadReady);
        emit connected();
        return;
    }

    if (errno == EINPROGRESS)
    {
        LOG_INFO("Direct L2CAP PSM 0x1001 connecting to " << macStr << " (timeout " << timeoutMs << "ms)");
        m_writeNotifier = new QSocketNotifier(m_rawFd, QSocketNotifier::Write, this);
        connect(m_writeNotifier, &QSocketNotifier::activated, this, &AacpSocket::onRawWriteReady);
        m_connectTimer->start(qMax(1000, timeoutMs));
        return;
    }

    const int err = errno;
    cleanupRawSocket();

    if (err == EACCES || err == EPERM || err == EAFNOSUPPORT || err == EPROTONOSUPPORT)
    {
        LOG_WARN("Direct L2CAP connect denied (" << std::strerror(err)
                 << "), falling back to Qt BlueZ socket");
        connectViaQtFallback(address, timeoutMs);
        return;
    }

    failConnection(QStringLiteral("Direct L2CAP connect failed: %1 (errno %2)")
                       .arg(QString::fromLocal8Bit(std::strerror(err)))
                       .arg(err));
}

void AacpSocket::connectViaQtFallback(const QBluetoothAddress &address, int timeoutMs)
{
    cleanupQtSocket();
    m_state = State::Connecting;
    m_qtSocket = new QBluetoothSocket(QBluetoothServiceInfo::L2capProtocol, this);

    connect(m_qtSocket, &QBluetoothSocket::connected, this, [this]() {
        m_connectTimer->stop();
        m_state = State::Connected;
        emit connected();
    });
    connect(m_qtSocket, &QBluetoothSocket::disconnected, this, [this]() {
        handleDisconnect(true);
    });
    connect(m_qtSocket, &QBluetoothSocket::readyRead, this, [this]() {
        if (!m_qtSocket)
            return;
        const QByteArray data = m_qtSocket->readAll();
        if (!data.isEmpty())
            emit packetReceived(data);
    });
    connect(m_qtSocket, QOverload<QBluetoothSocket::SocketError>::of(&QBluetoothSocket::errorOccurred),
            this, [this](QBluetoothSocket::SocketError) {
                const QString errStr = m_qtSocket ? m_qtSocket->errorString() : QStringLiteral("Unknown socket error");
                failConnection(errStr);
            });

    m_connectTimer->start(qMax(1000, timeoutMs));
    m_qtSocket->connectToService(address, QBluetoothUuid(QStringLiteral("74ec2172-0bad-4d01-8f77-997b2be0722a")));
}

void AacpSocket::onRawWriteReady()
{
    if (m_rawFd < 0 || m_state != State::Connecting)
        return;

    m_connectTimer->stop();
    if (m_writeNotifier)
    {
        m_writeNotifier->setEnabled(false);
        m_writeNotifier->deleteLater();
        m_writeNotifier = nullptr;
    }

    int soError = 0;
    socklen_t len = sizeof(soError);
    if (::getsockopt(m_rawFd, SOL_SOCKET, SO_ERROR, &soError, &len) < 0)
    {
        soError = errno;
    }

    if (soError != 0)
    {
        failConnection(QStringLiteral("Direct L2CAP connect error: %1 (errno %2)")
                           .arg(QString::fromLocal8Bit(std::strerror(soError)))
                           .arg(soError));
        return;
    }

    m_state = State::Connected;
    m_readNotifier = new QSocketNotifier(m_rawFd, QSocketNotifier::Read, this);
    connect(m_readNotifier, &QSocketNotifier::activated, this, &AacpSocket::onRawReadReady);
    LOG_INFO("Direct L2CAP PSM 0x1001 connected to " << m_peerAddress.toString());
    emit connected();
}

void AacpSocket::onRawReadReady()
{
    if (m_rawFd < 0)
        return;

    char buf[4096];
    while (m_rawFd >= 0)
    {
        const ssize_t n = ::recv(m_rawFd, buf, sizeof(buf), 0);
        if (n > 0)
        {
            emit packetReceived(QByteArray(buf, static_cast<int>(n)));
        }
        else if (n == 0)
        {
            LOG_INFO("Direct L2CAP socket closed by remote peer");
            handleDisconnect(true);
            return;
        }
        else
        {
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                return;
            if (errno == EINTR)
                continue;
            LOG_WARN("Direct L2CAP recv error: " << std::strerror(errno) << " (errno " << errno << ")");
            handleDisconnect(true);
            return;
        }
    }
}

void AacpSocket::onConnectTimeout()
{
    if (m_state != State::Connecting)
        return;
    failConnection(QStringLiteral("AACP L2CAP connection timed out"));
}

bool AacpSocket::writePacket(const QByteArray &data)
{
    if (m_state != State::Connected)
        return false;

    if (m_rawFd >= 0)
    {
        const ssize_t n = ::send(m_rawFd, data.constData(), static_cast<size_t>(data.size()), MSG_NOSIGNAL);
        if (n < 0)
        {
            const int err = errno;
            LOG_ERROR("Direct L2CAP send error: " << std::strerror(err) << " (errno " << err << ")");
            if (err != EAGAIN && err != EWOULDBLOCK)
            {
                handleDisconnect(true);
            }
            return false;
        }
        return n == data.size();
    }

    if (m_qtSocket && m_qtSocket->isOpen())
    {
        return m_qtSocket->write(data) == data.size();
    }

    return false;
}

void AacpSocket::close()
{
    handleDisconnect(false);
}

void AacpSocket::abort()
{
    handleDisconnect(false);
}

void AacpSocket::cleanupRawSocket()
{
    if (m_readNotifier)
    {
        m_readNotifier->setEnabled(false);
        m_readNotifier->deleteLater();
        m_readNotifier = nullptr;
    }
    if (m_writeNotifier)
    {
        m_writeNotifier->setEnabled(false);
        m_writeNotifier->deleteLater();
        m_writeNotifier = nullptr;
    }
    if (m_rawFd >= 0)
    {
        ::close(m_rawFd);
        m_rawFd = -1;
    }
}

void AacpSocket::cleanupQtSocket()
{
    if (m_qtSocket)
    {
        m_qtSocket->disconnect(this);
        m_qtSocket->abort();
        m_qtSocket->deleteLater();
        m_qtSocket = nullptr;
    }
}

void AacpSocket::handleDisconnect(bool emitSignal)
{
    const bool wasConnected = (m_state == State::Connected);
    m_connectTimer->stop();
    m_state = State::Disconnected;
    cleanupRawSocket();
    cleanupQtSocket();

    if (emitSignal && wasConnected)
    {
        emit disconnected();
    }
}

void AacpSocket::failConnection(const QString &reason)
{
    m_connectTimer->stop();
    m_state = State::Disconnected;
    cleanupRawSocket();
    cleanupQtSocket();
    emit errorOccurred(reason);
}
