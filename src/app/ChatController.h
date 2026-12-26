#pragma once

#include "ChatLogModel.h"
#include "ChatSearchModel.h"
#include "HistoryStore.h"
#include "ImageStore.h"
#include "PeerModel.h"
#include "ProfileStore.h"
#include "core/Message.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QStringList>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#include <QtQml/qqmlregistration.h>

#include <memory>

class QHostAddress;
class TcpService;
class UdpService;

// Brücke zwischen QML-Oberfläche und Netzwerk (enthält die Protokoll-Logik).
// QML sieht nur Properties (automatisch aktuell) und Q_INVOKABLE-Methoden.
class ChatController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("ChatController wird in main.cpp erzeugt.")

    Q_PROPERTY(QString displayName READ displayName NOTIFY profileChanged)
    Q_PROPERTY(QString status READ status NOTIFY profileChanged)
    Q_PROPERTY(QString gender READ gender NOTIFY profileChanged)
    Q_PROPERTY(int udpPort READ udpPort NOTIFY portsChanged)
    Q_PROPERTY(int tcpPort READ tcpPort NOTIFY portsChanged)
    Q_PROPERTY(QString activePeerId READ activePeerId NOTIFY activePeerChanged)
    Q_PROPERTY(QString activePeerName READ activePeerName NOTIFY activePeerChanged)
    Q_PROPERTY(QString localAddresses READ localAddresses CONSTANT)
    Q_PROPERTY(PeerModel* peers READ peers CONSTANT)
    Q_PROPERTY(ChatSearchModel* chatSearch READ chatSearch CONSTANT)

public:
    static constexpr int AnnounceIntervalMs = 3000;
    static constexpr int AckTimeoutMs = 5000;
    static constexpr int ImageTimeoutMs = 60000;  // ein großes Bild braucht im WLAN länger

    ChatController(const QString& defaultName, quint16 udpPort, quint16 tcpPort,
                   QObject* parent = nullptr);
    ~ChatController() override;  // sendet "bye"

    void start();

    QString displayName() const { return m_profile.name(); }
    QString status() const { return m_profile.status(); }
    QString gender() const { return m_profile.gender(); }
    int udpPort() const;
    int tcpPort() const;
    QString activePeerId() const;
    QString activePeerName() const;
    QString localAddresses() const;
    PeerModel* peers() { return &m_peers; }
    ChatSearchModel* chatSearch() { return &m_chatSearch; }

    Q_INVOKABLE void saveProfile(const QString& name, const QString& status, const QString& gender);
    // Ziel wählen ("" = An alle); setzt das Ungelesen-Badge dieses Peers auf 0.
    Q_INVOKABLE void setActivePeer(const QString& peerId);
    // Sendet je nach aktivem Ziel per UDP-Broadcast oder TCP-Direktnachricht.
    Q_INVOKABLE bool sendMessage(const QString& text);
    // Sendet eine Bilddatei an das aktive Ziel. Auch "An alle" läuft per TCP an jeden
    // Peer einzeln, weil ein Bild nicht in ein UDP-Datagramm passt.
    Q_INVOKABLE bool sendImage(const QUrl& file);

signals:
    void profileChanged();
    void portsChanged();
    void activePeerChanged();

private:
    struct PendingDm { int logRow = -1; int connectionId = 0; };
    // Eine laufende Bildübertragung. Jede hat ihre eigene TCP-Verbindung.
    struct ImageTransfer { QUuid messageId; QString peerName; };
    // Stand einer gesendeten Bildnachricht über alle Empfänger.
    struct ImageStatus { int logRow = -1; int openTransfers = 0; QStringList failedPeers; };

    bool sendBroadcast(const QString& text);
    bool sendDirect(const QUuid& peerId, const QString& text);
    void sendAnnounce();
    void openHistory(quint16 tcpPort);
    // Jede Chatnachricht läuft hier durch: anzeigen und speichern (Systemmeldungen nicht).
    int addMessage(const QUuid& messageId, const ChatLogModel::Entry& entry);
    void setDelivery(int row, const QUuid& messageId, ChatLogModel::Delivery delivery);

    void onUdpMessage(const Message& message, const QHostAddress& from);
    void onTcpConnected(int connectionId);
    void onTcpDisconnected(int connectionId);
    void onTcpMessage(int connectionId, const Message& message);
    void receiveImage(int connectionId, const Message& message);
    void finishImageTransfer(int connectionId, bool delivered);
    void logSystem(const QString& text);

    QString m_defaultName;
    QUuid m_ownId;
    QUuid m_activePeer;  // leer = An alle (Broadcast)
    quint16 m_requestedUdpPort;
    quint16 m_requestedTcpPort;
    ProfileStore m_profile;
    HistoryStore m_history;
    ImageStore m_images;
    std::unique_ptr<QTemporaryDir> m_temporaryImages;  // nur ohne gespeicherten Verlauf

    UdpService* m_udp;
    TcpService* m_tcp;
    ChatLogModel m_chatLog;
    ChatSearchModel m_chatSearch;  // das zeigt QML an: m_chatLog, ggf. gefiltert
    PeerModel m_peers;
    QTimer m_announceTimer;

    QHash<QUuid, int> m_connectionByPeer;  // Peer -> offene TCP-Verbindung (wiederverwenden)
    QHash<int, QList<Message>> m_outbox;   // DMs, die auf Verbindungsaufbau warten
    QHash<QUuid, PendingDm> m_pending;     // DMs, die noch auf ihr Ack warten
    QHash<int, ImageTransfer> m_imageTransfers;  // Verbindung -> Bild, das darüber läuft
    QHash<QUuid, ImageStatus> m_imageStatus;     // messageId -> noch offene Empfänger
};
