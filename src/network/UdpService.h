#pragma once

#include "core/Message.h"

#include <QHostAddress>
#include <QList>
#include <QObject>
#include <QQueue>
#include <QSet>
#include <QUuid>

class QUdpSocket;

// Verbindungsloser UDP-Broadcast über alle aktiven IPv4-Netzwerkkarten.
// Filtert eigene Broadcasts (senderId) und Duplikate bei mehreren Karten (messageId).
class UdpService : public QObject
{
    Q_OBJECT

public:
    // Begrenzt auf 8 KB, um IP-Fragmentierung (Paketverlust) zu vermeiden.
    static constexpr int MaxDatagramSize = 8 * 1024;
    static constexpr int MaxRememberedIds = 500;

    explicit UdpService(const QUuid& ownId, QObject* parent = nullptr);

    void setOwnId(const QUuid& ownId) { m_ownId = ownId; }
    bool start(quint16 port);
    bool sendBroadcast(const Message& message);
    quint16 port() const { return m_port; }

    static QList<QHostAddress> broadcastAddresses();

signals:
    void messageReceived(const Message& message, const QHostAddress& from);
    void errorOccurred(const QString& description);

private slots:
    void onReadyRead();

private:
    bool isDuplicate(const QUuid& messageId);

    QUdpSocket* m_socket;
    QUuid m_ownId;
    quint16 m_port = 0;
    QSet<QUuid> m_seenIds;      // schnelles Nachschlagen
    QQueue<QUuid> m_seenOrder;  // älteste ID zuerst vergessen
};
