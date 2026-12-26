#pragma once

#include <QAbstractListModel>
#include <QDateTime>
#include <QList>
#include <QtQml/qqmlregistration.h>

// Chatverlauf als Listenmodell für die QML-ListView (inkl. DM-Zustellstatus).
class ChatLogModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("ChatLogModel wird vom ChatController bereitgestellt.")

public:
    enum class Channel { Broadcast, Direct, System };
    enum class Delivery { None, Pending, Delivered, Failed };

    struct Entry
    {
        QDateTime timestamp;
        QString senderName;
        QString text;
        Channel channel = Channel::System;
        bool outgoing = false;
        Delivery delivery = Delivery::None;
        QString imagePath = {};  // Datei des Bildes; leer bei Textnachrichten
    };

    enum Role {
        TimeRole = Qt::UserRole + 1,
        SenderNameRole,
        MessageTextRole,
        ChannelRole,
        OutgoingRole,
        DeliveryRole,
        ImageRole,
    };

    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    // Gibt die neue Zeilennummer zurück, damit der Zustellstatus später aktualisierbar ist.
    int append(const Entry& entry);
    void setDelivery(int row, Delivery delivery);

private:
    QList<Entry> m_entries;
};
