#include "core/Message.h"

#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>

namespace {
    // Feldnamen an einer Stelle, damit toJson() und fromJson() garantiert
    // dieselben Schlüssel benutzen.
    const QString kVersion = QStringLiteral("v");
    const QString kType = QStringLiteral("type");
    const QString kSenderId = QStringLiteral("senderId");
    const QString kSenderName = QStringLiteral("senderName");
    const QString kMessageId = QStringLiteral("messageId");
    const QString kTimestamp = QStringLiteral("timestamp");
    const QString kPayload = QStringLiteral("payload");
    const QString kText = QStringLiteral("text");

    // Gemeinsamer Teil aller Fabrikfunktionen: neue messageId, aktuelle Zeit.
    Message create(const QString& type, const QUuid& senderId, const QString& senderName,
        const QJsonObject& payload)
    {
        Message message;
        message.type = type;
        message.senderId = senderId;
        message.senderName = senderName;
        message.messageId = QUuid::createUuid();
        message.timestamp = QDateTime::currentDateTimeUtc();
        message.payload = payload;
        return message;
    }

    QString uuidText(const QUuid& id)
    {
        // Ohne geschweifte Klammern: kürzer und in anderen Sprachen leichter zu lesen.
        return id.toString(QUuid::WithoutBraces);
    }
} // namespace

QByteArray Message::toJson() const
{
    const QJsonObject object{
        { kVersion, ProtocolVersion },
        { kType, type },
        { kSenderId, uuidText(senderId) },
        { kSenderName, senderName },
        { kMessageId, uuidText(messageId) },
        // ISO 8601 in UTC mit Millisekunden, z. B. "2026-11-10T09:15:02.123Z":
        // menschenlesbar, ohne Zeitzonen-Verwirrung und als Text sortierbar.
        { kTimestamp, timestamp.toUTC().toString(Qt::ISODateWithMs) },
        { kPayload, payload },
    };
    // Compact: keine Leerzeichen/Zeilenumbrüche -> kleinere UDP-Pakete.
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

std::optional<Message> Message::fromJson(const QByteArray& data)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
        return std::nullopt;

    const QJsonObject object = document.object();

    // Jede Prüfung schützt vor fremden oder kaputten Paketen: Jeder im LAN
    // kann an unseren Port senden, auch Programme, die uns nicht kennen.
    if (object.value(kVersion).toInt(-1) != ProtocolVersion)
        return std::nullopt;

    Message message;
    message.type = object.value(kType).toString();
    if (message.type.isEmpty())
        return std::nullopt;

    message.senderId = QUuid::fromString(object.value(kSenderId).toString());
    if (message.senderId.isNull())
        return std::nullopt;

    message.senderName = object.value(kSenderName).toString();

    message.messageId = QUuid::fromString(object.value(kMessageId).toString());
    if (message.messageId.isNull())
        return std::nullopt;

    message.timestamp = QDateTime::fromString(object.value(kTimestamp).toString(), Qt::ISODateWithMs);
    if (!message.timestamp.isValid())
        return std::nullopt;

    const QJsonValue payload = object.value(kPayload);
    if (!payload.isObject())
        return std::nullopt;
    message.payload = payload.toObject();

    return message;
}

Message Message::makeAnnounce(const QUuid& senderId, const QString& name, const QString& status,
    quint16 tcpPort, const QString& gender)
{
    return create(MessageType::Announce, senderId, name,
        { { QStringLiteral("name"), name },
         { QStringLiteral("status"), status },
         { QStringLiteral("gender"), Gender::normalize(gender) },
         { QStringLiteral("tcpPort"), tcpPort } });
}

Message Message::makeText(const QUuid& senderId, const QString& senderName, const QString& text)
{
    return create(MessageType::Text, senderId, senderName, { { kText, text } });
}

Message Message::makeHello(const QUuid& senderId, const QString& senderName)
{
    return create(MessageType::Hello, senderId, senderName, { { QStringLiteral("name"), senderName } });
}

Message Message::makeDm(const QUuid& senderId, const QString& senderName, const QString& text)
{
    return create(MessageType::Dm, senderId, senderName, { { kText, text } });
}

Message Message::makeAck(const QUuid& senderId, const QString& senderName, const QUuid& ackedId)
{
    return create(MessageType::Ack, senderId, senderName, { { kMessageId, uuidText(ackedId) } });
}

Message Message::makeBye(const QUuid& senderId, const QString& senderName)
{
    // Leeres Objekt statt fehlendem Feld: payload ist laut Format immer ein Objekt.
    return create(MessageType::Bye, senderId, senderName, {});
}

QString Message::text() const
{
    return payload.value(kText).toString();
}

QUuid Message::ackedId() const
{
    return QUuid::fromString(payload.value(kMessageId).toString());
}
