#pragma once

#include <QAbstractListModel>
#include <QElapsedTimer>
#include <QList>
#include <QTimer>
#include <QUuid>
#include <QtQml/qqmlregistration.h>

// Per "announce" gefundene Peers für die Peer-Liste links in QML.
// Schlüssel ist senderId (nicht die IP: zwei Instanzen auf einem PC teilen dieselbe).
// Ein QTimer prüft 1× pro Sekunde, ob ein Peer länger als timeoutMs stumm blieb -> offline.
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
        QString gender;   // male / female / other (oder leer)
        QString address;
        quint16 tcpPort = 0;
        qint64 lastSeenMs = 0;
        bool online = false;
        int unread = 0;   // ungelesene DMs (oranges Badge)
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

    // timeoutMs einstellbar, damit Unit-Tests nicht 10 s warten müssen.
    explicit PeerModel(int timeoutMs = DefaultTimeoutMs, QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void upsert(const QUuid& id, const QString& name, const QString& status,
                const QString& address, quint16 tcpPort, const QString& gender = {});
    void setOffline(const QUuid& id);
    Peer peer(const QUuid& id) const;
    QList<Peer> onlinePeers() const;

    void addUnread(const QUuid& id);
    void clearUnread(const QUuid& id);

    // Öffentlich, damit Tests Timeouts direkt ohne 1-s-Wartezeit prüfen können.
    void checkTimeouts();

private:
    int indexOf(const QUuid& id) const;
    void notifyRow(int row);

    QList<Peer> m_peers;
    int m_timeoutMs;
    QElapsedTimer m_clock;  // monoton: robust gegen verstellte Systemuhr
    QTimer m_timer;
};
