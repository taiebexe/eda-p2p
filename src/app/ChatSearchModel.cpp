#include "ChatSearchModel.h"

#include "ChatLogModel.h"

void ChatSearchModel::setQuery(const QString& newQuery)
{
    // Leerzeichen am Rand zählen nicht: Ein einzelnes Leerzeichen ist noch keine Suche.
    const QString trimmed = newQuery.trimmed();
    if (trimmed == m_query)
        return;
    m_query = trimmed;
    // Stößt das erneute Filtern an. (invalidateFilter() ist ab Qt 6.13 veraltet, und den
    // Ersatz begin-/endFilterChange() gibt es in Qt 6.5 noch nicht.)
    setFilterFixedString(m_query);
    emit queryChanged();
}

bool ChatSearchModel::filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const
{
    if (m_query.isEmpty())
        return true;

    const QModelIndex index = sourceModel()->index(sourceRow, 0, sourceParent);
    // Systemmeldungen gehören nicht zum Verlauf und sind beim Suchen ausgeblendet.
    if (index.data(ChatLogModel::ChannelRole).toString() == QLatin1String("System"))
        return false;

    const auto contains = [&](ChatLogModel::Role role) {
        // CaseInsensitive gilt auch für Umlaute: "ärger" findet "Ärger".
        return index.data(role).toString().contains(m_query, Qt::CaseInsensitive);
    };
    return contains(ChatLogModel::MessageTextRole) || contains(ChatLogModel::SenderNameRole);
}
