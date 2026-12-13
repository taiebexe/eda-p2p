#pragma once

#include <QAbstractListModel>
#include <QElapsedTimer>
#include <QList>
#include <QTimer>
#include <QUuid>
#include <QtQml/qqmlregistration.h>

// Alle Peers, die sich per "announce" gemeldet haben – für die Peer-Liste in QML.
// Schlüssel ist die senderId (nicht die IP: zwei Instanzen auf einem PC haben dieselbe).
//
// Online/offline: Jeder Peer meldet sich alle 3 s. Ein QTimer prüft 1× pro
// Sekunde, wer sich länger als timeoutMs nicht gemeldet hat. Peers werden nicht
// gelöscht, sondern nur als offline markiert – meldet er sich wieder, ist er online.
class PeerModel : public QAbstractListModel
{
    Q_OBJECT
        QML_ELEMENT
        QML_UNCREATABLE("PeerModel wird vom ChatController bereitgestellt.")

public:
    static constexpr int DefaultTimeoutMs = 10000;

    struct Peer
    {
        QUuid id;
        QString name;
        QString status;
        QString gender;  // male / female / other (oder leer, wenn unbekannt)
        QString address;
        quint16 tcpPort = 0;
        qint64 lastSeenMs = 0;  // Zeitpunkt des letzten announce (m_clock)
        bool online = false;
        int unread = 0;  // empfangene dm, die noch niemand angeschaut hat (Badge in der Liste)
    };

    enum Role {
        PeerIdRole = Qt::UserRole + 1,
        NameRole,
        StatusRole,
        AddressRole,
        TcpPortRole,
        OnlineRole,
        GenderRole,
        UnreadRole,
    };

    // timeoutMs einstellbar, damit der Test nicht 10 s warten muss.
    explicit PeerModel(int timeoutMs = DefaultTimeoutMs, QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    // announce empfangen: neuen Peer anlegen oder vorhandenen aktualisieren.
    void upsert(const QUuid& id, const QString& name, const QString& status,
        const QString& address, quint16 tcpPort, const QString& gender = QString());
    // bye empfangen.
    void setOffline(const QUuid& id);
    // Kopie des Peers; unbekannt -> Peer mit leerer id.
    Peer peer(const QUuid& id) const;

    // Ungelesene Direktnachrichten: +1 pro empfangener dm, 0 sobald der Peer
    // angeklickt wird. Unbekannte Peers (noch kein announce) werden ignoriert –
    // ohne Zeile in der Liste gäbe es keinen Ort für das Badge.
    void addUnread(const QUuid& id);
    void clearUnread(const QUuid& id);

    // Wird vom Timer aufgerufen; öffentlich, damit der Test es direkt aufrufen kann.
    void checkTimeouts();

private:
    int indexOf(const QUuid& id) const;
    void notifyRow(int row);

    QList<Peer> m_peers;
    int m_timeoutMs;
    QElapsedTimer m_clock;  // monoton: springt nicht, wenn jemand die Uhr verstellt
    QTimer m_timer;
};
