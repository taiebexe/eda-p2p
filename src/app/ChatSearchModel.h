#pragma once

#include <QSortFilterProxyModel>
#include <QString>
#include <QtQml/qqmlregistration.h>

// Sicht auf den Chatverlauf für die Suche. Das ChatLogModel bleibt unverändert: Dieses Modell
// lässt nur die Zeilen durch, die zum Suchbegriff passen. Ohne Suchbegriff ist alles sichtbar.
class ChatSearchModel : public QSortFilterProxyModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("ChatSearchModel wird vom ChatController bereitgestellt.")

    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)

public:
    using QSortFilterProxyModel::QSortFilterProxyModel;

    QString query() const { return m_query; }
    void setQuery(const QString& newQuery);

signals:
    void queryChanged();

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override;

private:
    QString m_query;
};
