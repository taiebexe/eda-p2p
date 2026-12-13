#include "ChatController.h"

#include "network/TcpService.h"
#include "network/UdpService.h"

#include <QHostAddress>
#include <QNetworkInterface>
#include <QStringList>

ChatController::ChatController(const QString& defaultName, quint16 udpPort, quint16 tcpPort,
    QObject* parent)
    : QObject(parent)
    , m_ownId(QUuid::createUuid())
    , m_requestedUdpPort(udpPort)
    , m_requestedTcpPort(tcpPort)
    , m_profile(defaultName.trimmed().isEmpty() ? tr("Anonym") : defaultName.trimmed(),
        QString::number(tcpPort))
    , m_udp(new UdpService(m_ownId, this))
    , m_tcp(new TcpService(this))
{
    // Alle Verbindungen zwischen Netzwerk und Oberfläche laufen über Signale.
    // Die Services wissen nicht, wer zuhört – lose Kopplung.
    connect(m_udp, &UdpService::messageReceived, this, &ChatController::onUdpMessage);
    connect(m_udp, &UdpService::errorOccurred, this, &ChatController::logSystem);

    connect(m_tcp, &TcpService::peerConnected, this,
        [this](int connectionId, const QString&) { onTcpConnected(connectionId); });
    connect(m_tcp, &TcpService::peerDisconnected, this, &ChatController::onTcpDisconnected);
    connect(m_tcp, &TcpService::messageReceived, this, &ChatController::onTcpMessage);
    connect(m_tcp, &TcpService::errorOccurred, this, &ChatController::logSystem);

    m_announceTimer.setInterval(AnnounceIntervalMs);
    connect(&m_announceTimer, &QTimer::timeout, this, &ChatController::sendAnnounce);
}

ChatController::~ChatController()
{
    // Sauberes Beenden: Die anderen markieren uns sofort als offline,
    // statt 10 s zu warten. UDP-Senden blockiert nicht, geht also auch hier.
    if (m_udp->port() != 0)
        m_udp->sendBroadcast(Message::makeBye(m_ownId, displayName()));
}

void ChatController::start()
{
    if (m_udp->start(m_requestedUdpPort)) {
        // Zeigen, über welche Netze wir senden – hilft bei der Fehlersuche,
        // wenn z. B. ein VPN- oder VirtualBox-Adapter statt des WLANs aktiv ist.
        QStringList targets;
        for (const QHostAddress& address : UdpService::broadcastAddresses())
            targets.append(address.toString());
        logSystem(tr("UDP-Broadcast aktiv auf Port %1, sende an: %2.")
            .arg(m_udp->port())
            .arg(targets.isEmpty() ? tr("255.255.255.255 (kein Netzwerk gefunden)")
                : targets.join(QStringLiteral(", "))));
    }

    // Ist der TCP-Port belegt (z. B. zweite Instanz ohne --tcp-port), lassen
    // wir das Betriebssystem einen freien Port wählen. Das announce verrät
    // den anderen den tatsächlichen Port.
    if (!m_tcp->listen(m_requestedTcpPort) && m_requestedTcpPort != 0) {
        if (m_tcp->listen(0))
            logSystem(tr("Ausweich-Port gewählt."));
    }
    if (m_tcp->serverPort() != 0)
        logSystem(tr("Warte auf TCP-Verbindungen auf Port %1.").arg(m_tcp->serverPort()));
    emit portsChanged();

    sendAnnounce();  // sofort melden, nicht erst nach 3 s
    m_announceTimer.start();
}

void ChatController::saveProfile(const QString& name, const QString& status, const QString& gender)
{
    const QString trimmedName = name.trimmed();
    if (trimmedName.isEmpty())
        return;
    // "Kurzer" Status: auf 80 Zeichen begrenzen, damit die Peer-Liste lesbar bleibt.
    m_profile.save(trimmedName, status.trimmed().left(80), Gender::normalize(gender));
    emit profileChanged();
    sendAnnounce();
}

int ChatController::udpPort() const
{
    return m_udp->port();
}

int ChatController::tcpPort() const
{
    return m_tcp->serverPort();
}

QString ChatController::localAddresses() const
{
    QStringList result;
    const auto addresses = QNetworkInterface::allAddresses();
    for (const QHostAddress& address : addresses) {
        if (address.protocol() == QAbstractSocket::IPv4Protocol && !address.isLoopback())
            result << address.toString();
    }
    return result.isEmpty() ? QStringLiteral("127.0.0.1") : result.join(QStringLiteral(", "));
}

bool ChatController::sendBroadcast(const QString& text)
{
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty())
        return false;

    const Message message = Message::makeText(m_ownId, displayName(), trimmed);
    if (!m_udp->sendBroadcast(message))
        return false;

    // Eigene Nachrichten trägt der Controller selbst ein – der UdpService
    // filtert das Echo ja heraus.
    m_chatLog.append({ message.timestamp, displayName(), trimmed,
                      ChatLogModel::Channel::Broadcast, true });
    return true;
}

bool ChatController::sendDirect(const QString& peerId, const QString& text)
{
    const QString trimmed = text.trimmed();
    const PeerModel::Peer peer = m_peers.peer(QUuid::fromString(peerId));
    if (trimmed.isEmpty() || peer.id.isNull())
        return false;

    const Message dm = Message::makeDm(m_ownId, displayName(), trimmed);
    const int row = m_chatLog.append({ dm.timestamp, tr("%1 → %2").arg(displayName(), peer.name),
                                      trimmed, ChatLogModel::Channel::Direct, true,
                                      ChatLogModel::Delivery::Pending });

    // Offene Verbindung wiederverwenden, sonst eine neue zur Adresse aus dem announce.
    int connectionId = m_connectionByPeer.value(peer.id, 0);
    if (connectionId == 0) {
        connectionId = m_tcp->connectToPeer(peer.address, peer.tcpPort);
        m_connectionByPeer.insert(peer.id, connectionId);
    }
    m_pending.insert(dm.messageId, { row, connectionId });

    // Steht die Verbindung noch nicht, senden wir nach dem Aufbau (onTcpConnected).
    if (!m_tcp->send(connectionId, dm))
        m_outbox[connectionId].append(dm);

    // Kein ack nach 5 s -> nicht zugestellt. "this" als Kontext: Ist der
    // Controller schon weg, läuft das Lambda nicht mehr.
    QTimer::singleShot(AckTimeoutMs, this, [this, id = dm.messageId] {
        if (m_pending.contains(id))
            markFailed(id);
        });
    return true;
}

void ChatController::setActivePeer(const QString& peerId)
{
    // Ungültiger oder leerer Text -> null-UUID = An alle.
    m_activePeer = QUuid::fromString(peerId);
    if (!m_activePeer.isNull())
        m_peers.clearUnread(m_activePeer);
}

void ChatController::sendAnnounce()
{
    if (m_tcp->serverPort() != 0)
        m_udp->sendBroadcast(Message::makeAnnounce(m_ownId, displayName(), status(), m_tcp->serverPort(), gender()));
}

void ChatController::onUdpMessage(const Message& message, const QHostAddress& from)
{
    if (message.type == MessageType::Announce) {
        const int port = message.payload.value(QStringLiteral("tcpPort")).toInt();
        if (port <= 0 || port > 65535)
            return;  // ohne gültigen Port können wir ihn nicht erreichen
        m_peers.upsert(message.senderId, message.payload.value(QStringLiteral("name")).toString(),
            message.payload.value(QStringLiteral("status")).toString(),
            from.toString(), static_cast<quint16>(port),
            Gender::normalize(message.payload.value(QStringLiteral("gender")).toString()));
    }
    else if (message.type == MessageType::Bye) {
        m_peers.setOffline(message.senderId);
    }
    else if (message.type == MessageType::Text) {
        m_chatLog.append({ message.timestamp, message.senderName, message.text(),
                          ChatLogModel::Channel::Broadcast, false });
    }
    // Unbekannte Typen ignorieren: Neuere Versionen dürfen neue Typen senden,
    // ohne dass ältere abstürzen.
}

void ChatController::onTcpConnected(int connectionId)
{
    // Beide Seiten stellen sich vor. So erfährt die Gegenseite einer
    // eingehenden Verbindung, zu welchem Peer sie gehört.
    m_tcp->send(connectionId, Message::makeHello(m_ownId, displayName()));

    // Wartende Direktnachrichten jetzt verschicken.
    const QList<Message> waiting = m_outbox.take(connectionId);
    for (const Message& dm : waiting)
        m_tcp->send(connectionId, dm);
}

void ChatController::onTcpDisconnected(int connectionId)
{
    // Verbindung weg (getrennt, abgelehnt, Timeout): aufräumen. Alles, was
    // darüber noch auf ein ack wartete, kommt nie an.
    m_outbox.remove(connectionId);
    for (auto it = m_connectionByPeer.begin(); it != m_connectionByPeer.end();) {
        if (it.value() == connectionId)
            it = m_connectionByPeer.erase(it);
        else
            ++it;
    }

    QList<QUuid> failed;
    for (auto it = m_pending.cbegin(); it != m_pending.cend(); ++it) {
        if (it.value().connectionId == connectionId)
            failed.append(it.key());
    }
    for (const QUuid& id : failed)
        markFailed(id);
}

void ChatController::onTcpMessage(int connectionId, const Message& message)
{
    if (message.type == MessageType::Hello) {
        if (message.senderId == m_ownId) {  // mit uns selbst verbunden
            m_tcp->disconnectPeer(connectionId);
            return;
        }
        // Eingehende Verbindung merken, damit Antworten sie wiederverwenden.
        if (!m_connectionByPeer.contains(message.senderId))
            m_connectionByPeer.insert(message.senderId, connectionId);
    }
    else if (message.type == MessageType::Dm) {
        m_chatLog.append({ message.timestamp, message.senderName, message.text(),
                          ChatLogModel::Channel::Direct, false });
        // Badge nur, wenn der Absender gerade nicht ausgewählt ist – sonst
        // sieht man die Nachricht ja schon.
        if (message.senderId != m_activePeer)
            m_peers.addUnread(message.senderId);
        // Jede dm wird bestätigt – über dieselbe Verbindung.
        m_tcp->send(connectionId, Message::makeAck(m_ownId, displayName(), message.messageId));
    }
    else if (message.type == MessageType::Ack) {
        const auto it = m_pending.find(message.ackedId());
        if (it != m_pending.end()) {
            m_chatLog.setDelivery(it.value().logRow, ChatLogModel::Delivery::Delivered);
            m_pending.erase(it);
        }
    }
}

void ChatController::markFailed(const QUuid& messageId)
{
    const PendingDm pending = m_pending.take(messageId);
    m_chatLog.setDelivery(pending.logRow, ChatLogModel::Delivery::Failed);
}

void ChatController::logSystem(const QString& text)
{
    m_chatLog.append({ QDateTime::currentDateTimeUtc(), tr("System"), text,
                      ChatLogModel::Channel::System, false });
}
