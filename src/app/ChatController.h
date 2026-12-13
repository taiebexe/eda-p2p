#pragma once

#include "ChatLogModel.h"
#include "PeerModel.h"
#include "ProfileStore.h"
#include "core/Message.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QTimer>
#include <QUuid>
#include <QtQml/qqmlregistration.h>

class QHostAddress;
class TcpService;
class UdpService;

// Die Brücke zwischen QML-Oberfläche und Netzwerk.
//
// QML sieht nur:  Properties  (Daten, die sich automatisch aktualisieren)
//                 Q_INVOKABLE (Methoden, die QML aufrufen darf)
// Die Netzwerk-Services kennen QML nicht – sie sind austauschbar und
// ohne Oberfläche testbar.
class ChatController : public QObject
{
    Q_OBJECT
        QML_ELEMENT
        QML_UNCREATABLE("ChatController wird in main.cpp erzeugt.")

        // NOTIFY-Signal: Ändert sich der Wert, aktualisiert QML alle Bindungen.
        Q_PROPERTY(QString displayName READ displayName NOTIFY profileChanged)
        Q_PROPERTY(QString status READ status NOTIFY profileChanged)
        Q_PROPERTY(QString gender READ gender NOTIFY profileChanged)
        Q_PROPERTY(int udpPort READ udpPort NOTIFY portsChanged)
        Q_PROPERTY(int tcpPort READ tcpPort NOTIFY portsChanged)
        Q_PROPERTY(QString localAddresses READ localAddresses CONSTANT)
        Q_PROPERTY(PeerModel* peers READ peers CONSTANT)
        Q_PROPERTY(ChatLogModel* chatLog READ chatLog CONSTANT)

public:
    static constexpr int AnnounceIntervalMs = 3000;
    static constexpr int AckTimeoutMs = 5000;

    ChatController(const QString& defaultName, quint16 udpPort, quint16 tcpPort,
        QObject* parent = nullptr);
    ~ChatController() override;  // sendet "bye"

    // Öffnet die Ports und startet die announce-Schleife.
    // Getrennt vom Konstruktor, damit Fehler im Chatlog landen.
    void start();

    QString displayName() const { return m_profile.name(); }
    QString status() const { return m_profile.status(); }
    QString gender() const { return m_profile.gender(); }
    int udpPort() const;
    int tcpPort() const;
    QString localAddresses() const;
    PeerModel* peers() { return &m_peers; }
    ChatLogModel* chatLog() { return &m_chatLog; }

    // Speichern + sofort announce, damit die anderen die Änderung gleich sehen.
    Q_INVOKABLE void saveProfile(const QString& name, const QString& status, const QString& gender);
    // Rückgabe bool: QML leert das Eingabefeld nur, wenn wirklich gesendet wurde.
    Q_INVOKABLE bool sendBroadcast(const QString& text);
    Q_INVOKABLE bool sendDirect(const QString& peerId, const QString& text);
    // QML meldet, welcher Peer gerade ausgewählt ist ("" = An alle). Dessen
    // ungelesene dm gelten als gelesen, neue dm von ihm erhöhen das Badge nicht.
    Q_INVOKABLE void setActivePeer(const QString& peerId);

signals:
    void profileChanged();
    void portsChanged();

private:
    // Eine gesendete dm, auf deren ack wir noch warten.
    struct PendingDm
    {
        int logRow = -1;       // Zeile im Chatlog (für den Zustellstatus)
        int connectionId = 0;  // über welche Verbindung sie ging
    };

    void sendAnnounce();
    void onUdpMessage(const Message& message, const QHostAddress& from);
    void onTcpConnected(int connectionId);
    void onTcpDisconnected(int connectionId);
    void onTcpMessage(int connectionId, const Message& message);
    void markFailed(const QUuid& messageId);
    void logSystem(const QString& text);

    QUuid m_ownId;  // unsere Peer-ID, pro Programmstart neu
    QUuid m_activePeer;  // gerade ausgewählter Peer; leer = An alle
    quint16 m_requestedUdpPort;
    quint16 m_requestedTcpPort;
    ProfileStore m_profile;

    UdpService* m_udp;
    TcpService* m_tcp;
    ChatLogModel m_chatLog;
    PeerModel m_peers;
    QTimer m_announceTimer;

    QHash<QUuid, int> m_connectionByPeer;  // peerId -> offene TCP-Verbindung (wiederverwenden)
    QHash<int, QList<Message>> m_outbox;   // dm, die auf den Verbindungsaufbau warten
    QHash<QUuid, PendingDm> m_pending;     // messageId -> dm ohne ack
};
