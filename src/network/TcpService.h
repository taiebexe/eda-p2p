#pragma once

#include "core/FrameCodec.h"
#include "core/Message.h"

#include <QAbstractSocket>
#include <QHash>
#include <QObject>

class QTcpServer;
class QTcpSocket;

// Direkte TCP-Verbindungen: jede Instanz ist gleichzeitig Server (eingehend)
// und Client (ausgehend). Nach außen arbeiten wir mit einfachen int-IDs statt
// Zeigern, damit niemand ein schon gelöschtes Socket-Objekt benutzen kann.
class TcpService : public QObject
{
    Q_OBJECT

public:
    // Zeitlimit für Verbindungsaufbau (ohne Limit wartet das OS bis zu ~75 s).
    static constexpr int ConnectTimeoutMs = 5000;

    explicit TcpService(QObject* parent = nullptr);
    ~TcpService() override;

    // Port 0 = Betriebssystem wählt einen freien Port.
    bool listen(quint16 port);
    quint16 serverPort() const;

    // Startet ausgehende Verbindung asynchron und liefert sofort eine ID.
    int connectToPeer(const QString& host, quint16 port);
    bool send(int connectionId, const Message& message);
    // abort = true trennt sofort (z. B. nach Ack-Timeout bei toter Verbindung).
    void disconnectPeer(int connectionId, bool abort = false);

signals:
    void peerConnected(int connectionId);
    void peerDisconnected(int connectionId);
    void messageReceived(int connectionId, const Message& message);
    void errorOccurred(const QString& description);

private slots:
    void onNewConnection();

private:
    // Jede Verbindung hat ihren eigenen Socket + Empfangspuffer für das Framing.
    struct Connection
    {
        QTcpSocket* socket = nullptr;
        FrameCodec codec;
    };

    int registerSocket(QTcpSocket* socket);
    void onReadyRead(int id);
    void onSocketError(int id, QAbstractSocket::SocketError error);
    void removeConnection(int id);

    QTcpServer* m_server;
    QHash<int, Connection> m_connections;
    int m_nextId = 1;
};
