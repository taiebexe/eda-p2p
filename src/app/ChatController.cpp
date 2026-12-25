#include "ChatController.h"

#include "network/TcpService.h"
#include "network/UdpService.h"

#include <QDir>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QStandardPaths>
#include <QStringList>

ChatController::ChatController(const QString& defaultName, quint16 udpPort, quint16 tcpPort,
                               QObject* parent)
    : QObject(parent)
    , m_defaultName(defaultName.trimmed().isEmpty() ? tr("Anonym") : defaultName.trimmed())
    , m_requestedUdpPort(udpPort)
    , m_requestedTcpPort(tcpPort)
    , m_udp(new UdpService({}, this))
    , m_tcp(new TcpService(this))
{
    m_chatSearch.setSourceModel(&m_chatLog);

    connect(m_udp, &UdpService::messageReceived, this, &ChatController::onUdpMessage);
    connect(m_udp, &UdpService::errorOccurred, this, &ChatController::logSystem);

    connect(m_tcp, &TcpService::peerConnected, this, &ChatController::onTcpConnected);
    connect(m_tcp, &TcpService::peerDisconnected, this, &ChatController::onTcpDisconnected);
    connect(m_tcp, &TcpService::messageReceived, this, &ChatController::onTcpMessage);
    connect(m_tcp, &TcpService::errorOccurred, this, &ChatController::logSystem);

    m_announceTimer.setInterval(AnnounceIntervalMs);
    connect(&m_announceTimer, &QTimer::timeout, this, &ChatController::sendAnnounce);
}

ChatController::~ChatController()
{
    if (m_udp->port() != 0)
        m_udp->sendBroadcast(Message::makeBye(m_ownId, displayName()));
}

void ChatController::start()
{
    // Erst TCP binden: Das Profil (inkl. peerId) wird erst geladen, wenn der echte Port feststeht,
    // damit eine zweite Instanz mit Ausweich-Port nicht dieselbe peerId wie die erste bekommt.
    bool usedFallbackPort = false;
    if (!m_tcp->listen(m_requestedTcpPort) && m_requestedTcpPort != 0)
        usedFallbackPort = m_tcp->listen(0);

    const bool persistent = (m_requestedTcpPort != 0 && m_tcp->serverPort() == m_requestedTcpPort);
    m_profile.load(m_defaultName, persistent ? QString::number(m_tcp->serverPort()) : QString());
    m_ownId = m_profile.peerId();
    m_udp->setOwnId(m_ownId);
    emit profileChanged();

    // Vor den Startmeldungen laden, damit diese unter dem alten Verlauf stehen.
    if (persistent)
        openHistory(m_tcp->serverPort());

    if (m_udp->start(m_requestedUdpPort)) {
        QStringList targets;
        for (const QHostAddress& addr : UdpService::broadcastAddresses())
            targets.append(addr.toString());
        logSystem(tr("UDP-Broadcast aktiv auf Port %1, sende an: %2.")
                      .arg(m_udp->port())
                      .arg(targets.isEmpty() ? tr("255.255.255.255 (kein Netzwerk gefunden)")
                                             : targets.join(", ")));
    }

    if (usedFallbackPort)
        logSystem(tr("Ausweich-Port gewählt: Profil und Verlauf werden nicht gespeichert."));
    if (m_tcp->serverPort() != 0)
        logSystem(tr("Warte auf TCP-Verbindungen auf Port %1.").arg(m_tcp->serverPort()));
    emit portsChanged();

    sendAnnounce();
    m_announceTimer.start();
}

void ChatController::openHistory(quint16 tcpPort)
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    // Wie beim Profil eine Datei pro TCP-Port, damit sich zwei Instanzen nicht mischen.
    if (!m_history.open(QStringLiteral("%1/history-%2.sqlite").arg(dir).arg(tcpPort))) {
        logSystem(tr("Verlauf wird nicht gespeichert: %1").arg(m_history.errorString()));
        return;
    }

    const QList<ChatLogModel::Entry> entries = m_history.load();
    for (const ChatLogModel::Entry& entry : entries)
        m_chatLog.append(entry);
    if (!entries.isEmpty())
        logSystem(tr("Verlauf geladen. Gespeicherte Nachrichten: %1").arg(entries.size()));
}

int ChatController::udpPort() const { return m_udp->port(); }
int ChatController::tcpPort() const { return m_tcp->serverPort(); }

QString ChatController::activePeerId() const
{
    return m_activePeer.isNull() ? QString() : m_activePeer.toString(QUuid::WithoutBraces);
}

QString ChatController::activePeerName() const
{
    return m_activePeer.isNull() ? QString() : m_peers.peer(m_activePeer).name;
}

QString ChatController::localAddresses() const
{
    QStringList result;
    for (const QHostAddress& addr : QNetworkInterface::allAddresses()) {
        if (addr.protocol() == QAbstractSocket::IPv4Protocol && !addr.isLoopback())
            result.append(addr.toString());
    }
    return result.isEmpty() ? QStringLiteral("127.0.0.1") : result.join(", ");
}

void ChatController::saveProfile(const QString& name, const QString& status, const QString& gender)
{
    const QString trimmedName = name.trimmed();
    if (trimmedName.isEmpty())
        return;
    m_profile.save(trimmedName, status.trimmed().left(80), Gender::normalize(gender));
    emit profileChanged();
    sendAnnounce();  // Änderung sofort an alle im LAN melden
}

void ChatController::setActivePeer(const QString& peerId)
{
    const QUuid next = QUuid::fromString(peerId);
    if (!next.isNull())
        m_peers.clearUnread(next);
    if (next != m_activePeer) {
        m_activePeer = next;
        emit activePeerChanged();
    }
}

bool ChatController::sendMessage(const QString& text)
{
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty())
        return false;
    return m_activePeer.isNull() ? sendBroadcast(trimmed) : sendDirect(m_activePeer, trimmed);
}

bool ChatController::sendBroadcast(const QString& text)
{
    const Message msg = Message::makeText(m_ownId, displayName(), text);
    if (!m_udp->sendBroadcast(msg))
        return false;

    // Eigene Nachricht direkt eintragen, da UdpService das eigene Echo verwirft.
    addMessage(msg.messageId,
               {msg.timestamp, displayName(), text, ChatLogModel::Channel::Broadcast, true});
    return true;
}

bool ChatController::sendDirect(const QUuid& peerId, const QString& text)
{
    const PeerModel::Peer peer = m_peers.peer(peerId);
    if (peer.id.isNull())
        return false;

    const Message dm = Message::makeDm(m_ownId, displayName(), text);
    const int row = addMessage(dm.messageId, {dm.timestamp,
                                              tr("%1 → %2").arg(displayName(), peer.name), text,
                                              ChatLogModel::Channel::Direct, true,
                                              ChatLogModel::Delivery::Pending});

    int connId = m_connectionByPeer.value(peer.id, 0);
    if (connId == 0) {
        connId = m_tcp->connectToPeer(peer.address, peer.tcpPort);
        m_connectionByPeer.insert(peer.id, connId);
    }
    m_pending.insert(dm.messageId, {row, connId});

    if (!m_tcp->send(connId, dm))
        m_outbox[connId].append(dm);  // wird gesendet, sobald die Verbindung steht

    QTimer::singleShot(AckTimeoutMs, this, [this, id = dm.messageId] {
        if (const auto it = m_pending.find(id); it != m_pending.end()) {
            const int deadConn = it->connectionId;
            setDelivery(it->logRow, id, ChatLogModel::Delivery::Failed);
            m_pending.erase(it);
            // Verbindung abbrechen, damit nach einem Netzabbruch die nächste DM neu verbindet.
            m_tcp->disconnectPeer(deadConn, /*abort=*/true);
        }
    });
    return true;
}

void ChatController::sendAnnounce()
{
    if (m_tcp->serverPort() != 0)
        m_udp->sendBroadcast(Message::makeAnnounce(m_ownId, displayName(), status(),
                                                   m_tcp->serverPort(), gender()));
}

void ChatController::onUdpMessage(const Message& message, const QHostAddress& from)
{
    if (message.type == MessageType::Announce) {
        const int port = message.payload.value("tcpPort").toInt();
        if (port <= 0 || port > 65535)
            return;

        QString peerName = message.payload.value("name").toString().trimmed();
        if (peerName.isEmpty())
            peerName = message.senderName.trimmed();
        if (peerName.isEmpty())
            peerName = tr("Anonym");

        const QString addr = from.toString();
        const auto tcpPort = static_cast<quint16>(port);
        const PeerModel::Peer existing = m_peers.peer(message.senderId);
        // Falls ein Peer mit neuer IP oder neuem Port zurückkommt, alte TCP-Verbindung verwerfen.
        if (!existing.id.isNull() && (existing.address != addr || existing.tcpPort != tcpPort)) {
            if (const int oldConn = m_connectionByPeer.value(message.senderId, 0); oldConn != 0)
                m_tcp->disconnectPeer(oldConn, /*abort=*/true);
        }

        m_peers.upsert(message.senderId, peerName,
                       message.payload.value("status").toString().trimmed().left(80),
                       addr, tcpPort,
                       Gender::normalize(message.payload.value("gender").toString()));
        // Falls der aktuell gewählte Peer seinen Namen geändert hat, Eingabezeile aktualisieren.
        if (message.senderId == m_activePeer && peerName != existing.name)
            emit activePeerChanged();
    } else if (message.type == MessageType::Bye) {
        m_peers.setOffline(message.senderId);
    } else if (message.type == MessageType::Text) {
        addMessage(message.messageId, {message.timestamp, message.senderName, message.text(),
                                       ChatLogModel::Channel::Broadcast, false});
    }
}

void ChatController::onTcpConnected(int connectionId)
{
    m_tcp->send(connectionId, Message::makeHello(m_ownId, displayName()));
    for (const Message& dm : m_outbox.take(connectionId))
        m_tcp->send(connectionId, dm);
}

void ChatController::onTcpDisconnected(int connectionId)
{
    m_outbox.remove(connectionId);
    for (auto it = m_connectionByPeer.begin(); it != m_connectionByPeer.end();)
        it = (it.value() == connectionId) ? m_connectionByPeer.erase(it) : ++it;

    for (auto it = m_pending.begin(); it != m_pending.end();) {
        if (it->connectionId == connectionId) {
            setDelivery(it->logRow, it.key(), ChatLogModel::Delivery::Failed);
            it = m_pending.erase(it);
        } else {
            ++it;
        }
    }
}

void ChatController::onTcpMessage(int connectionId, const Message& message)
{
    if (message.type == MessageType::Hello) {
        if (message.senderId == m_ownId) {
            m_tcp->disconnectPeer(connectionId);
            return;
        }
        if (!m_connectionByPeer.contains(message.senderId))
            m_connectionByPeer.insert(message.senderId, connectionId);
    } else if (message.type == MessageType::Dm) {
        addMessage(message.messageId, {message.timestamp, message.senderName, message.text(),
                                       ChatLogModel::Channel::Direct, false});
        if (message.senderId != m_activePeer)
            m_peers.addUnread(message.senderId);
        m_tcp->send(connectionId, Message::makeAck(m_ownId, displayName(), message.messageId));
    } else if (message.type == MessageType::Ack) {
        if (const auto it = m_pending.find(message.ackedId()); it != m_pending.end()) {
            setDelivery(it->logRow, it.key(), ChatLogModel::Delivery::Delivered);
            m_pending.erase(it);
        }
    }
}

int ChatController::addMessage(const QUuid& messageId, const ChatLogModel::Entry& entry)
{
    const int row = m_chatLog.append(entry);
    if (!m_history.add(messageId, entry))
        logSystem(tr("Verlauf: Speichern fehlgeschlagen: %1").arg(m_history.errorString()));
    return row;
}

void ChatController::setDelivery(int row, const QUuid& messageId, ChatLogModel::Delivery delivery)
{
    m_chatLog.setDelivery(row, delivery);
    if (!m_history.setDelivery(messageId, delivery))
        logSystem(tr("Verlauf: Speichern fehlgeschlagen: %1").arg(m_history.errorString()));
}

void ChatController::logSystem(const QString& text)
{
    m_chatLog.append({QDateTime::currentDateTimeUtc(), tr("System"), text,
                      ChatLogModel::Channel::System, false});
}
