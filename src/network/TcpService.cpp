#include "network/TcpService.h"

#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>

namespace {
// Server auf Any liefert IPv4-Gegenüber oft als "::ffff:192.168.0.42".
QString readableAddress(const QTcpSocket* socket)
{
    bool isIpv4 = false;
    const quint32 ipv4 = socket->peerAddress().toIPv4Address(&isIpv4);
    const QString ip = isIpv4 ? QHostAddress(ipv4).toString() : socket->peerAddress().toString();
    return QString("%1:%2").arg(ip).arg(socket->peerPort());
}
} // namespace

TcpService::TcpService(QObject* parent)
    : QObject(parent)
    , m_server(new QTcpServer(this))
{
    connect(m_server, &QTcpServer::newConnection, this, &TcpService::onNewConnection);
}

TcpService::~TcpService()
{
    // Signale kappen, damit beim Zerstören der Kind-Sockets kein Slot mehr läuft.
    for (auto& conn : m_connections)
        conn.socket->disconnect(this);
}

bool TcpService::listen(quint16 port)
{
    if (!m_server->listen(QHostAddress::Any, port)) {
        emit errorOccurred(tr("TCP-Port %1 konnte nicht geöffnet werden: %2")
                               .arg(port)
                               .arg(m_server->errorString()));
        return false;
    }
    return true;
}

quint16 TcpService::serverPort() const
{
    return m_server->serverPort();
}

int TcpService::connectToPeer(const QString& host, quint16 port)
{
    auto* socket = new QTcpSocket(this);
    const int id = registerSocket(socket);
    // Erst im nächsten Durchlauf der Ereignisschleife verbinden: Ein Sofortfehler
    // (z. B. "Network unreachable") käme sonst, bevor der Aufrufer die ID kennt.
    QMetaObject::invokeMethod(socket, [socket, host, port] { socket->connectToHost(host, port); },
                              Qt::QueuedConnection);

    // Timeout über Ereignisschleife statt waitForConnected() -> GUI friert nicht ein.
    QTimer::singleShot(ConnectTimeoutMs, this, [this, id, host, port] {
        const auto it = m_connections.find(id);
        if (it != m_connections.end() && it->socket->state() != QAbstractSocket::ConnectedState) {
            emit errorOccurred(tr("Zeitüberschreitung beim Verbinden mit %1:%2").arg(host).arg(port));
            it->socket->abort();
            removeConnection(id);
        }
    });
    return id;
}

bool TcpService::send(int connectionId, const Message& message)
{
    const auto it = m_connections.find(connectionId);
    if (it == m_connections.end() || it->socket->state() != QAbstractSocket::ConnectedState)
        return false;

    const QByteArray frame = FrameCodec::encode(message.toJson());
    return !frame.isEmpty() && it->socket->write(frame) == frame.size();
}

void TcpService::disconnectPeer(int connectionId, bool abort)
{
    const auto it = m_connections.find(connectionId);
    if (it == m_connections.end())
        return;

    QTcpSocket* socket = it->socket;
    if (abort) {
        socket->abort();
        removeConnection(connectionId);
    } else {
        socket->disconnectFromHost();
        if (socket->state() == QAbstractSocket::UnconnectedState)
            removeConnection(connectionId);
    }
}

void TcpService::onNewConnection()
{
    while (m_server->hasPendingConnections()) {
        const int id = registerSocket(m_server->nextPendingConnection());
        emit peerConnected(id);
    }
}

int TcpService::registerSocket(QTcpSocket* socket)
{
    const int id = m_nextId++;
    socket->setParent(this);
    m_connections.insert(id, Connection{socket, {}});

    connect(socket, &QTcpSocket::connected, this, [this, id] { emit peerConnected(id); });
    connect(socket, &QTcpSocket::readyRead, this, [this, id] { onReadyRead(id); });
    connect(socket, &QTcpSocket::errorOccurred, this,
            [this, id](QAbstractSocket::SocketError error) { onSocketError(id, error); });
    connect(socket, &QTcpSocket::disconnected, this, [this, id] { removeConnection(id); });
    return id;
}

void TcpService::onReadyRead(int id)
{
    auto it = m_connections.find(id);
    if (it == m_connections.end())
        return;

    it->codec.append(it->socket->readAll());
    QByteArray frame;
    while ((it = m_connections.find(id)) != m_connections.end()) {
        switch (it->codec.next(frame)) {
        case FrameCodec::Result::NeedMoreData:
            return;
        case FrameCodec::Result::Error:
            emit errorOccurred(tr("Ungültige Daten von %1 – Verbindung wird getrennt.")
                                   .arg(readableAddress(it->socket)));
            it->socket->abort();
            removeConnection(id);
            return;
        case FrameCodec::Result::Frame:
            if (const auto msg = Message::fromJson(frame))
                emit messageReceived(id, *msg);
            break;
        }
    }
}

void TcpService::onSocketError(int id, QAbstractSocket::SocketError error)
{
    const auto it = m_connections.find(id);
    if (it == m_connections.end())
        return;

    QTcpSocket* socket = it->socket;
    // Wenn die Gegenseite normal schließt, meldet Qt das auch als "Fehler".
    if (error != QAbstractSocket::RemoteHostClosedError)
        emit errorOccurred(socket->errorString());

    // Gescheiterter Aufbau (z. B. Connection refused) löst kein disconnected() aus.
    if (socket->state() == QAbstractSocket::UnconnectedState)
        removeConnection(id);
}

void TcpService::removeConnection(int id)
{
    const auto it = m_connections.find(id);
    if (it == m_connections.end())
        return;  // garantiert: peerDisconnected() kommt genau einmal

    QTcpSocket* socket = it->socket;
    m_connections.erase(it);
    socket->disconnect(this);
    // deleteLater statt delete: wir sind gerade mitten in einem Signal dieses Sockets.
    socket->deleteLater();
    emit peerDisconnected(id);
}
