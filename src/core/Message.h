#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QJsonObject>
#include <QString>
#include <QUuid>

#include <optional>

// Nachrichtentypen als Konstanten statt verstreuter String-Literale:
// Ein Tippfehler wird so zum Compilerfehler statt zum stillen Protokollfehler.
namespace MessageType {
inline const QString Announce = QStringLiteral("announce");  // UDP: "ich bin da" + Profil, alle 3 s
inline const QString Text = QStringLiteral("text");          // UDP: Chattext an alle
inline const QString Hello = QStringLiteral("hello");        // TCP: erste Nachricht nach Verbindungsaufbau
inline const QString Dm = QStringLiteral("dm");              // TCP: Direktnachricht
inline const QString Ack = QStringLiteral("ack");            // TCP: Empfangsbestätigung für eine dm
inline const QString Bye = QStringLiteral("bye");            // UDP: "ich gehe" beim Beenden
}

// Eine Nachricht unseres Protokolls – reine Daten, kein Netzwerk, kein QObject.
// Deshalb kann sie kopiert, in Listen gespeichert und ohne Sockets getestet werden.
//
// Auf der Leitung (UTF-8, kompaktes JSON), Details in docs/protocol.md:
// {"v":2,"type":"text","senderId":"…","senderName":"Anna","messageId":"…",
//  "timestamp":"2026-12-15T09:15:02.123Z","payload":{"text":"Hallo"}}
struct Message
{
    // Protokollversion: Ändern wir das Format inkompatibel, erhöhen wir sie,
    // und alte Programme verwerfen die neuen Nachrichten sauber.
    // v2: messageId ist Pflicht (Duplikaterkennung, Ack).
    static constexpr int ProtocolVersion = 2;

    QString type;
    QUuid senderId;       // eindeutige Peer-ID (pro Programmstart neu)
    QString senderName;   // Anzeigename, frei wählbar, nicht eindeutig
    QUuid messageId;      // für jede Nachricht neu – Duplikate und Acks erkennt man daran
    QDateTime timestamp;  // immer UTC
    QJsonObject payload;  // typabhängiger Inhalt, z. B. {"text": "..."}

    // Serialisiert nach kompaktem JSON (UTF-8).
    QByteArray toJson() const;

    // Liest JSON ein. Liefert std::nullopt bei allem, was nicht exakt unserem
    // Format entspricht – Daten aus dem Netz sind nie vertrauenswürdig.
    static std::optional<Message> fromJson(const QByteArray& data);

    // Fabrikfunktionen: je Typ eine, damit die Payload-Felder nur hier stehen.
    static Message makeAnnounce(const QUuid& senderId, const QString& name, const QString& status,
                                quint16 tcpPort);
    static Message makeText(const QUuid& senderId, const QString& senderName, const QString& text);
    static Message makeHello(const QUuid& senderId, const QString& senderName);
    static Message makeDm(const QUuid& senderId, const QString& senderName, const QString& text);
    static Message makeAck(const QUuid& senderId, const QString& senderName, const QUuid& ackedId);
    static Message makeBye(const QUuid& senderId, const QString& senderName);

    // Bequemer Zugriff auf Payload-Felder.
    QString text() const;     // text, dm
    QUuid ackedId() const;    // ack
};
