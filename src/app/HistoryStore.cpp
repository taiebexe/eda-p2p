#include "HistoryStore.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QVariant>

bool HistoryStore::open(const QString& filePath)
{
    close();
    m_error.clear();
    // Eigener Name je Objekt: Qt verwaltet Datenbankverbindungen global über ihren Namen.
    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QUuid::createUuid().toString());
    m_db.setDatabaseName(filePath);
    if (!m_db.open()) {
        m_error = m_db.lastError().text();
        close();
        return false;
    }

    bool ready = false;
    {   // Eigener Block: query muss vor close() zerstört sein, sonst warnt Qt.
        QSqlQuery query(m_db);
        // messageId als Primärschlüssel: Dieselbe Nachricht wird nie doppelt gespeichert.
        ready = query.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS messages ("
            " messageId TEXT PRIMARY KEY,"
            " timestamp TEXT,"     // UTC im selben Format wie im Protokoll
            " senderName TEXT,"
            " text TEXT,"
            " channel INTEGER,"    // ChatLogModel::Channel
            " outgoing INTEGER,"
            " delivery INTEGER,"   // ChatLogModel::Delivery
            " imagePath TEXT)"));  // leer bei Textnachrichten
        // Ältere Verlaufsdateien kennen die Bildspalte nicht: nachrüsten, der Inhalt bleibt.
        if (ready && !m_db.record(QStringLiteral("messages")).contains(QStringLiteral("imagePath")))
            ready = query.exec(QStringLiteral("ALTER TABLE messages ADD COLUMN imagePath TEXT"));
        if (!ready)
            m_error = query.lastError().text();  // z. B. Datei ist keine Datenbank
    }
    if (!ready)
        close();
    return ready;
}

void HistoryStore::close()
{
    const QString connection = m_db.connectionName();
    if (connection.isEmpty())
        return;
    m_db.close();
    m_db = QSqlDatabase();  // letzte Referenz lösen, bevor die Verbindung entfernt wird
    QSqlDatabase::removeDatabase(connection);
}

bool HistoryStore::add(const QUuid& messageId, const ChatLogModel::Entry& entry)
{
    if (!isOpen())
        return true;

    QSqlQuery query(m_db);
    query.prepare(QStringLiteral(
        "INSERT OR IGNORE INTO messages"
        " (messageId, timestamp, senderName, text, channel, outgoing, delivery, imagePath)"
        " VALUES (?, ?, ?, ?, ?, ?, ?, ?)"));
    // Platzhalter statt Zusammenkleben: Text aus dem Netz wird so nie als SQL ausgeführt.
    query.addBindValue(messageId.toString(QUuid::WithoutBraces));
    query.addBindValue(entry.timestamp.toUTC().toString(Qt::ISODateWithMs));
    query.addBindValue(entry.senderName);
    query.addBindValue(entry.text);
    query.addBindValue(static_cast<int>(entry.channel));
    query.addBindValue(entry.outgoing);
    query.addBindValue(static_cast<int>(entry.delivery));
    query.addBindValue(entry.imagePath);
    return run(query);
}

bool HistoryStore::setDelivery(const QUuid& messageId, ChatLogModel::Delivery delivery)
{
    if (!isOpen())
        return true;

    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("UPDATE messages SET delivery = ? WHERE messageId = ?"));
    query.addBindValue(static_cast<int>(delivery));
    query.addBindValue(messageId.toString(QUuid::WithoutBraces));
    return run(query);
}

QList<ChatLogModel::Entry> HistoryStore::load() const
{
    QList<ChatLogModel::Entry> entries;
    if (!isOpen())
        return entries;

    QSqlQuery query(m_db);
    // Nach rowid (Reihenfolge des Speicherns) statt nach Zeitstempel: Der stammt vom
    // Rechner des Absenders, und dessen Uhr kann falsch gehen.
    query.exec(QStringLiteral(
        "SELECT timestamp, senderName, text, channel, outgoing, delivery, imagePath"
        " FROM messages ORDER BY rowid"));
    while (query.next()) {
        ChatLogModel::Entry entry;
        entry.timestamp  = QDateTime::fromString(query.value(0).toString(), Qt::ISODateWithMs);
        entry.senderName = query.value(1).toString();
        entry.text       = query.value(2).toString();
        entry.channel    = static_cast<ChatLogModel::Channel>(query.value(3).toInt());
        entry.outgoing   = query.value(4).toBool();
        entry.delivery   = static_cast<ChatLogModel::Delivery>(query.value(5).toInt());
        entry.imagePath  = query.value(6).toString();
        // Stand beim Beenden noch auf "wird gesendet": Ein Ack kommt jetzt nicht mehr.
        if (entry.delivery == ChatLogModel::Delivery::Pending)
            entry.delivery = ChatLogModel::Delivery::Failed;
        entries.append(entry);
    }
    return entries;
}

bool HistoryStore::run(QSqlQuery& query)
{
    if (query.exec())
        return true;
    m_error = query.lastError().text();
    return false;
}
