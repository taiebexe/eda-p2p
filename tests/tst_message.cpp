// Unit-Test für das Nachrichtenformat: Kodieren -> Dekodieren muss
// dieselbe Nachricht ergeben, und kaputte Eingaben müssen abgelehnt werden.
#include "core/Message.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>

class TestMessage : public QObject
{
    Q_OBJECT

private slots:
    void roundTripKeepsAllFields();
    void roundTripKeepsUmlautsAndEmoji();
    void encodesTimestampAsUtcIso();
    void everyMessageGetsNewMessageId();
    void allTypesRoundTrip();
    void imageKeepsBytesAndTarget();
    void brokenImageDataIsEmpty();
    void rejectsInvalidInput_data();
    void rejectsInvalidInput();
};

void TestMessage::roundTripKeepsAllFields()
{
    const QUuid id = QUuid::createUuid();
    const Message original = Message::makeText(id, QStringLiteral("Anna"), QStringLiteral("Hallo LAN"));

    const std::optional<Message> decoded = Message::fromJson(original.toJson());

    QVERIFY(decoded.has_value());
    QCOMPARE(decoded->type, MessageType::Text);
    QCOMPARE(decoded->senderId, id);
    QCOMPARE(decoded->senderName, QStringLiteral("Anna"));
    QCOMPARE(decoded->text(), QStringLiteral("Hallo LAN"));
    // Millisekunden bleiben erhalten (ISODateWithMs).
    QCOMPARE(decoded->timestamp, original.timestamp);
}

void TestMessage::roundTripKeepsUmlautsAndEmoji()
{
    const QString text = QStringLiteral("Grüße aus Köln – ß, € und 🚀");
    const Message original = Message::makeText(QUuid::createUuid(), QStringLiteral("Jürgen"), text);

    const std::optional<Message> decoded = Message::fromJson(original.toJson());

    QVERIFY(decoded.has_value());
    QCOMPARE(decoded->text(), text);
    QCOMPARE(decoded->senderName, QStringLiteral("Jürgen"));
}

void TestMessage::encodesTimestampAsUtcIso()
{
    Message message = Message::makeText(QUuid::createUuid(), QStringLiteral("A"), QStringLiteral("x"));
    message.timestamp = QDateTime(QDate(2026, 11, 10), QTime(9, 15, 2, 123), QTimeZone::UTC);

    const QJsonObject json = QJsonDocument::fromJson(message.toJson()).object();

    QCOMPARE(json.value(QStringLiteral("timestamp")).toString(), QStringLiteral("2026-11-10T09:15:02.123Z"));
    QCOMPARE(json.value(QStringLiteral("v")).toInt(), Message::ProtocolVersion);
}

void TestMessage::everyMessageGetsNewMessageId()
{
    const QUuid id = QUuid::createUuid();
    const Message a = Message::makeText(id, QStringLiteral("A"), QStringLiteral("x"));
    const Message b = Message::makeText(id, QStringLiteral("A"), QStringLiteral("x"));

    QVERIFY(!a.messageId.isNull());
    QVERIFY(a.messageId != b.messageId);  // gleicher Inhalt, trotzdem verschiedene Nachrichten
    QCOMPARE(Message::fromJson(a.toJson())->messageId, a.messageId);
}

void TestMessage::allTypesRoundTrip()
{
    const QUuid id = QUuid::createUuid();
    const QString name = QStringLiteral("Ben");

    const auto announce = Message::fromJson(
        Message::makeAnnounce(id, name, QStringLiteral("in der Mensa"), 50002, Gender::Female).toJson());
    QVERIFY(announce.has_value());
    QCOMPARE(announce->type, MessageType::Announce);
    QCOMPARE(announce->payload.value(QStringLiteral("name")).toString(), name);
    QCOMPARE(announce->payload.value(QStringLiteral("status")).toString(), QStringLiteral("in der Mensa"));
    QCOMPARE(announce->payload.value(QStringLiteral("gender")).toString(), Gender::Female);
    QCOMPARE(announce->payload.value(QStringLiteral("tcpPort")).toInt(), 50002);
    QCOMPARE(Gender::normalize(QStringLiteral("unbekannt")), Gender::Other);

    const auto hello = Message::fromJson(Message::makeHello(id, name).toJson());
    QVERIFY(hello.has_value());
    QCOMPARE(hello->payload.value(QStringLiteral("name")).toString(), name);

    const Message dm = Message::makeDm(id, name, QStringLiteral("psst"));
    const auto dmDecoded = Message::fromJson(dm.toJson());
    QVERIFY(dmDecoded.has_value());
    QCOMPARE(dmDecoded->type, MessageType::Dm);
    QCOMPARE(dmDecoded->text(), QStringLiteral("psst"));

    const auto ack = Message::fromJson(Message::makeAck(id, name, dm.messageId).toJson());
    QVERIFY(ack.has_value());
    QCOMPARE(ack->type, MessageType::Ack);
    QCOMPARE(ack->ackedId(), dm.messageId);

    const auto bye = Message::fromJson(Message::makeBye(id, name).toJson());
    QVERIFY(bye.has_value());
    QCOMPARE(bye->type, MessageType::Bye);
    QVERIFY(bye->payload.isEmpty());
}

// Datengetriebener Test: Jede Zeile ist ein eigener Fall mit Namen.
void TestMessage::rejectsInvalidInput_data()
{
    QTest::addColumn<QByteArray>("input");

    const QByteArray validId = QUuid::createUuid().toString(QUuid::WithoutBraces).toUtf8();
    const QByteArray ts = "\"2026-11-10T09:15:02.123Z\"";
    const QByteArray mid = '"' + QUuid::createUuid().toString(QUuid::WithoutBraces).toUtf8() + '"';
    auto build = [&](const QByteArray& v, const QByteArray& type, const QByteArray& id,
                     const QByteArray& timestamp, const QByteArray& payload,
                     const QByteArray& messageId) {
        QByteArray json = "{\"v\":" + v + ",\"type\":" + type + ",\"senderId\":" + id
                        + ",\"senderName\":\"A\",\"timestamp\":" + timestamp + ",\"payload\":" + payload;
        if (!messageId.isNull())
            json += ",\"messageId\":" + messageId;
        return json + "}";
    };
    const QByteArray sid = '"' + validId + '"';

    // Gegenprobe: Mit allen Feldern muss es klappen, sonst testen die Fälle unten nichts.
    QVERIFY(Message::fromJson(build("2", "\"text\"", sid, ts, "{}", mid)).has_value());

    QTest::newRow("leer") << QByteArray();
    QTest::newRow("kein JSON") << QByteArray("hallo");
    QTest::newRow("JSON-Array") << QByteArray("[1,2,3]");
    QTest::newRow("abgeschnitten") << QByteArray("{\"v\":2,\"type\":\"te");
    QTest::newRow("alte Version 1") << build("1", "\"text\"", sid, ts, "{}", mid);
    QTest::newRow("zukünftige Version 3") << build("3", "\"text\"", sid, ts, "{}", mid);
    QTest::newRow("Version fehlt") << QByteArray("{\"type\":\"text\"}");
    QTest::newRow("messageId fehlt") << build("2", "\"text\"", sid, ts, "{}", QByteArray());
    QTest::newRow("messageId ungültig") << build("2", "\"text\"", sid, ts, "{}", "\"xyz\"");
    QTest::newRow("Typ leer") << build("2", "\"\"", sid, ts, "{}", mid);
    QTest::newRow("ungültige ID") << build("2", "\"text\"", "\"abc\"", ts, "{}", mid);
    QTest::newRow("ungültiger Zeitstempel") << build("2", "\"text\"", sid, "\"gestern\"", "{}", mid);
    QTest::newRow("payload kein Objekt") << build("2", "\"text\"", sid, ts, "\"hi\"", mid);
}

void TestMessage::rejectsInvalidInput()
{
    QFETCH(QByteArray, input);
    QVERIFY(!Message::fromJson(input).has_value());
}

void TestMessage::imageKeepsBytesAndTarget()
{
    QByteArray bytes;
    for (int i = 0; i < 256; ++i)
        bytes.append(static_cast<char>(i));  // alle Byte-Werte, auch 0

    for (const bool toAll : {true, false}) {
        const Message original = Message::makeImage(QUuid::createUuid(), QStringLiteral("Anna"),
                                                    bytes, toAll);
        const auto decoded = Message::fromJson(original.toJson());
        QVERIFY(decoded.has_value());
        QCOMPARE(decoded->type, MessageType::Image);
        QCOMPARE(decoded->imageData(), bytes);
        QCOMPARE(decoded->toAll(), toAll);
    }
}

void TestMessage::brokenImageDataIsEmpty()
{
    Message message = Message::makeImage(QUuid::createUuid(), QStringLiteral("Anna"), "abc", true);
    message.payload.insert("data", "kein base64 !!!");
    QVERIFY(message.imageData().isEmpty());
    message.payload.remove("data");
    message.payload.remove("toAll");
    QVERIFY(message.imageData().isEmpty());
    QVERIFY(!message.toAll());  // ohne Angabe gilt ein Bild als privat
}

QTEST_APPLESS_MAIN(TestMessage)
#include "tst_message.moc"
