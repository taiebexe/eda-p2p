#include "core/Message.h"

#include <QJsonDocument>
#include <QJsonParseError>

namespace {
QString uuidText(const QUuid& id)
{
    return id.toString(QUuid::WithoutBraces);
}

// Gemeinsamer Bauplan aller Fabrikfunktionen: neue messageId + aktuelle UTC-Zeit.
Message create(const QString& type, const QUuid& senderId, const QString& senderName,
               const QJsonObject& payload = {})
{
    return {type, senderId, senderName, QUuid::createUuid(),
            QDateTime::currentDateTimeUtc(), payload};
}
} // namespace

QByteArray Message::toJson() const
{
    const QJsonObject obj{
        {"v", ProtocolVersion},
        {"type", type},
        {"senderId", uuidText(senderId)},
        {"senderName", senderName},
        {"messageId", uuidText(messageId)},
        // ISO 8601 in UTC mit Millisekunden -> keine Zeitzonen-Verwirrung.
        {"timestamp", timestamp.toUTC().toString(Qt::ISODateWithMs)},
        {"payload", payload},
    };
    return QJsonDocument(obj).toJson(QJsonDocument::Compact);
}

std::optional<Message> Message::fromJson(const QByteArray& data)
{
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return std::nullopt;

    const QJsonObject obj = doc.object();
    if (obj.value("v").toInt(-1) != ProtocolVersion)
        return std::nullopt;

    Message msg;
    msg.type       = obj.value("type").toString();
    msg.senderId   = QUuid::fromString(obj.value("senderId").toString());
    msg.senderName = obj.value("senderName").toString();
    msg.messageId  = QUuid::fromString(obj.value("messageId").toString());
    msg.timestamp  = QDateTime::fromString(obj.value("timestamp").toString(), Qt::ISODateWithMs);

    const QJsonValue payload = obj.value("payload");
    if (msg.type.isEmpty() || msg.senderId.isNull() || msg.messageId.isNull()
        || !msg.timestamp.isValid() || !payload.isObject())
        return std::nullopt;

    msg.payload = payload.toObject();
    return msg;
}

Message Message::makeAnnounce(const QUuid& senderId, const QString& name, const QString& status,
                              quint16 tcpPort, const QString& gender)
{
    return create(MessageType::Announce, senderId, name, {
        {"name", name},
        {"status", status},
        {"gender", Gender::normalize(gender)},
        {"tcpPort", tcpPort},
    });
}

Message Message::makeText(const QUuid& senderId, const QString& senderName, const QString& text)
{
    return create(MessageType::Text, senderId, senderName, {{"text", text}});
}

Message Message::makeHello(const QUuid& senderId, const QString& senderName)
{
    return create(MessageType::Hello, senderId, senderName, {{"name", senderName}});
}

Message Message::makeDm(const QUuid& senderId, const QString& senderName, const QString& text)
{
    return create(MessageType::Dm, senderId, senderName, {{"text", text}});
}

Message Message::makeAck(const QUuid& senderId, const QString& senderName, const QUuid& ackedId)
{
    return create(MessageType::Ack, senderId, senderName, {{"messageId", uuidText(ackedId)}});
}

Message Message::makeBye(const QUuid& senderId, const QString& senderName)
{
    return create(MessageType::Bye, senderId, senderName);
}

Message Message::makeImage(const QUuid& senderId, const QString& senderName,
                           const QByteArray& data, bool toAll)
{
    // JSON kennt keine Binärdaten: Base64 macht die Datei etwa ein Drittel größer.
    return create(MessageType::Image, senderId, senderName,
                  {{"data", QString::fromLatin1(data.toBase64())}, {"toAll", toAll}});
}

QString Message::text() const
{
    return payload.value("text").toString();
}

QUuid Message::ackedId() const
{
    return QUuid::fromString(payload.value("messageId").toString());
}

QByteArray Message::imageData() const
{
    const auto result = QByteArray::fromBase64Encoding(
        payload.value("data").toString().toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
    return result ? result.decoded : QByteArray();
}

bool Message::toAll() const
{
    // Fehlt das Feld, gilt das Bild als privat: nie versehentlich "an alle" anzeigen.
    return payload.value("toAll").toBool();
}
