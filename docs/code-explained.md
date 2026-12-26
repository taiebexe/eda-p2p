# Der Code erklärt

Lesereihenfolge: von innen nach außen – erst die Daten (`core`), dann das Netzwerk,
dann die Brücke zu QML, zuletzt Start und Oberfläche.

---

## 0. C++/Qt-Grundlagen für Java- und Python-Leute

| Begriff | Java/Python-Vergleich | Im Projekt |
|---|---|---|
| `.h` + `.cpp` | Interface + Implementierung. Der Header sagt *was* es gibt, die `.cpp` *wie*. Andere Dateien inkludieren nur den Header. | jede Klasse |
| `#pragma once` | verhindert doppeltes Einbinden desselben Headers | jeder Header |
| `const QString&` | „übergib per Referenz, ändere nichts“ – spart Kopien, wie eine Java-Referenz, die man nicht verändern darf | fast alle Parameter |
| `std::optional<T>` | wie Javas `Optional<T>` / Pythons `T | None` | `Message::fromJson` |
| Zeiger `T*` | Referenz, die auch `nullptr` sein kann. Wer ihn löscht, muss geregelt sein. | Sockets, Services |
| **Parent-Child** | Qt-Speicherverwaltung: `new QUdpSocket(this)` → das Kind wird automatisch gelöscht, wenn der Parent stirbt. Deshalb steht nirgends `delete`. | alle QObjects |
| `Q_OBJECT` + moc | Makro, für das Qts *Meta-Object-Compiler* zusätzlichen Code erzeugt (Signale, Properties, Reflexion). CMake ruft moc automatisch auf (AUTOMOC). | jede QObject-Klasse |
| **Signal/Slot** | wie Listener/Observer: `connect(sender, &Sender::signal, receiver, &Receiver::slot)`. Der Sender kennt den Empfänger nicht. | überall |
| Lambda `[this, id](...) { ... }` | wie Java-Lambda / Python-`lambda`. In `[...]` steht, was „eingefangen“ wird. | TcpService, ChatController |
| Ereignisschleife | `app.exec()` läuft, bis das Fenster zu ist, und verteilt Ereignisse (Mausklick, „Daten am Socket“) an Slots. **Nie blockieren** (`waitFor…`, `sleep`), sonst friert die GUI ein. | main.cpp |

---

## 1. `src/core/Message.h` / `Message.cpp`

Datenstruktur einer Nachricht plus Umwandlung in JSON und zurück.

- `struct` statt `class`: nur öffentliche Daten, keine Logik zu verstecken.
- `toJson()` baut ein `QJsonObject` und serialisiert es **kompakt**.
- `fromJson()` prüft Feld für Feld (Version **2**, Typ, gültige `senderId` und `messageId`, gültiger
  Zeitstempel, payload ist Objekt) und gibt bei jedem Fehler `std::nullopt` zurück.
- Je Typ eine Fabrikfunktion: `makeAnnounce`, `makeText`, `makeHello`, `makeDm`, `makeImage`, `makeAck`, `makeBye`.
  Alle gehen über die Hilfsfunktion `create()`, die **jeder** Nachricht eine neue `messageId`
  (`QUuid::createUuid()`) und die aktuelle UTC-Zeit gibt – das kann so niemand vergessen.
- `text()`, `ackedId()`, `imageData()` und `toAll()` lesen Payload-Felder, damit die Feldnamen nur in `Message.cpp` stehen. `imageData()` prüft das Base64 streng und liefert bei Fehlern nichts.
- `MessageType::Dm` usw. als `inline const QString`: Tippfehler in Typnamen werden Compilerfehler.
- Alle Felder und Typen mit Beispielen: [protocol.md](protocol.md).

**Was du hier verstehen musst**
- Daten aus dem Netz sind **nicht vertrauenswürdig**. Deshalb liefert `fromJson` ein `optional`
  und prüft alles. Kein `throw`, kein Absturz bei Müll.
- Die Klasse kennt weder Sockets noch QML. Das macht sie im Unit-Test ohne Netzwerk prüfbar.
- Zeitstempel werden in **UTC** übertragen und erst in der Anzeige in Ortszeit umgerechnet.
- `payload` ist immer ein Objekt. Neue Nachrichtentypen (Profil, Bild) brauchen kein neues Außenformat.
- `v` (Version) erlaubt inkompatible Änderungen, ohne dass alte Programme Unsinn anzeigen. Genau das
  ist mit v2 passiert: `messageId` ist Pflicht, v1-Nachrichten werden verworfen.
- `senderId` = **wer** (pro Profil persistent in `QSettings`), `messageId` = **welche Nachricht**. Duplikate und Acks
  brauchen die zweite: Zwei gleiche Texte vom selben Peer sind trotzdem zwei Nachrichten.

---

## 2. `src/core/FrameCodec.h` / `FrameCodec.cpp`

Trennt den TCP-Bytestrom wieder in einzelne Nachrichten (Längenpräfix-Framing).

- `encode()`: 4-Byte-Header (Länge, Big Endian via `qToBigEndian`) + Nutzdaten.
- `append()`: hängt empfangene Bytes an einen internen Puffer.
- `next()`: liefert `Frame`, `NeedMoreData` oder `Error`. Der Header wird erst entfernt, wenn
  die ganze Nachricht da ist.
- `MaxFrameSize` (16 MiB) schützt vor kaputten Headern, die „4 GB folgen“ behaupten.

**Was du hier verstehen musst**
- TCP garantiert Reihenfolge und Vollständigkeit, aber **keine Nachrichtengrenzen**.
- Big Endian ist die „Netzwerk-Byte-Reihenfolge“. Ohne Umwandlung würden Rechner mit
  verschiedener CPU die Länge unterschiedlich lesen.
- `next()` muss **in einer Schleife** aufgerufen werden: Ein Paket kann mehrere Nachrichten enthalten.
- Die Klasse hat absichtlich keinen Socket. Der Test simuliert Stückelung und Verkleben
  (`tests/tst_framecodec.cpp`).

---

## 3. `src/network/UdpService.h` / `UdpService.cpp`

Broadcast-Chat: senden an alle, empfangen von allen.

- Konstruktor: legt `QUdpSocket` als Kind an, verbindet `readyRead` mit `onReadyRead`.
- `start(port)`: `bind(AnyIPv4, port, ShareAddress | ReuseAddressHint)`.
- `broadcastAddresses()`: fragt `QNetworkInterface` nach allen aktiven Netzwerkkarten und sammelt
  deren Broadcast-Adresse (z. B. `10.1.255.255` für das Netz `10.1.x.x/16`).
- `sendBroadcast()`: `writeDatagram(data, adresse, port)` **für jede dieser Adressen**. Erfolg, wenn
  mindestens eine Karte klappt. Nur wenn gar keine Karte gefunden wird: `255.255.255.255`.
- `onReadyRead()`: `while (hasPendingDatagrams())` → `receiveDatagram()` → `fromJson` →
  eigene `senderId` verwerfen → schon gesehene `messageId` verwerfen → Signal `messageReceived`
  (mit Absenderadresse – daraus kennt der Controller die IP eines Peers).

**Was du hier verstehen musst**
- **ShareAddress | ReuseAddressHint** erlaubt mehreren Programmen denselben UDP-Port – nur so laufen
  zwei Instanzen auf einem PC, und beide erhalten jeden Broadcast.
- Der **eigene Broadcast kommt zurück**. Die IP hilft nicht (gleicher PC = gleiche IP), deshalb die QUuid.
- **while statt if** in `onReadyRead`: `readyRead` kommt einmal, auch wenn mehrere Datagramme warten.
- UDP braucht kein Framing (ein Datagramm = eine Nachricht), aber es gibt **keine Zustellgarantie**.
- `AnyIPv4`, weil es Broadcast nur bei IPv4 gibt. Die Größe ist auf 8 KB begrenzt, um IP-Fragmentierung zu vermeiden.
- **Warum nicht einfach 255.255.255.255?** Diese Adresse gehört zu keinem Netz; das Betriebssystem muss
  raten, über welche Karte sie geht. Auf unserem Mac kam dabei zeitweise *„No route to host“*
  („Unable to send a message“) – mal sekundenlang, mal über eine Minute. Die Broadcast-Adresse des
  konkreten Netzes (`10.1.255.255`) klappte in allen Versuchen. Windows schickt 255.255.255.255 außerdem
  nur über **eine** Karte, evtl. die falsche (VPN, VirtualBox).
- **Duplikate:** Wer zwei Netzwerkkarten hat, bekommt denselben Broadcast zweimal. Wir merken uns die
  letzten **500 `messageId`s**: `QSet` zum schnellen Nachschlagen, `QQueue`, um die älteste zu vergessen.
  So bleibt der Speicher begrenzt. Das gilt für alle UDP-Typen (announce, text, bye).
- UdpService kennt die Typen nicht – was ein announce bedeutet, entscheidet der Controller.

---

## 4. `src/network/TcpService.h` / `TcpService.cpp`

Server und Client in einem – das „Peer“ in Peer-to-Peer.

- `listen(port)`: `QTcpServer::listen(QHostAddress::Any, port)`. Port 0 = Betriebssystem wählt.
- `onNewConnection()`: `while (hasPendingConnections())` → `registerSocket()` → `peerConnected(id)`.
- `connectToPeer()`: neuer `QTcpSocket` → `registerSocket()` → `connectToHost()` + 5-s-`QTimer::singleShot` als Timeout. `connectToHost()` läuft dabei erst im nächsten Durchlauf der Ereignisschleife (`Qt::QueuedConnection`), damit der Aufrufer die ID schon kennt, wenn ein Sofortfehler wie „Network unreachable“ gemeldet wird.
- Intern speichert `m_connections` zu jeder `int`-ID ein `Connection{QTcpSocket*, FrameCodec}` (jeder Socket hat seinen eigenen Framing-Puffer).
- `send()`: `FrameCodec::encode(message.toJson())` → `write()` (blockiert nicht).
- `onReadyRead(id)`: `readAll()` → Codec → Schleife über `next()` → Signal `messageReceived(id, msg)`. Bei kaputtem Header wird die Verbindung abgebrochen.
- `onSocketError(id, error)`: `RemoteHostClosedError` ist normales Ende, keine Fehlermeldung. Bei fehlgeschlagenem Verbindungsaufbau kommt kein `disconnected()`, darum räumt der Fehler-Slot selbst auf.
- `removeConnection(id)`: löscht die ID aus der Tabelle, kappt Signale, ruft `deleteLater()` auf und sendet `peerDisconnected(id)` **genau einmal**.
- `disconnectPeer(id, abort)`: `abort = false` trennt sauber (`disconnectFromHost`), `abort = true` bricht eine tote Verbindung sofort ab (z. B. nach Ack-Timeout).
- Destruktor kappt alle Socket-Signale, damit beim Beenden kein Signal in ein halb zerstörtes Objekt läuft.

**Was du hier verstehen musst**
- Jede Instanz ist **gleichzeitig Server und Client**. Es gibt keine feste Server-Rolle.
- Jede Verbindung braucht **ihren eigenen `FrameCodec`-Puffer** – deshalb speichert `m_connections` Socket + Codec paarweise.
- Nach außen nur **IDs statt Zeiger**: Niemand kann ein schon gelöschtes Socket-Objekt benutzen.
- `connectToHost()` und `write()` **blockieren nicht** – Ergebnisse kommen als Signale, der Timeout über `QTimer::singleShot` mit `this` als Kontextobjekt.
- **`deleteLater()` statt `delete`**: Wir sind gerade in einem Signal genau dieses Sockets. Gelöscht wird erst im nächsten Durchlauf der Ereignisschleife.

---

## 5. `src/app/ChatLogModel.h` / `ChatLogModel.cpp`

Der Chatverlauf als Listenmodell für QML.

- Erbt von `QAbstractListModel`. Pflicht: `rowCount`, `data`, `roleNames`.
- Rollen (`time` als `HH:mm`, `senderName`, `messageText`, `channel`, `outgoing`, `delivery`, `imageSource`) erscheinen in
  QML als Eigenschaften im Delegate. `imageSource` ist die Datei-URL eines Bildes, sonst leer.
- `append()` umschließt das Einfügen mit `beginInsertRows`/`endInsertRows` und gibt die Zeilennummer zurück.
- `setDelivery(row, …)` ändert den Zustellstatus einer eigenen DM oder eines Bildes (*wird gesendet* → *zugestellt* /
  *nicht zugestellt*) und meldet das mit `dataChanged` – nur diese eine Blase wird neu gezeichnet.
- `QML_ELEMENT` + `QML_UNCREATABLE`: QML kennt den Typ, darf ihn aber nicht selbst erzeugen.

**Was du hier verstehen musst**
- Model/View: Das Modell hält Daten, die View (ListView) zeichnet sie. Das Modell **meldet Änderungen**,
  statt dass die View pollt.
- Ohne `beginInsertRows`/`endInsertRows` bemerkt die ListView neue Zeilen nicht (oder stürzt ab).
- Rolle heißt `messageText` statt `text`, weil `Label` schon eine Eigenschaft `text` hat.
- Beim Start füllt der Controller zuerst die gespeicherten Nachrichten aus `HistoryStore` ein.
- `time` zeigt bei Nachrichten von früheren Tagen auch das Datum (`dd.MM. HH:mm`).

---

## 6. `src/app/PeerModel.h` / `PeerModel.cpp`

Alle per `announce` gefundenen Peers, als Listenmodell für die Peer-Liste links.

- Ein Eintrag (`Peer`): `id` (senderId), `name`, `status`, `gender`, `address`, `tcpPort`, `lastSeenMs`, `online`, `unread`.
- `upsert()`: unbekannte ID → komplett gefüllte Zeile einfügen (`beginInsertRows`); bekannte → `lastSeenMs` aktualisieren und nur bei sichtbaren Änderungen `dataChanged` auslösen (sonst würde QML alle 3 s unnötig neu zeichnen).
- `setOffline()`: für `bye`. `peer(id)`: Kopie für `sendDirect` (Adresse + Port).
- `onlinePeers()`: die Empfänger, wenn ein Bild „An alle“ geht.
- `addUnread(id)` / `clearUnread(id)`: zählt ungelesene DMs hoch und setzt sie beim Anklicken auf 0 zurück; ein `announce` lässt `unread` unverändert.
- **Ein** `QTimer` (1 s) ruft `checkTimeouts()`: Wer länger als 10 s nichts gesendet hat, wird offline.
- Die Zeit misst ein `QElapsedTimer` (monoton), nicht die Uhrzeit.

**Was du hier verstehen musst**
- Schlüssel ist die **senderId**, nicht die IP – zwei Instanzen auf einem PC haben dieselbe IP.
- Peers werden nicht gelöscht, nur grau. Kommt wieder ein announce, sind sie wieder online.
- 10 s Timeout bei 3 s Intervall: Es dürfen **zwei** announces verloren gehen (UDP!), ohne dass
  der Peer fälschlich offline wird.
- Das Timeout ist ein Konstruktor-Parameter und `checkTimeouts()` öffentlich. So prüft
  `tst_peermodel.cpp` das Verhalten mit 100 ms in einem Bruchteil einer Sekunde.
- Monotone Zeit: Stellt jemand die Uhr um, gehen sonst alle Peers auf einmal offline (oder nie).

---

## 7. `src/app/ProfileStore.h` / `ProfileStore.cpp`

Öffentliches Profil (`peerId`, Name, Status, Geschlecht) – laden nach dem TCP-Start, schreiben bei *Save*.

- Kein QObject, nur eine kleine Klasse um `QSettings`.
- `load(defaultName, instanceKey)`: liest `peerId`, `name`, `status` und `gender` (über `Gender::normalize()` abgesichert). Gibt es noch keine `peerId`, wird sie einmalig erzeugt und sofort gespeichert – so bleibt derselbe Eintrag in der Peer-Liste nach einem Neustart erhalten.
- Ist `instanceKey` leer (automatischer Ausweich-Port oder `--tcp-port 0`), bleibt alles nur im Speicher mit einer frischen `peerId`. So kollidiert eine zweite Instanz ohne `--tcp-port` nie mit der ersten.
- `save()`: Werte merken und (falls `m_group` gesetzt) in `QSettings` schreiben.

**Was du hier verstehen musst**
- `QSettings` speichert dort, wo es das Betriebssystem vorsieht (macOS: `~/Library/Preferences`,
  Windows: Registry). Ort und Name ergeben sich aus Organisation + App-Name aus `main.cpp`.
- Die Gruppe heißt `profile-<TCP-Port>`: Mehrere Instanzen auf einem PC hätten sonst **ein** gemeinsames
  Profil und würden es sich gegenseitig überschreiben.

---

## 8. `src/app/HistoryStore.h` / `HistoryStore.cpp`

Der Verlauf in einer SQLite-Datei: speichern, Zustellstatus nachtragen, beim Start laden.

- Kein QObject, nur eine kleine Klasse um `QSqlDatabase` (Qt SQL, Treiber `QSQLITE`).
- Eine Datei pro TCP-Port (`history-<Port>.sqlite`) unter `QStandardPaths::AppDataLocation`, wie beim Profil.
  Mit Ausweich-Port wird nichts gespeichert.
- Eine Tabelle `messages` mit `messageId` als Primärschlüssel. Systemmeldungen werden nicht gespeichert.
- `open()` legt Datei und Tabelle an, `add()` speichert, `setDelivery()` trägt den Zustellstatus nach,
  `load()` liefert alle Nachrichten.

**Was du hier verstehen musst**
- Werte werden über Platzhalter (`?`) eingesetzt, nie in den SQL-Text geklebt. So kann eine Nachricht
  aus dem Netz keine SQL-Befehle einschleusen.
- Sortiert wird nach `rowid` (Reihenfolge des Speicherns), nicht nach Zeitstempel: Die Uhr des
  Absenders kann falsch gehen.
- War eine DM beim Beenden noch auf *wird gesendet*, liefert `load()` sie als *nicht zugestellt*.
- Bei Bildern steht nur der Dateipfad in der Spalte `imagePath`, nicht das Bild selbst. Ältere Verlaufsdateien bekommen die Spalte beim Öffnen per `ALTER TABLE`, der alte Verlauf bleibt erhalten.
- Lässt sich die Datei nicht öffnen, meldet die App das im Verlauf und läuft ohne Speichern weiter.
- Geschrieben wird direkt im GUI-Thread. Für einzelne Chatnachrichten ist das schnell genug.

---

## 9. `src/app/ImageStore.h` / `ImageStore.cpp`

Prüft Bilder und speichert sie als Dateien.

- `check(daten)`: höchstens 5 MB, Format am **Inhalt** erkannt (`QImageReader`: PNG, JPEG, GIF, BMP), höchstens 8000 Pixel Kantenlänge. Liefert die Dateiendung oder eine Fehlermeldung.
- `save(messageId, daten)`: prüft und schreibt nach `images-<TCP-Port>/<messageId>.<Endung>`. `QIODevice::NewOnly` überschreibt nie eine vorhandene Datei.
- Ohne gespeicherten Verlauf (Ausweich-Port) liegt der Ordner in einem `QTemporaryDir`.

**Was du hier verstehen musst**
- Die Daten kommen aus dem Netz. Endung und Name bestimmt deshalb nie der Absender: die Endung folgt aus dem Inhalt, der Name aus der geprüften UUID. So kann niemand in fremde Ordner schreiben.
- `reader.size()` liest nur den Dateikopf. Ein kleines Bild mit riesigen Maßen wird abgelehnt, bevor es Speicher belegt.
- Im Verlauf steht nur der Pfad. Die Datenbank bleibt klein, und QML lädt das Bild direkt aus der Datei.

---

## 10. `src/app/ChatSearchModel.h` / `ChatSearchModel.cpp`

Die Suche: eine gefilterte Sicht auf den Verlauf.

- Erbt von `QSortFilterProxyModel`. Quelle ist das `ChatLogModel`, die ListView zeigt das Such-Modell.
- Property `query`: der Suchbegriff aus dem Feld in `Main.qml`, ohne Leerzeichen am Rand.
- `filterAcceptsRow()` entscheidet je Zeile: ohne Suchbegriff alles, sonst nur Chatnachrichten, deren Text
  oder Absender den Begriff enthält. Systemmeldungen sind beim Suchen ausgeblendet.
- `setFilterFixedString()` stößt das erneute Filtern an.

**Was du hier verstehen musst**
- Ein Proxy-Modell kopiert keine Daten. Es reicht nur die passenden Zeilen der Quelle durch, auch neue
  Nachrichten und Änderungen am Zustellstatus.
- Gesucht wird im Speicher, nicht in SQLite: Beim Start ist ohnehin alles geladen, und `LIKE` in SQLite
  ignoriert Groß- und Kleinschreibung nur bei ASCII, also nicht bei „Ä“ und „ä“.
- Ohne geöffnete Verlaufsdatei (Ausweich-Port) funktioniert die Suche genauso.

---

## 11. `src/app/ChatController.h` / `ChatController.cpp`

Die Brücke zwischen QML und Netzwerk – hier steckt die Protokoll-Logik.

- Erzeugt die eigene `QUuid`, besitzt `UdpService`, `TcpService`, `ChatLogModel`, `ChatSearchModel`, `PeerModel`, `ProfileStore`, `HistoryStore`, `ImageStore`.
- `Q_PROPERTY`s: `displayName`, `status`, `gender`, `udpPort`, `tcpPort`, `activePeerId`, `activePeerName`, `localAddresses`, `peers`, `chatSearch`.
- `Q_INVOKABLE`: `saveProfile`, `setActivePeer(peerId)`, `sendMessage(text)`, `sendImage(file)`.
- `start()`: öffnet **zuerst** den TCP-Port (belegt → Port 0), lädt dann `ProfileStore` passend zum echten Port, setzt `m_ownId` in `UdpService`, öffnet UDP, sendet sofort `announce`, dann alle 3 s per `QTimer`.
- Bei `announce` mit geänderter IP oder geändertem TCP-Port bricht der Controller eine alte TCP-Verbindung zu diesem Peer sofort ab, damit die nächste DM die neue Adresse nutzt.
- `openHistory()`: läuft in `start()` vor den Startmeldungen und füllt `ChatLogModel` mit dem gespeicherten Verlauf.
- Jede Chatnachricht läuft über `addMessage()` (anzeigen und speichern), jede Statusänderung über `setDelivery()`.
- `saveProfile()`: speichern, `profileChanged`, **sofort** `announce`.
- `setActivePeer()`: merkt sich das Ziel (`""` = Broadcast) und setzt das Ungelesen-Badge auf 0. Benennt sich der gewählte Peer per `announce` um, meldet der Controller `activePeerChanged`, sodass auch die Eingabezeile sofort den neuen Namen zeigt.
- `sendMessage()`: ruft je nach aktivem Ziel `sendBroadcast()` (UDP) oder `sendDirect()` (TCP) auf.
- `sendDirect()`: Verlaufseintrag „wird gesendet“ → offene Verbindung zum Peer wiederverwenden oder
  neu aufbauen → senden bzw. in die **Outbox**, bis die Verbindung steht → 5-s-Timer starten. Läuft der Timer ab, wird die DM „nicht zugestellt“ und die tote Verbindung sofort abgebrochen (`abort = true`), damit die nächste DM frisch verbindet.
- TCP verbunden: `hello` senden, Outbox leeren. `hello` empfangen: Verbindung dem Peer zuordnen.
  `dm` empfangen: Verlauf, ggf. `addUnread()` (wenn Absender nicht aktiv), sofort `ack`. `ack` empfangen: „zugestellt“.
- TCP getrennt (auch: Aufbau gescheitert): alle offenen DMs dieser Verbindung → „nicht zugestellt“.
- `sendImage()`: höchstens 5 MB + 1 Byte lesen → Empfänger bestimmen (gewählter Peer oder `onlinePeers()`) → `ImageStore` prüft und speichert die eigene Kopie → Verlaufseintrag „wird gesendet“ → je Empfänger eine **eigene** TCP-Verbindung und ein 60-s-Timer.
- `receiveImage()`: prüfen und speichern, anzeigen, `ack`. Ungültiges Bild → ohne `ack` trennen.
- `finishImageTransfer()`: zählt die offenen Empfänger herunter. Erst beim letzten steht fest: „zugestellt“ oder „nicht zugestellt“ samt Namen.
- Destruktor: `bye` senden.

**Was du hier verstehen musst**
- Drei kleine Tabellen tragen den DM-Zustand: `m_connectionByPeer` (Peer → Verbindung),
  `m_outbox` (Verbindung → wartende DMs), `m_pending` (messageId → Zeile im Verlauf + Verbindung).
- Der Controller ist die **einzige Quelle der Wahrheit** für das aktive Ziel – QML speichert keinen eigenen Kopie-Zustand mehr.
- Der 5-s-Timer prüft nur `m_pending.find(id)`: Kam das ack schon, ist der Eintrag weg und nichts passiert.
- Für Bilder gibt es zwei weitere Tabellen: `m_imageTransfers` (Verbindung → Nachricht und Empfängername) und `m_imageStatus` (messageId → offene und fehlgeschlagene Empfänger).
- Eine Bild-Verbindung sendet kein `hello` und steht nie in `m_connectionByPeer`. Sonst würde die nächste DM hinter bis zu 5 MB warten, nach 5 s als fehlgeschlagen gelten und die Verbindung samt Bild abbrechen.
- Eine abgebrochene Verbindung ist **kein Sonderfall**, nur ein Signal: aufräumen, DMs als fehlgeschlagen
  markieren. Die nächste DM baut eine neue Verbindung auf.
- QML sieht nur **Properties** (mit `NOTIFY`-Signal) und **`Q_INVOKABLE`**-Methoden. Die Services bleiben
  reine Transportschicht und kennen weder QML noch die Modelle.
- Eigene Broadcasts trägt der Controller selbst in den Verlauf ein (das UDP-Echo wird ja gefiltert).

---

## 12. `src/main.cpp`

Startpunkt.

- Setzt Organisation + App-Name (bestimmt, wo `QSettings` und der Verlauf gespeichert werden).
- `QCommandLineParser` liest `--name` (Standard: Benutzername aus `USER`/`USERNAME`), `--udp-port`,
  `--tcp-port` (mit `--help`).
- Erzeugt `ChatController`, ruft `start()`.
- `QQmlApplicationEngine` + `setInitialProperties({{"controller", …}})` + `loadFromModule("EdaP2P", "Main")`.
- `objectCreationFailed` → Programm mit Fehlercode beenden.

**Was du hier verstehen musst**
- **Reihenfolge der Variablen = umgekehrte Zerstörungsreihenfolge**. Controller vor Engine → Engine
  stirbt zuerst, QML greift nie auf einen gelöschten Controller zu.
- `setInitialProperties` + `required property` in QML ist der Qt-6-Weg. Das ältere
  `setContextProperty` ist ein globaler, untypisierter Name, den qmllint nicht prüfen kann.
- `app.exec()` startet die Ereignisschleife. Ab hier passiert alles über Signale.

---

## 13. `qml/Main.qml`

Die Oberfläche – deklarativ, ohne Logik (`pragma ComponentBehavior: Bound`, 0 `qmllint`-Warnungen).

- `required property ChatController controller` – wird aus C++ gesetzt.
- `import QtQuick.Controls.Material`: fester **Material-Stil**, damit die App auf Windows, macOS und Linux
  gleich aussieht. In `main.cpp` wird die kompakte Desktop-Variante `Dense` gewählt.
- Aufbau: zweispaltig – links App-Kopf, *An alle (Broadcast)*, *Peers im LAN* aus dem
  `PeerModel` (Initialen-Avatar mit grünem/grauem Online-Punkt, Name, `gender`-Kapsel, oranges Ungelesen-Badge, Status) und unten das eigene Profil mit *Profil …*; rechts Gesprächskopf inkl. IP-/Port-Badges, Verlauf und eine einheitliche Eingabeleiste.
- Farbpalette passt sich automatisch an den Hell- und Dunkelmodus des Betriebssystems an (`isDark` über `Material.background.hslLightness`).
- Ziel: Klick auf einen Peer ruft `controller.setActivePeer(peerId)` auf, *An alle (Broadcast)* übergibt `""`.
  `send()` ruft `controller.sendMessage(messageInput.text)` auf.
- Suchfeld über dem Verlauf: Jede Eingabe setzt `controller.chatSearch.query`. `Strg+F` springt hinein,
  `Esc` oder „×“ leeren es. Auch `send()` leert es, damit die eigene Nachricht sichtbar ist.
- *Bild …* öffnet einen `FileDialog` (`QtQuick.Dialogs`); `onAccepted` ruft `controller.sendImage(selectedFile)` auf.
- Vorschaubild mit fester Höhe: `sourceSize` verkleinert schon beim Laden, `autoTransform` dreht Handyfotos richtig. Ein Klick öffnet die Großansicht (`Popup`).
- Profil-Dialog: `Dialog` mit drei Feldern (Name, Status, Geschlecht); `onAboutToShow` füllt die aktuellen Werte ein,
  *Save* ist nur aktiv, wenn ein Name eingetragen ist; *Cancel* verwirft Änderungen.
- Eigene DMs zeigen rechts unten neben der Uhrzeit den Zustellstatus (`✓ zugestellt`, **rot** bei `! nicht zugestellt`).
- Verlauf als **Sprechblasen**: eigene getönt rechts, fremde links mit grünem (UDP) bzw. orangem (TCP) Farbstreifen,
  Systemmeldungen als ruhige Kapsel mittig.
- `textFormat: Text.PlainText`: Text aus dem Netz wird **nie als HTML** interpretiert.

**Was du hier verstehen musst**
- **Bindungen**: `text: controller.tcpPort` oder `controller.activePeerName` aktualisieren sich von selbst, sobald das `NOTIFY`-Signal kommt.
- `enabled: messageInput.text.trim().length > 0` ist ebenfalls eine Bindung –
  der Senden-Button schaltet sich von selbst ein und aus.
- Das Ziel ist die **senderId**, kein Listenplatz. Ändert sich die Liste, landet eine DM trotzdem
  nie beim falschen Empfänger.
- Die `required property`-Namen im Delegate entsprechen den `roleNames()` der Modelle.
- Die Breite einer Sprechblase misst `TextMetrics` (Textbreite ohne Umbruch). `implicitWidth` des Labels
  wäre nach dem Umbruch schon die umgebrochene Breite → Blase zu schmal.
- QML-Datei = was man sieht. C++ = was passiert. Netzwerkcode in QML wäre schwer zu testen.
- `PlainText` ist eine Sicherheitsentscheidung: Sonst könnte jemand im LAN HTML/Links einschleusen.

---

## 14. `CMakeLists.txt` und `CMakePresets.json`

- `p2pcore` (statische Bibliothek) ← `eda-p2p` (App) und `tst_*` (Tests).
- `tst_peermodel` kompiliert `PeerModel.cpp` direkt mit (es liegt in `src/app`, nicht in `p2pcore`) und
  linkt `Qt6::Qml` nur für den Header von `QML_ELEMENT` – keine Grafik nötig.
- `tst_historystore` kompiliert genauso `HistoryStore.cpp` und `ChatLogModel.cpp` mit und linkt `Qt6::Sql`.
- `tst_chatsearch` kompiliert `ChatSearchModel.cpp` und `ChatLogModel.cpp` mit.
- `tst_imagestore` kompiliert `ImageStore.cpp` mit. `tst_controller` kompiliert den Controller mit allen App-Klassen, ohne `Main.qml`.
- `qt_standard_project_setup(REQUIRES 6.5)` schaltet AUTOMOC ein und setzt Qt-6-Standards.
- `qt_add_qml_module` packt `Main.qml` + C++-Typen mit `QML_ELEMENT` in das Modul `EdaP2P`.
- Presets: eine gemeinsame Konfiguration für Visual Studio, Qt Creator und die Kommandozeile.
  Der Qt-Pfad kommt aus `QTDIR`, damit keine persönlichen Pfade im Repo landen.

**Warum CMake statt nur `.vcxproj`?**
- `.vcxproj` gibt es nur in Visual Studio unter Windows. Die App muss aber auf macOS und Linux bauen.
- CMake ist **Qts offizielles Build-System** seit Qt 6 (qmake ist nur noch Legacy).
- Eine Quelle der Wahrheit: Jedes Teammitglied nutzt die IDE seiner Wahl (VS, Qt Creator, CLion, VS Code).
- Textdatei, gut in Git zu diffen und zu mergen. `.vcxproj` ist XML voller GUIDs und erzeugt Merge-Konflikte.
- Tests (`ctest`) und später CI (GitHub Actions) laufen ohne IDE.

---

## 15. Tests

| Datei | Prüft |
|---|---|
| `tst_message.cpp` | Rundreise JSON (inkl. Umlaute/Emoji), alle Text-Nachrichtentypen + `gender`-Normalisierung, Bild (alle Byte-Werte, Ziel, kaputtes Base64), neue `messageId` je Nachricht, UTC-Format, 13 Arten ungültiger Eingaben (u. a. fehlende `messageId`, Version 1 und 3) – datengetrieben. |
| `tst_framecodec.cpp` | Header-Format, Byte-für-Byte-Empfang, mehrere Frames in einem Stück, zu großer Header. |
| `tst_network.cpp` | Echte Sockets: TCP in beide Richtungen, 5 schnelle Nachrichten, Trennen ohne Fehler, sofortiger Abbruch (`abort`), abgelehnte Verbindung, sofortiger Verbindungsfehler wird erst nach Rückgabe der ID gemeldet, UDP-Broadcast an andere aber nicht an sich selbst, doppelt ankommender Broadcast (gleiche `messageId`) wird nur einmal gemeldet, 5-MB-Bild über TCP. |
| `tst_peermodel.cpp` | announce legt an / aktualisiert (keine Doppelzeile, kein unnötiges `dataChanged` bei unverändertem announce), `gender`, offline nach Timeout (100 ms), bye → offline, erneutes announce → wieder online, Ungelesen-Zähler (hochzählen, zurücksetzen, bleibt bei announce erhalten, unbekannter Peer ignoriert), `onlinePeers()` ohne offline Peers. |
| `tst_historystore.cpp` | Nachrichten überstehen Schließen und Öffnen (inkl. Umlaute, Emoji, SQL-artiger Text), „wird gesendet“ → „nicht zugestellt“, keine doppelte `messageId`, leere Felder, Reihenfolge, kaputte Datei, Datum bei älteren Nachrichten, Bildpfad, alte Datenbank ohne `imagePath`. |
| `tst_chatsearch.cpp` | Suche ohne Rücksicht auf Groß-/Kleinschreibung (auch Umlaute), Absender und Empfänger, ausgeblendete Systemmeldungen, Leerzeichen am Rand, neue Nachrichten und Zustellstatus bei aktiver Suche. |
| `tst_imagestore.cpp` | PNG, JPEG, GIF, BMP, Grenze bei genau 5 MB, fremde Formate, riesige Maße, nie überschreiben. |
| `tst_controller.cpp` | Echter Controller gegen nachgestellte Peers auf localhost: Bild an alle (DM läuft getrennt), unerreichbarer Peer wird genannt, nichts ohne Peer oder bei zu großer Datei, Empfang mit `ack`, ungültiges Bild ohne `ack`. |

Die UDP-Tests **überspringen** sich (SKIP statt FAIL), wenn das System keinen Broadcast erlaubt –
etwa ohne Netzwerk oder wenn eine Firewall ihn blockiert.
