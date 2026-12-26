#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QJsonObject>
#include <QString>
#include <QUuid>

#include <optional>

// Nachrichtentypen als Konstanten: Tippfehler werden Compilerfehler.
namespace MessageType {
    inline const QString Announce = QStringLiteral("announce");  // UDP: Profil + TCP-Port, alle 3 s
    inline const QString Text     = QStringLiteral("text");      // UDP: Chattext an alle
    inline const QString Bye      = QStringLiteral("bye");       // UDP: "ich gehe" beim Beenden
    inline const QString Hello    = QStringLiteral("hello");     // TCP: Vorstellung nach Verbindungsaufbau
    inline const QString Dm       = QStringLiteral("dm");        // TCP: Direktnachricht
    inline const QString Ack      = QStringLiteral("ack");       // TCP: Empfangsbestätigung für dm und image
    inline const QString Image    = QStringLiteral("image");     // TCP: Bild, an alle oder an einen Peer
}

namespace Gender {
    inline const QString Male   = QStringLiteral("male");
    inline const QString Female = QStringLiteral("female");
    inline const QString Other  = QStringLiteral("other");

    // Daten aus dem Netz sind nie vertrauenswürdig: alles andere wird zu "other".
    inline QString normalize(const QString& value)
    {
        return (value == Male || value == Female) ? value : Other;
    }
}

// Reine Datenstruktur für Protokoll v2 (kein QObject, kein Netzwerk -> ohne Sockets testbar).
// Format (UTF-8, kompaktes JSON), Details in docs/protocol.md:
// {"v":2,"type":"text","senderId":"…","senderName":"Anna","messageId":"…",
//  "timestamp":"2026-12-15T09:15:02.123Z","payload":{"text":"Hallo"}}
struct Message
{
    static constexpr int ProtocolVersion = 2;

    QString type;
    QUuid senderId;       // Peer-ID (pro Profil persistent in QSettings)
    QString senderName;   // Anzeigename (nicht eindeutig)
    QUuid messageId;      // pro Nachricht eindeutig (Duplikate & Ack)
    QDateTime timestamp;  // immer UTC
    QJsonObject payload;  // typabhängige Nutzdaten

    QByteArray toJson() const;
    // Liefert std::nullopt bei fremden oder ungültigen Paketen.
    static std::optional<Message> fromJson(const QByteArray& data);

    static Message makeAnnounce(const QUuid& senderId, const QString& name, const QString& status,
                                quint16 tcpPort, const QString& gender = Gender::Other);
    static Message makeText(const QUuid& senderId, const QString& senderName, const QString& text);
    static Message makeHello(const QUuid& senderId, const QString& senderName);
    static Message makeDm(const QUuid& senderId, const QString& senderName, const QString& text);
    static Message makeAck(const QUuid& senderId, const QString& senderName, const QUuid& ackedId);
    static Message makeBye(const QUuid& senderId, const QString& senderName);
    // toAll = true: Bild an alle (jeder Peer bekommt es einzeln), sonst an einen Peer.
    static Message makeImage(const QUuid& senderId, const QString& senderName,
                             const QByteArray& data, bool toAll);

    QString text() const;   // text, dm
    QUuid ackedId() const;  // ack
    QByteArray imageData() const;  // image; leer bei fehlendem oder kaputtem Base64
    bool toAll() const;            // image
};
