#include "ChatController.h"

#include "network/TcpService.h"
#include "network/UdpService.h"

#include <QDir>
#include <QFile>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QStandardPaths>
#include <QStringList>

#include <utility>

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
    if (persistent) {
        openHistory(m_tcp->serverPort());
    } else {
        // Ohne gespeicherten Verlauf bleiben Bilder nur bis zum Beenden erhalten.
        m_temporaryImages = std::make_unique<QTemporaryDir>();
        m_images.setDirectory(m_temporaryImages->path());
    }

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
    m_images.setDirectory(QStringLiteral("%1/images-%2").arg(dir).arg(tcpPort));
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

bool ChatController::sendImage(const QUrl& file)
{
    QFile source(file.toLocalFile());
    if (!source.open(QIODevice::ReadOnly)) {
        logSystem(tr("Bild konnte nicht gelesen werden: %1").arg(source.errorString()));
        return false;
    }
    // Ein Byte mehr als erlaubt genügt, um zu große Dateien zu erkennen.
    const QByteArray data = source.read(ImageStore::MaxBytes + 1);

    const bool toAll = m_activePeer.isNull();
    QList<PeerModel::Peer> recipients;
    if (toAll)
        recipients = m_peers.onlinePeers();
    else if (const PeerModel::Peer peer = m_peers.peer(m_activePeer); !peer.id.isNull())
        recipients.append(peer);
    if (recipients.isEmpty()) {
        logSystem(tr("Niemand ist online – das Bild wurde nicht gesendet."));
        return false;
    }

    const Message msg = Message::makeImage(m_ownId, displayName(), data, toAll);
    QString error;
    const QString path = m_images.save(msg.messageId, data, &error);  // prüft Größe und Format
    if (path.isEmpty()) {
        logSystem(tr("Bild nicht gesendet. %1").arg(error));
        return false;
    }

    const QString shownName =
        toAll ? displayName() : tr("%1 → %2").arg(displayName(), recipients.constFirst().name);
    const auto channel = toAll ? ChatLogModel::Channel::Broadcast : ChatLogModel::Channel::Direct;
    const int row = addMessage(msg.messageId, {msg.timestamp, shownName, QString(), channel, true,
                                               ChatLogModel::Delivery::Pending, path});
    m_imageStatus.insert(msg.messageId, {row, static_cast<int>(recipients.size()), {}});

    // Je Empfänger eine eigene Verbindung: So warten Textnachrichten nicht hinter dem Bild.
    for (const PeerModel::Peer& peer : std::as_const(recipients)) {
        const int connId = m_tcp->connectToPeer(peer.address, peer.tcpPort);
        m_imageTransfers.insert(connId, {msg.messageId, peer.name});
        m_outbox[connId].append(msg);  // wird gesendet, sobald die Verbindung steht
        QTimer::singleShot(ImageTimeoutMs, this, [this, connId] {
            if (m_imageTransfers.contains(connId))
                m_tcp->disconnectPeer(connId, /*abort=*/true);  // meldet den Fehlschlag
        });
    }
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
    // Bild-Verbindungen senden kein hello, damit die Gegenseite sie nicht für DMs nutzt:
    // Sie wird gleich nach dem Ack wieder geschlossen.
    if (!m_imageTransfers.contains(connectionId))
        m_tcp->send(connectionId, Message::makeHello(m_ownId, displayName()));
    for (const Message& queued : m_outbox.take(connectionId))
        m_tcp->send(connectionId, queued);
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
    if (m_imageTransfers.contains(connectionId))
        finishImageTransfer(connectionId, false);  // getrennt, bevor das Ack kam
}

void ChatController::onTcpMessage(int connectionId, const Message& message)
{
    if (message.type == MessageType::Hello) {
        if (message.senderId == m_ownId) {
            m_tcp->disconnectPeer(connectionId);
            return;
        }
        // Auch die Antwort auf unserer Bild-Verbindung darf sie nicht zur DM-Verbindung machen.
        if (!m_imageTransfers.contains(connectionId)
            && !m_connectionByPeer.contains(message.senderId)) {
            m_connectionByPeer.insert(message.senderId, connectionId);
        }
    } else if (message.type == MessageType::Dm) {
        addMessage(message.messageId, {message.timestamp, message.senderName, message.text(),
                                       ChatLogModel::Channel::Direct, false});
        if (message.senderId != m_activePeer)
            m_peers.addUnread(message.senderId);
        m_tcp->send(connectionId, Message::makeAck(m_ownId, displayName(), message.messageId));
    } else if (message.type == MessageType::Image) {
        receiveImage(connectionId, message);
    } else if (message.type == MessageType::Ack) {
        const auto transfer = m_imageTransfers.constFind(connectionId);
        if (transfer != m_imageTransfers.constEnd() && transfer->messageId == message.ackedId()) {
            finishImageTransfer(connectionId, true);
            m_tcp->disconnectPeer(connectionId);  // Übertragung fertig
        } else if (const auto it = m_pending.find(message.ackedId()); it != m_pending.end()) {
            setDelivery(it->logRow, it.key(), ChatLogModel::Delivery::Delivered);
            m_pending.erase(it);
        }
    }
}

void ChatController::receiveImage(int connectionId, const Message& message)
{
    QString error;
    const QString path = m_images.save(message.messageId, message.imageData(), &error);
    if (path.isEmpty()) {
        logSystem(tr("Bild von %1 abgelehnt. %2").arg(message.senderName, error));
        m_tcp->disconnectPeer(connectionId);  // ohne Ack: beim Absender "nicht zugestellt"
        return;
    }

    const bool toAll = message.toAll();
    addMessage(message.messageId,
               {message.timestamp, message.senderName, QString(),
                toAll ? ChatLogModel::Channel::Broadcast : ChatLogModel::Channel::Direct,
                false, ChatLogModel::Delivery::None, path});
    if (!toAll && message.senderId != m_activePeer)
        m_peers.addUnread(message.senderId);
    m_tcp->send(connectionId, Message::makeAck(m_ownId, displayName(), message.messageId));
}

void ChatController::finishImageTransfer(int connectionId, bool delivered)
{
    const ImageTransfer transfer = m_imageTransfers.take(connectionId);
    const auto it = m_imageStatus.find(transfer.messageId);
    if (it == m_imageStatus.end())
        return;
    if (!delivered)
        it->failedPeers.append(transfer.peerName);
    if (--it->openTransfers > 0)
        return;

    // Der letzte Empfänger ist erledigt: Jetzt steht der Status der Nachricht fest.
    const bool allDelivered = it->failedPeers.isEmpty();
    setDelivery(it->logRow, transfer.messageId,
                allDelivered ? ChatLogModel::Delivery::Delivered : ChatLogModel::Delivery::Failed);
    if (!allDelivered)
        logSystem(tr("Bild nicht zugestellt an: %1").arg(it->failedPeers.join(", ")));
    m_imageStatus.erase(it);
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
