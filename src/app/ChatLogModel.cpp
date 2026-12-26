#include "ChatLogModel.h"

#include <QUrl>

int ChatLogModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_entries.size());
}

QVariant ChatLogModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_entries.size())
        return {};

    const Entry& e = m_entries.at(index.row());
    switch (role) {
    case TimeRole: {
        const QDateTime local = e.timestamp.toLocalTime();
        // Der Verlauf reicht Tage zurück: Ältere Nachrichten zeigen deshalb auch das Datum.
        return local.toString(local.date() == QDate::currentDate() ? "HH:mm" : "dd.MM. HH:mm");
    }
    case SenderNameRole:  return e.senderName;
    case MessageTextRole: return e.text;
    case ImageRole:       // QML lädt Bilder über eine file:-Adresse
        return e.imagePath.isEmpty() ? QUrl() : QUrl::fromLocalFile(e.imagePath);
    case OutgoingRole:    return e.outgoing;
    case ChannelRole:
        switch (e.channel) {
        case Channel::Broadcast: return QStringLiteral("Broadcast");
        case Channel::Direct:    return QStringLiteral("Direkt");
        case Channel::System:    return QStringLiteral("System");
        }
        return {};
    case DeliveryRole:
        switch (e.delivery) {
        case Delivery::None:      return QString();
        case Delivery::Pending:   return QStringLiteral("wird gesendet");
        case Delivery::Delivered: return QStringLiteral("zugestellt");
        case Delivery::Failed:    return QStringLiteral("nicht zugestellt");
        }
        return {};
    default:
        return {};
    }
}

QHash<int, QByteArray> ChatLogModel::roleNames() const
{
    // "messageText" statt "text", damit es im QML-Label nicht mit Label.text kollidiert.
    return {
        {TimeRole,        "time"},
        {SenderNameRole,  "senderName"},
        {MessageTextRole, "messageText"},
        {ChannelRole,     "channel"},
        {OutgoingRole,    "outgoing"},
        {DeliveryRole,    "delivery"},
        {ImageRole,       "imageSource"},
    };
}

int ChatLogModel::append(const Entry& entry)
{
    const int row = static_cast<int>(m_entries.size());
    beginInsertRows(QModelIndex(), row, row);
    m_entries.append(entry);
    endInsertRows();
    return row;
}

void ChatLogModel::setDelivery(int row, Delivery delivery)
{
    if (row < 0 || row >= m_entries.size())
        return;
    m_entries[row].delivery = delivery;
    emit dataChanged(index(row), index(row), {DeliveryRole});
}
