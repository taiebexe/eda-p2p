# Protokoll (Version 2)

Jede Nachricht ist **ein JSON-Objekt** (UTF-8, kompakt). Über UDP steckt es in genau einem
Datagramm, über TCP in einem Frame mit Längenpräfix (siehe unten). Code: `src/core/Message.*`.

## Umschlag (bei jeder Nachricht gleich)

| Feld | Typ | Bedeutung |
|---|---|---|
| `v` | Zahl | Protokollversion, aktuell **2**. Andere Versionen werden verworfen. |
| `type` | String | einer der 7 Typen unten |
| `senderId` | UUID | Peer-ID, pro Profil in `QSettings` gespeichert (bleibt nach Neustart gleich; bei Ausweich-Port einmalig neu). Eindeutig, auch bei gleicher IP. |
| `senderName` | String | Anzeigename (nicht eindeutig) |
| `messageId` | UUID | **für jede Nachricht neu**. Duplikaterkennung und Ack beziehen sich darauf. |
| `timestamp` | String | ISO 8601 in **UTC** mit Millisekunden, z. B. `2026-12-15T09:15:02.123Z` |
| `payload` | Objekt | typabhängiger Inhalt, **immer ein Objekt** (ggf. `{}`) |

`Message::fromJson()` lehnt ab: kein JSON-Objekt, falsche/fehlende Version, leerer Typ,
ungültige `senderId` oder `messageId`, ungültiger Zeitstempel, `payload` kein Objekt.
Unbekannte Typen werden vom Empfänger ignoriert.

## Nachrichtentypen

| Typ | Weg | Wann | `payload` |
|---|---|---|---|
| `announce` | UDP-Broadcast | alle **3 s** und sofort nach Profiländerung | `{name, status, gender, tcpPort}` |
| `text` | UDP-Broadcast | Chatnachricht an alle | `{text}` |
| `bye` | UDP-Broadcast | beim sauberen Beenden | `{}` |
| `hello` | TCP | sofort nach Verbindungsaufbau, von beiden Seiten (Ausnahme: [Bilder](#bilder)) | `{name}` |
| `dm` | TCP | Direktnachricht an einen Peer | `{text}` |
| `image` | TCP | Bild an einen Peer, bei „An alle“ an jeden einzeln | `{data, toAll}` |
| `ack` | TCP | Antwort des Empfängers auf **jede** `dm` und jedes angenommene `image` | `{messageId}` (die der bestätigten Nachricht) |

Die IP-Adresse eines Peers steht nicht im Paket: Der Empfänger nimmt die Absenderadresse
des UDP-Datagramms, den Port aus `tcpPort`.

### Profilfelder im `announce`

| Feld | Typ | Bedeutung |
|---|---|---|
| `name` | String | Anzeigename aus dem Profil |
| `status` | String | kurzer Status, höchstens **80 Zeichen** (wird beim Speichern gekürzt) |
| `gender` | String | genau einer der Werte `male`, `female`, `other` |
| `tcpPort` | Zahl | Port für Direktnachrichten (1–65535). Ohne gültigen Port wird das `announce` verworfen. |

`gender` wurde nachträglich ergänzt, ohne die Version zu erhöhen: Der Empfänger macht aus
jedem anderen Wert und aus einem **fehlenden** Feld `other` (`Gender::normalize` in
`src/core/Message.h`). So bleiben ältere Programme ohne das Feld kompatibel, und fremder Text
landet nie in der Peer-Liste.

## Bilder

| Feld im `payload` | Typ | Bedeutung |
|---|---|---|
| `data` | String | die Bilddatei unverändert, Base64-kodiert |
| `toAll` | Bool | `true` = „An alle“; `false` oder fehlend = privat an diesen Peer |

- **Warum TCP?** Ein UDP-Datagramm ist bei uns auf 8 KB begrenzt. „An alle“ bedeutet deshalb: je ein `image` an jeden Peer, der gerade online ist.
- **Eigene Verbindung je Bild und Empfänger.** Der Absender sendet darauf kein `hello` und nutzt sie nicht für `dm`, damit keine Textnachricht hinter einem Bild warten muss. Nach dem `ack` schließt er sie.
- **Der Empfänger prüft vor dem Speichern:** höchstens 5 MB (5 × 1024 × 1024 Bytes), Format am Inhalt erkannt (PNG, JPEG, GIF, BMP), höchstens 8000 Pixel Kantenlänge. Fällt die Prüfung durch, trennt er ohne `ack`.
- Ein Dateiname wird nicht übertragen. Der Empfänger benennt die Datei nach der `messageId`.
- Ein Programm ohne diesen Typ ignoriert das `image`. Beim Absender steht dann nach 60 s „nicht zugestellt“.

## TCP-Framing

TCP ist ein Bytestrom ohne Nachrichtengrenzen. Vor jedes JSON kommt seine Länge als
**4-Byte-Zahl, Big Endian** (quint32). Maximal **16 MiB** pro Frame; ein größerer Header
gilt als Müll → Verbindung wird getrennt. Code: `src/core/FrameCodec.*`.

```
[00 00 00 5A][90 Bytes JSON][00 00 00 61][97 Bytes JSON]…
```

## Zeiten

| Wert | Bedeutung |
|---|---|
| **3 s** | Abstand zwischen zwei `announce` |
| **10 s** | ohne `announce` → Peer gilt als offline (geprüft 1× pro Sekunde; `bye` → sofort offline) |
| **5 s** | ohne `ack` auf eine `dm` → „nicht zugestellt“ (ebenso bei Verbindungsfehler/-abbruch) |
| **60 s** | ohne `ack` auf ein `image` → „nicht zugestellt“ (Verbindungsaufbau: 5 s) |

## Duplikate

Wir senden Broadcasts über **jede** Netzwerkkarte. Wer mit zwei Karten im selben Netz hängt,
bekommt dieselbe Nachricht mehrfach. `UdpService` merkt sich die letzten **500 `messageId`s**
und verwirft Wiederholungen. Eigene Broadcasts (gleiche `senderId`) werden ebenfalls verworfen.

## Beispiele

Die Umschlagfelder sind bei allen Typen gleich, darum hier nur einmal ausgeschrieben.

```json
{"v":2,"type":"announce","senderId":"6f1c2a9e-1b2c-4d3e-9f00-112233445566","senderName":"Anna",
 "messageId":"0b7d9c1e-5a4f-4e2b-8c3d-aabbccddeeff","timestamp":"2026-12-15T09:15:00.000Z",
 "payload":{"name":"Anna","status":"In der Bibliothek","gender":"female","tcpPort":50001}}
```

| Typ | `payload` |
|---|---|
| `text` | `{"text":"Hallo zusammen"}` |
| `hello` | `{"name":"Anna"}` |
| `dm` | `{"text":"Kommst du mit in die Mensa?"}` |
| `image` | `{"data":"iVBORw0KGgo…","toAll":true}` |
| `ack` | `{"messageId":"<messageId der dm oder des image>"}` |
| `bye` | `{}` |

Vollständiges `ack`:

```json
{"v":2,"type":"ack","senderId":"9a8b7c6d-1111-2222-3333-444455556666","senderName":"Ben",
 "messageId":"c3d4e5f6-7777-8888-9999-000011112222","timestamp":"2026-12-15T09:15:03.250Z",
 "payload":{"messageId":"1e2f3a4b-aaaa-bbbb-cccc-ddddeeeeffff"}}
```
