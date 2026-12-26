#include "PeerModel.h"

PeerModel::PeerModel(int timeoutMs, QObject* parent)
    : QAbstractListModel(parent)
    , m_timeoutMs(timeoutMs)
{
    m_clock.start();
    // Ein gemeinsamer 1-s-Timer für alle Peers statt einem Timer pro Peer.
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

    const Peer& p = m_peers.at(index.row());
    switch (role) {
    case PeerIdRole:  return p.id.toString(QUuid::WithoutBraces);
    case NameRole:    return p.name;
    case StatusRole:  return p.status;
    case AddressRole: return p.address;
    case TcpPortRole: return p.tcpPort;
    case OnlineRole:  return p.online;
    case GenderRole:  return p.gender;
    case UnreadRole:  return p.unread;
    default:          return {};
    }
}

QHash<int, QByteArray> PeerModel::roleNames() const
{
    return {
        {PeerIdRole,  "peerId"},
        {NameRole,    "name"},
        {StatusRole,  "status"},
        {AddressRole, "address"},
        {TcpPortRole, "tcpPort"},
        {OnlineRole,  "online"},
        {GenderRole,  "gender"},
        {UnreadRole,  "unread"},
    };
}

void PeerModel::upsert(const QUuid& id, const QString& name, const QString& status,
                       const QString& address, quint16 tcpPort, const QString& gender)
{
    const qint64 now = m_clock.elapsed();
    const int row = indexOf(id);
    if (row < 0) {
        const int newRow = static_cast<int>(m_peers.size());
        beginInsertRows(QModelIndex(), newRow, newRow);
        m_peers.append({id, name, status, gender, address, tcpPort, now, true, 0});
        endInsertRows();
        return;
    }

    Peer& p = m_peers[row];
    p.lastSeenMs = now;
    // Nur neu zeichnen, wenn sich ein sichtbares Feld geändert hat (spart UI-Arbeit alle 3 s).
    const bool changed = p.name != name || p.status != status || p.gender != gender
                         || p.address != address || p.tcpPort != tcpPort || !p.online;
    if (changed) {
        p.name = name;
        p.status = status;
        p.gender = gender;
        p.address = address;
        p.tcpPort = tcpPort;
        p.online = true;
        notifyRow(row);
    }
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

QList<PeerModel::Peer> PeerModel::onlinePeers() const
{
    QList<Peer> result;
    for (const Peer& p : m_peers) {
        if (p.online)
            result.append(p);
    }
    return result;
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
        if (m_peers[row].online && now - m_peers[row].lastSeenMs > m_timeoutMs) {
            m_peers[row].online = false;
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
    emit dataChanged(index(row), index(row));
}
