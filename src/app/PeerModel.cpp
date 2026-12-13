#include "PeerModel.h"

PeerModel::PeerModel(int timeoutMs, QObject* parent)
    : QAbstractListModel(parent)
    , m_timeoutMs(timeoutMs)
{
    m_clock.start();
    // EIN Timer für alle Peers statt einem pro Peer: einfacher und reicht völlig.
    m_timer.setInterval(1000);
    connect(&m_timer, &QTimer::timeout, this, &PeerModel::checkTimeouts);
    m_timer.start();
}

int PeerModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_peers.size());
}

QVariant PeerModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_peers.size())
        return {};

    const Peer& peer = m_peers.at(index.row());
    switch (role) {
    case PeerIdRole:  return peer.id.toString(QUuid::WithoutBraces);
    case NameRole:    return peer.name;
    case StatusRole:  return peer.status;
    case AddressRole: return peer.address;
    case TcpPortRole: return peer.tcpPort;
    case OnlineRole:  return peer.online;
    case GenderRole:  return peer.gender;
    case UnreadRole:  return peer.unread;
    default:          return {};
    }
}

QHash<int, QByteArray> PeerModel::roleNames() const
{
    return {
        { PeerIdRole, "peerId" },
        { NameRole, "name" },
        { StatusRole, "status" },
        { AddressRole, "address" },
        { TcpPortRole, "tcpPort" },
        { OnlineRole, "online" },
        { GenderRole, "gender" },
        { UnreadRole, "unread" },
    };
}

void PeerModel::upsert(const QUuid& id, const QString& name, const QString& status,
    const QString& address, quint16 tcpPort, const QString& gender)
{
    int row = indexOf(id);
    if (row < 0) {
        row = static_cast<int>(m_peers.size());
        Peer peer;
        peer.id = id;
        beginInsertRows(QModelIndex(), row, row);
        m_peers.append(peer);
        endInsertRows();
    }

    Peer& peer = m_peers[row];
    peer.name = name;
    peer.status = status;
    peer.gender = gender;
    peer.address = address;
    peer.tcpPort = tcpPort;
    peer.lastSeenMs = m_clock.elapsed();
    peer.online = true;
    notifyRow(row);
}

void PeerModel::setOffline(const QUuid& id)
{
    const int row = indexOf(id);
    if (row >= 0 && m_peers.at(row).online) {
        m_peers[row].online = false;
        notifyRow(row);
    }
}

PeerModel::Peer PeerModel::peer(const QUuid& id) const
{
    const int row = indexOf(id);
    return row >= 0 ? m_peers.at(row) : Peer{};
}

void PeerModel::addUnread(const QUuid& id)
{
    const int row = indexOf(id);
    if (row >= 0) {
        ++m_peers[row].unread;
        notifyRow(row);
    }
}

void PeerModel::clearUnread(const QUuid& id)
{
    const int row = indexOf(id);
    if (row >= 0 && m_peers.at(row).unread != 0) {
        m_peers[row].unread = 0;
        notifyRow(row);
    }
}

void PeerModel::checkTimeouts()
{
    const qint64 now = m_clock.elapsed();
    for (int row = 0; row < m_peers.size(); ++row) {
        Peer& peer = m_peers[row];
        if (peer.online && now - peer.lastSeenMs > m_timeoutMs) {
            peer.online = false;
            notifyRow(row);
        }
    }
}

int PeerModel::indexOf(const QUuid& id) const
{
    for (int row = 0; row < m_peers.size(); ++row) {
        if (m_peers.at(row).id == id)
            return row;
    }
    return -1;
}

void PeerModel::notifyRow(int row)
{
    // Sagt der ListView: Diese eine Zeile hat sich geändert -> neu zeichnen.
    emit dataChanged(index(row), index(row));
}
