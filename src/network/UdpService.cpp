#include "network/UdpService.h"

#include <QNetworkDatagram>
#include <QNetworkInterface>
#include <QStringList>
#include <QUdpSocket>

UdpService::UdpService(const QUuid& ownId, QObject* parent)
    : QObject(parent)
    , m_socket(new QUdpSocket(this))
    , m_ownId(ownId)
{
    connect(m_socket, &QUdpSocket::readyRead, this, &UdpService::onReadyRead);
}

bool UdpService::start(quint16 port)
{
    // AnyIPv4 (Broadcast gibt es nur bei IPv4) + ShareAddress | ReuseAddressHint,
    // damit mehrere Instanzen auf einem PC denselben UDP-Port teilen können.
    const bool ok = m_socket->bind(QHostAddress::AnyIPv4, port,
                                   QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint);
    if (!ok) {
        emit errorOccurred(tr("UDP-Port %1 konnte nicht geöffnet werden: %2")
                               .arg(port)
                               .arg(m_socket->errorString()));
        return false;
    }
    m_port = m_socket->localPort();
    return true;
}

bool UdpService::sendBroadcast(const Message& message)
{
    if (m_port == 0) {
        emit errorOccurred(tr("UDP ist nicht gestartet."));
        return false;
    }

    const QByteArray data = message.toJson();
    if (data.size() > MaxDatagramSize) {
        emit errorOccurred(tr("Nachricht ist zu groß für einen Broadcast (%1 Bytes).").arg(data.size()));
        return false;
    }

    // Subnetz-Broadcast je aktiver Karte statt nur 255.255.255.255:
    // macOS lehnt 255.255.255.255 zeitweise mit "No route to host" ab, und
    // Windows wählt sonst ggf. einen falschen Adapter (VPN/VirtualBox).
    QList<QHostAddress> targets = broadcastAddresses();
    if (targets.isEmpty())
        targets.append(QHostAddress::Broadcast);

    int sentCount = 0;
    QStringList failures;
    for (const QHostAddress& target : targets) {
        if (m_socket->writeDatagram(data, target, m_port) == data.size())
            ++sentCount;
        else
            failures.append(QString("%1: %2").arg(target.toString(), m_socket->errorString()));
    }

    if (sentCount == 0) {
        emit errorOccurred(tr("Broadcast fehlgeschlagen (%1)").arg(failures.join("; ")));
        return false;
    }
    return true;
}

QList<QHostAddress> UdpService::broadcastAddresses()
{
    QList<QHostAddress> result;
    for (const QNetworkInterface& iface : QNetworkInterface::allInterfaces()) {
        const auto flags = iface.flags();
        if (!flags.testFlag(QNetworkInterface::IsUp) || !flags.testFlag(QNetworkInterface::IsRunning)
            || !flags.testFlag(QNetworkInterface::CanBroadcast) || flags.testFlag(QNetworkInterface::IsLoopBack))
            continue;

        for (const QNetworkAddressEntry& entry : iface.addressEntries()) {
            const QHostAddress bcast = entry.broadcast();
            if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol && !bcast.isNull()
                && !result.contains(bcast))
                result.append(bcast);
        }
    }
    return result;
}

bool UdpService::isDuplicate(const QUuid& messageId)
{
    if (m_seenIds.contains(messageId))
        return true;

    m_seenIds.insert(messageId);
    m_seenOrder.enqueue(messageId);
    if (m_seenOrder.size() > MaxRememberedIds)
        m_seenIds.remove(m_seenOrder.dequeue());
    return false;
}

void UdpService::onReadyRead()
{
    // while statt if: readyRead kommt einmal, auch wenn mehrere Datagramme warten.
    while (m_socket->hasPendingDatagrams()) {
        const QNetworkDatagram datagram = m_socket->receiveDatagram();
        const auto message = Message::fromJson(datagram.data());
        if (!message || message->senderId == m_ownId || isDuplicate(message->messageId))
            continue;

        emit messageReceived(*message, datagram.senderAddress());
    }
}
