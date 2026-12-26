// Unit-Test für den gespeicherten Verlauf: Was vor dem Schließen da war, muss nach dem
// erneuten Öffnen wieder da sein. Jeder Test nutzt eine eigene Datei in einem Temp-Ordner.
#include "HistoryStore.h"

#include <QFile>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

using Channel = ChatLogModel::Channel;
using Delivery = ChatLogModel::Delivery;

class TestHistoryStore : public QObject
{
    Q_OBJECT

private slots:
    void messagesSurviveReopen();
    void pendingBecomesFailedAfterRestart();
    void sameMessageIdIsStoredOnce();
    void emptyNameAndTextAreStored();
    void orderIsArrivalNotTimestamp();
    void brokenFileIsReported();
    void olderMessagesShowDate();
    void imagePathSurvivesReopen();
    void oldHistoryGetsImageColumn();
    void imageEntryHasFileUrl();
};

namespace {
ChatLogModel::Entry message(const QString& sender, const QString& text,
                            Channel channel = Channel::Broadcast, bool outgoing = false,
                            Delivery delivery = Delivery::None)
{
    return {QDateTime::currentDateTimeUtc(), sender, text, channel, outgoing, delivery};
}
} // namespace

void TestHistoryStore::messagesSurviveReopen()
{
    QTemporaryDir dir;
    const QString file = dir.filePath(QStringLiteral("history.sqlite"));

    const auto broadcast = message(QStringLiteral("Anna"), QStringLiteral("Hallo alle"),
                                   Channel::Broadcast, true);
    // Umlaute, Emoji und etwas, das wie SQL aussieht, müssen unverändert bleiben.
    const auto received = message(QStringLiteral("Ben"),
                                  QStringLiteral("Grüße 🚀 '); DROP TABLE messages; --"),
                                  Channel::Direct);
    const auto sent = message(QStringLiteral("Anna → Ben"), QStringLiteral("Mensa?"),
                              Channel::Direct, true, Delivery::Pending);
    const QUuid sentId = QUuid::createUuid();
    {
        HistoryStore store;
        QVERIFY2(store.open(file), qPrintable(store.errorString()));
        QVERIFY(store.add(QUuid::createUuid(), broadcast));
        QVERIFY(store.add(QUuid::createUuid(), received));
        QVERIFY(store.add(sentId, sent));
        QVERIFY(store.setDelivery(sentId, Delivery::Delivered));  // das Ack kam an
    }  // Destruktor schließt die Datei – wie beim Beenden der App

    HistoryStore store;
    QVERIFY(store.open(file));
    const auto entries = store.load();
    QCOMPARE(entries.size(), 3);

    QCOMPARE(entries[0].timestamp, broadcast.timestamp);
    QCOMPARE(entries[0].senderName, broadcast.senderName);
    QCOMPARE(entries[0].text, broadcast.text);
    QVERIFY(entries[0].channel == Channel::Broadcast);
    QVERIFY(entries[0].outgoing);
    QVERIFY(entries[0].delivery == Delivery::None);

    QCOMPARE(entries[1].text, received.text);
    QVERIFY(entries[1].channel == Channel::Direct);
    QVERIFY(!entries[1].outgoing);

    QCOMPARE(entries[2].senderName, sent.senderName);
    QVERIFY(entries[2].delivery == Delivery::Delivered);
}

void TestHistoryStore::pendingBecomesFailedAfterRestart()
{
    QTemporaryDir dir;
    const QString file = dir.filePath(QStringLiteral("history.sqlite"));
    {
        HistoryStore store;
        QVERIFY(store.open(file));
        QVERIFY(store.add(QUuid::createUuid(), message(QStringLiteral("Anna → Ben"),
                                                       QStringLiteral("noch unterwegs"),
                                                       Channel::Direct, true, Delivery::Pending)));
    }
    HistoryStore store;
    QVERIFY(store.open(file));
    QCOMPARE(store.load().size(), 1);
    QVERIFY(store.load().constFirst().delivery == Delivery::Failed);
}

void TestHistoryStore::sameMessageIdIsStoredOnce()
{
    QTemporaryDir dir;
    HistoryStore store;
    QVERIFY(store.open(dir.filePath(QStringLiteral("history.sqlite"))));

    const QUuid id = QUuid::createUuid();
    const auto entry = message(QStringLiteral("Ben"), QStringLiteral("einmal"));
    QVERIFY(store.add(id, entry));
    QVERIFY(store.add(id, entry));
    QCOMPARE(store.load().size(), 1);
}

void TestHistoryStore::emptyNameAndTextAreStored()
{
    // Fremde Clients können Felder weglassen -> leere (null) Strings.
    QTemporaryDir dir;
    HistoryStore store;
    QVERIFY(store.open(dir.filePath(QStringLiteral("history.sqlite"))));
    QVERIFY2(store.add(QUuid::createUuid(), message(QString(), QString())),
             qPrintable(store.errorString()));
    QCOMPARE(store.load().size(), 1);
}

void TestHistoryStore::orderIsArrivalNotTimestamp()
{
    QTemporaryDir dir;
    HistoryStore store;
    QVERIFY(store.open(dir.filePath(QStringLiteral("history.sqlite"))));

    auto first = message(QStringLiteral("Ben"), QStringLiteral("zuerst"));
    auto second = message(QStringLiteral("Cem"), QStringLiteral("danach"));
    second.timestamp = first.timestamp.addSecs(-3600);  // Cems Uhr geht eine Stunde nach
    QVERIFY(store.add(QUuid::createUuid(), first));
    QVERIFY(store.add(QUuid::createUuid(), second));

    const auto entries = store.load();
    QCOMPARE(entries.size(), 2);
    QCOMPARE(entries[0].text, QStringLiteral("zuerst"));
    QCOMPARE(entries[1].text, QStringLiteral("danach"));
}

void TestHistoryStore::brokenFileIsReported()
{
    QTemporaryDir dir;
    const QString file = dir.filePath(QStringLiteral("history.sqlite"));
    QFile garbage(file);
    QVERIFY(garbage.open(QIODevice::WriteOnly));
    garbage.write(QByteArray(4096, 'x'));
    garbage.close();

    HistoryStore store;
    QVERIFY(!store.open(file));
    QVERIFY(!store.errorString().isEmpty());
    QVERIFY(!store.isOpen());
    // Die App läuft ohne Verlauf weiter.
    QVERIFY(store.add(QUuid::createUuid(), message(QStringLiteral("Ben"), QStringLiteral("x"))));
    QVERIFY(store.load().isEmpty());
}

void TestHistoryStore::olderMessagesShowDate()
{
    ChatLogModel model;
    auto entry = message(QStringLiteral("Ben"), QStringLiteral("Hallo"));
    model.append(entry);
    entry.timestamp = entry.timestamp.addDays(-2);
    model.append(entry);

    QCOMPARE(model.data(model.index(0), ChatLogModel::TimeRole).toString().size(), 5);  // HH:mm
    QCOMPARE(model.data(model.index(1), ChatLogModel::TimeRole).toString(),
             entry.timestamp.toLocalTime().toString(QStringLiteral("dd.MM. HH:mm")));
}

void TestHistoryStore::imagePathSurvivesReopen()
{
    QTemporaryDir dir;
    const QString file = dir.filePath(QStringLiteral("history.sqlite"));
    auto image = message(QStringLiteral("Ben"), QString());
    image.imagePath = dir.filePath(QStringLiteral("bild.png"));
    {
        HistoryStore store;
        QVERIFY(store.open(file));
        QVERIFY(store.add(QUuid::createUuid(), image));
    }
    HistoryStore store;
    QVERIFY(store.open(file));
    QCOMPARE(store.load().size(), 1);
    QCOMPARE(store.load().constFirst().imagePath, image.imagePath);
}

void TestHistoryStore::oldHistoryGetsImageColumn()
{
    QTemporaryDir dir;
    const QString file = dir.filePath(QStringLiteral("history.sqlite"));
    {   // Eine Verlaufsdatei, wie sie die Version ohne Bilder angelegt hat.
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("alt"));
        db.setDatabaseName(file);
        QVERIFY(db.open());
        QSqlQuery query(db);
        QVERIFY(query.exec(QStringLiteral(
            "CREATE TABLE messages (messageId TEXT PRIMARY KEY, timestamp TEXT, senderName TEXT,"
            " text TEXT, channel INTEGER, outgoing INTEGER, delivery INTEGER)")));
        QVERIFY(query.exec(QStringLiteral(
            "INSERT INTO messages VALUES ('1', '2026-12-24T18:00:00.000Z', 'Ben', 'alt', 0, 0, 0)")));
    }
    QSqlDatabase::removeDatabase(QStringLiteral("alt"));

    HistoryStore store;
    QVERIFY2(store.open(file), qPrintable(store.errorString()));
    auto image = message(QStringLiteral("Ben"), QString());
    image.imagePath = dir.filePath(QStringLiteral("bild.png"));
    QVERIFY2(store.add(QUuid::createUuid(), image), qPrintable(store.errorString()));

    const auto entries = store.load();
    QCOMPARE(entries.size(), 2);
    QCOMPARE(entries[0].text, QStringLiteral("alt"));  // der alte Verlauf bleibt
    QVERIFY(entries[0].imagePath.isEmpty());
    QCOMPARE(entries[1].imagePath, image.imagePath);
}

void TestHistoryStore::imageEntryHasFileUrl()
{
    QTemporaryDir dir;
    ChatLogModel model;
    model.append(message(QStringLiteral("Ben"), QStringLiteral("nur Text")));
    auto image = message(QStringLiteral("Ben"), QString());
    image.imagePath = dir.filePath(QStringLiteral("mein bild.png"));  // mit Leerzeichen
    model.append(image);

    QVERIFY(model.data(model.index(0), ChatLogModel::ImageRole).toUrl().isEmpty());
    const QUrl url = model.data(model.index(1), ChatLogModel::ImageRole).toUrl();
    QVERIFY(url.isLocalFile());
    QCOMPARE(url.toLocalFile(), image.imagePath);
}

QTEST_GUILESS_MAIN(TestHistoryStore)
#include "tst_historystore.moc"
