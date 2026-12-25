#pragma once

#include "ChatLogModel.h"

#include <QList>
#include <QSqlDatabase>
#include <QString>
#include <QUuid>

class QSqlQuery;

// Speichert Chatnachrichten in einer SQLite-Datei, damit der Verlauf einen Neustart überlebt.
// Systemmeldungen gehören nicht hinein: Sie gelten nur für den laufenden Start.
class HistoryStore
{
public:
    HistoryStore() = default;
    ~HistoryStore() { close(); }
    // Keine Kopien: Sie würden dieselbe Datenbankverbindung zweimal schließen.
    HistoryStore(const HistoryStore&) = delete;
    HistoryStore& operator=(const HistoryStore&) = delete;

    // Öffnet die Datei bzw. legt sie an. Bei false nennt errorString() den Grund.
    bool open(const QString& filePath);
    void close();
    bool isOpen() const { return m_db.isOpen(); }
    QString errorString() const { return m_error; }

    // Ohne geöffnete Datei tun beide nichts. false = Schreiben fehlgeschlagen.
    bool add(const QUuid& messageId, const ChatLogModel::Entry& entry);
    bool setDelivery(const QUuid& messageId, ChatLogModel::Delivery delivery);

    // Alle gespeicherten Nachrichten in der Reihenfolge, in der sie angezeigt wurden.
    QList<ChatLogModel::Entry> load() const;

private:
    bool run(QSqlQuery& query);

    QSqlDatabase m_db;
    QString m_error;
};
