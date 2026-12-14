# Architektur

## Grundidee

**Netzwerk-Klassen kennen die Oberfläche nicht, und die Oberfläche fasst nie einen Socket an.**
Sie reden nur über Signale und Slots. Dadurch kann man Netzwerk-Code ohne GUI testen
und später Funktionen ergänzen, ohne Bestehendes umzubauen.

```
┌──────────────────────── qml/Main.qml ─────────────────────────┐
│ Kopf: Profil + „Profil …“-Dialog · links: Peers (● online)     │
│ rechts: Verlauf (+ Zustellstatus) · unten: [Text] Senden       │
└──────┬──────────────────────────────────▲─────────────────────┘
       │ Q_INVOKABLE: saveProfile,        │ Properties, Modelle
       │ setActivePeer, sendMessage       │
┌──────▼──────────────────────────────────┴─────────────────────┐
│ ChatController (src/app)                                       │
│   besitzt: ChatLogModel · PeerModel · ProfileStore (QSettings)  │
│   aktives Ziel · announce 3 s · Ack-Timeout 5 s · Outbox        │
└──────┬─────────────────────────────────┬──────────────────────┘
       │ Signale/Slots                   │ Signale/Slots
┌──────▼───────────────────┐    ┌────────▼─────────────────────┐
│ UdpService               │    │ TcpService                   │
│  QUdpSocket, Broadcast   │    │  QTcpServer (eingehend)      │
│  announce · text · bye   │    │  N × (QTcpSocket + Codec)    │
│  Dedup: 500 messageIds   │    │  hello · dm · ack            │
└──────┬───────────────────┘    └────────┬─────────────────────┘
       └────────── beide nutzen ─────────┴──► Message, FrameCodec (src/core)
```

| Klasse | Ordner | Aufgabe |
|---|---|---|
| `Message` | core | Datenstruktur + JSON hin/zurück. Kein QObject, kein Netzwerk → einfach testbar. |
| `FrameCodec` | core | Längenpräfix-Framing für TCP. Ohne Socket → testbar mit zerstückelten Daten. |
| `UdpService` | network | UDP-Port binden, Broadcast senden, empfangen, eigene Nachrichten (UUID) und Duplikate (messageId) verwerfen. |
| `TcpService` | network | Server (eingehend) + Client (ausgehend), verwaltet Verbindungen über int-IDs inkl. eigenem `FrameCodec`-Puffer, Timeout und Fehlerbehandlung. |
| `ChatLogModel` | app | Chatverlauf als `QAbstractListModel` für die QML-ListView, inkl. Zustellstatus. |
| `PeerModel` | app | Gefundene Peers (Schlüssel `senderId`) als Listenmodell inkl. `gender`, Ungelesen-Zähler und Offline-Timer (10 s). |
| `ProfileStore` | app | Anzeigename, Status und Geschlecht mit `QSettings` speichern/laden. |
| `ChatController` | app | Brücke zu QML: Properties (inkl. aktivem Ziel) + `Q_INVOKABLE`-Methoden; verdrahtet Services, announce, DMs mit Ack und Ungelesen-Badge. |
| `main.cpp` | src | Kommandozeile, Controller erzeugen, QML laden. |

### Bibliothek `p2pcore`
`core/` und `network/` werden zur statischen Bibliothek `p2pcore` gebaut. App **und** Tests linken
sie. Die Tests brauchen also kein QML, und nichts wird doppelt kompiliert.

## Zwei Instanzen auf einem PC

- **UDP:** Beide binden **denselben** Port (45454) mit `ShareAddress | ReuseAddressHint`.
  Der Port ist der gemeinsame „Kanal“. Ein Broadcast kommt auch beim Sender selbst an →
  Filter über `senderId` (QUuid). Die IP taugt nicht: beide Instanzen haben dieselbe.
- **TCP:** Zwei Programme können **nicht** auf demselben TCP-Port lauschen →
  jede Instanz bekommt ihren eigenen Port (`--tcp-port`). Ist er belegt, wählt die App
  automatisch einen freien (Port 0) und zeigt ihn an.

## Nachrichtenformat

Eine Nachricht = ein JSON-Objekt (UTF-8, kompakt). Felder, alle 6 Typen, Zeiten und
Beispiele stehen in **[protocol.md](protocol.md)**.

`Message::fromJson()` liefert `std::optional<Message>`: Fremde oder kaputte Pakete (jeder im LAN
kann an unseren Port senden) werden still verworfen statt das Programm abstürzen zu lassen.

## TCP-Framing

**UDP** behält Nachrichtengrenzen: ein `writeDatagram` = genau ein Datagramm beim Empfänger.

**TCP** ist ein **Bytestrom**. Sendet man A (50 Bytes) und B (80 Bytes), kann `readyRead` liefern:
130 Bytes auf einmal, oder 20 + 110 Bytes, oder jede andere Aufteilung.

Lösung: **Längenpräfix.** Vor jede Nachricht kommen 4 Bytes mit ihrer Länge (quint32, Big Endian):

```
[00 00 00 2A][42 Bytes JSON][00 00 00 10][16 Bytes JSON]…
```

| | Trennzeichen (`\n`) | **Längenpräfix (gewählt)** |
|---|---|---|
| Vorteil | im Debugger lesbar | funktioniert auch für Binärdaten (Bilder), kein Byte-für-Byte-Suchen |
| Nachteil | bricht bei Binärdaten | 4 Bytes Overhead |

Empfangsalgorithmus (`FrameCodec::next`, in einer Schleife aufgerufen):
1. Neue Bytes an den Puffer hängen.
2. Weniger als 4 Bytes? → warten.
3. Länge N lesen. N > 16 MiB → Müll/Angriff → Verbindung trennen.
4. Weniger als 4 + N Bytes? → warten (Header **nicht** entfernen).
5. Sonst Frame herausschneiden, aus dem Puffer löschen, weiter bei 2 –
   denn ein `readyRead` kann mehrere Nachrichten enthalten.

## Ablauf einer Direktnachricht

```
Ben                                              Anna
announce{tcpPort 50001} ◄──── UDP, alle 3 s ──── Anna
Klick auf „Anna“ → setActivePeer(annaId), sendMessage("Hi")
  keine offene Verbindung → connectToPeer(IP aus Datagramm, 50001)
  dm in Outbox, Chatlog: „wird gesendet“, 5-s-Timer
  connected ── hello{Ben} ──────────►            hello → Verbindung Ben merken
            ── dm{"Hi"} ────────────►            dm → Chatverlauf
            ◄──────────── ack{messageId}         sofort Ack über dieselbe Verbindung
Chatlog: „zugestellt“
```

Fehlerfälle: Kein Ack in 5 s, Verbindungsaufbau scheitert (abgelehnt, Timeout) oder Verbindung bricht ab
→ alle offenen DMs dieser Verbindung „nicht zugestellt“. Die App stürzt dabei nie ab: `TcpService`
meldet jedes Ende genau einmal per `peerDisconnected()` und räumt den Socket mit `deleteLater()` auf.
Bei einem Ack-Timeout bricht der Controller die tote Verbindung direkt ab, sodass die nächste DM eine
frische Verbindung aufbaut.

## Erweiterbarkeit (bewusst noch nicht gebaut)

| Feature | Wo es hingehört |
|---|---|
| Bilder | Neuer Typ `image` über **TCP** (Längenpräfix kann beliebige Größen bis 16 MiB). Per UDP ungeeignet: max. ~64 KB, Fragmentierung. |
| Verlauf | Neue Klasse `HistoryStore`, verbunden mit den vorhandenen Signalen; speichert unter `QStandardPaths::AppDataLocation`. Kann `ChatLogModel` beim Start füllen. |

Keine der Erweiterungen erfordert Änderungen an `UdpService`, `TcpService` oder am Außenformat.
