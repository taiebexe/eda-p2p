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
| Lambda `[this, id](...) { ... }` | wie Java-Lambda / Python-`lambda`. In `[...]` steht, was „eingefangen“ wird. | TcpService, PeerConnection |
| Ereignisschleife | `app.exec()` läuft, bis das Fenster zu ist, und verteilt Ereignisse (Mausklick, „Daten am Socket“) an Slots. **Nie blockieren** (`waitFor…`, `sleep`), sonst friert die GUI ein. | main.cpp |

---

## 1. `src/core/Message.h` / `Message.cpp`

Datenstruktur einer Nachricht plus Umwandlung in JSON und zurück.

- `struct` statt `class`: nur öffentliche Daten, keine Logik zu verstecken.
- `toJson()` baut ein `QJsonObject` und serialisiert es **kompakt**.
- `fromJson()` prüft Feld für Feld (Version **2**, Typ, gültige `senderId` und `messageId`, gültiger
  Zeitstempel, payload ist Objekt) und gibt bei jedem Fehler `std::nullopt` zurück.
- Je Typ eine Fabrikfunktion: `makeAnnounce`, `makeText`, `makeHello`, `makeDm`, `makeAck`, `makeBye`.
  Alle gehen über die Hilfsfunktion `create()`, die **jeder** Nachricht eine neue `messageId`
  (`QUuid::createUuid()`) und die aktuelle UTC-Zeit gibt – das kann so niemand vergessen.
- `text()` und `ackedId()` lesen Payload-Felder, damit die Feldnamen nur in `Message.cpp` stehen.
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
- `senderId` = **wer** (pro Programmstart), `messageId` = **welche Nachricht**. Duplikate und Acks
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

## 4. `src/network/PeerConnection.h` / `PeerConnection.cpp`

Eine einzelne TCP-Verbindung, egal ob ein- oder ausgehend.

- Übernimmt den `QTcpSocket` (`setParent(this)`) und verbindet `connected`, `readyRead`,
  `errorOccurred`, `disconnected`.
- `connectToHost()` startet den Aufbau und einen 5-s-`QTimer::singleShot` als Timeout.
- `send()`: `FrameCodec::encode(message.toJson())` → `write()`.
- `onReadyRead()`: `readAll()` → Codec → Schleife über `next()` → Signal pro Nachricht.
- `onSocketError()`: `RemoteHostClosedError` ist normales Ende, keine Fehlermeldung.
- `markClosed()`: sorgt dafür, dass `closed()` **genau einmal** kommt.

**Was du hier verstehen musst**
- Jede Verbindung braucht **ihren eigenen Puffer**. Deshalb eine Klasse pro Verbindung.
- `connectToHost()` und `write()` **blockieren nicht**. Ergebnisse kommen als Signale. Das ersetzt
  `waitForConnected()` und hält die GUI flüssig.
- Ein gescheiterter Verbindungsaufbau sendet **kein** `disconnected()` (es gab ja nie eine Verbindung).
  Deshalb wird der Zustand im Fehler-Slot geprüft.
- Das Lambda im Timer hat `this` als Kontextobjekt: Wird die Verbindung vorher gelöscht, läuft es nicht mehr.

---

## 5. `src/network/TcpService.h` / `TcpService.cpp`

Server und Client in einem – das „Peer“ in Peer-to-Peer.

- `listen(port)`: `QTcpServer::listen(QHostAddress::Any, port)`. Port 0 = Betriebssystem wählt.
- `onNewConnection()`: `while (hasPendingConnections())` → `nextPendingConnection()` → `PeerConnection`.
- `connectToPeer()`: neuer `QTcpSocket` → `PeerConnection` → `connectToHost()`.
- `addConnection()`: vergibt eine `int`-ID, reicht die Signale der Verbindung mit ID weiter.
- Bei `closed`: aus der Tabelle entfernen, `peerDisconnected` senden, `deleteLater()`.

**Was du hier verstehen musst**
- Jede Instanz ist **gleichzeitig Server und Client**. Es gibt keine feste Server-Rolle.
- Nach außen nur **IDs statt Zeiger**: Niemand kann ein schon gelöschtes Objekt benutzen.
- **`deleteLater()` statt `delete`**: Wir sind gerade in einem Signal genau dieses Objekts.
  Gelöscht wird, sobald die Ereignisschleife wieder dran ist.
- Lambdas „reichern“ Signale an (`[this, id]`), sodass der Controller `PeerConnection` gar nicht kennen muss.

---

## 6. `src/app/ChatLogModel.h` / `ChatLogModel.cpp`

Der Chatverlauf als Listenmodell für QML.

- Erbt von `QAbstractListModel`. Pflicht: `rowCount`, `data`, `roleNames`.
- Rollen (`time` als `HH:mm`, `senderName`, `messageText`, `channel`, `outgoing`, `delivery`) erscheinen in
  QML als Eigenschaften im Delegate.
- `append()` umschließt das Einfügen mit `beginInsertRows`/`endInsertRows` und gibt die Zeilennummer zurück.
- `setDelivery(row, …)` ändert den Zustellstatus einer eigenen DM (*wird gesendet* → *zugestellt* /
  *nicht zugestellt*) und meldet das mit `dataChanged` – nur diese eine Blase wird neu gezeichnet.
- `QML_ELEMENT` + `QML_UNCREATABLE`: QML kennt den Typ, darf ihn aber nicht selbst erzeugen.

**Was du hier verstehen musst**
- Model/View: Das Modell hält Daten, die View (ListView) zeichnet sie. Das Modell **meldet Änderungen**,
  statt dass die View pollt.
- Ohne `beginInsertRows`/`endInsertRows` bemerkt die ListView neue Zeilen nicht (oder stürzt ab).
- Rolle heißt `messageText` statt `text`, weil `Label` schon eine Eigenschaft `text` hat.
- Hier kann später der Verlauf (`HistoryStore`) beim Start alte Nachrichten einfüllen.

---

## 7. `src/app/PeerModel.h` / `PeerModel.cpp`

Alle per `announce` gefundenen Peers, als Listenmodell für die Peer-Liste links.

- Ein Eintrag (`Peer`): `id` (senderId), `name`, `status`, `address`, `tcpPort`, `lastSeenMs`, `online`.
- `upsert()`: unbekannte ID → neue Zeile (`beginInsertRows`), bekannte → Felder aktualisieren
  (`dataChanged`). In beiden Fällen `online = true` und `lastSeenMs` = jetzt.
- `setOffline()`: für `bye`. `peer(id)`: Kopie für `sendDirect` (Adresse + Port).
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

## 8. `src/app/ProfileStore.h` / `ProfileStore.cpp`

Öffentliches Profil (Name + Status) – lesen beim Start, schreiben bei *Save*.

- Kein QObject, nur eine kleine Klasse um `QSettings`.
- Konstruktor: `settings.value("name", defaultName)` – beim ersten Start gibt es noch nichts, dann gilt
  der Standardname (`--name` bzw. Benutzername).
- `save()`: Werte merken und in `QSettings` schreiben.

**Was du hier verstehen musst**
- `QSettings` speichert dort, wo es das Betriebssystem vorsieht (macOS: `~/Library/Preferences`,
  Windows: Registry). Ort und Name ergeben sich aus Organisation + App-Name aus `main.cpp`.
- Die Gruppe heißt `profile-<TCP-Port>`: Mehrere Instanzen auf einem PC hätten sonst **ein** gemeinsames
  Profil und würden es sich gegenseitig überschreiben.

---

## 9. `src/app/ChatController.h` / `ChatController.cpp`

Die Brücke zwischen QML und Netzwerk – hier steckt die Protokoll-Logik.

- Erzeugt die eigene `QUuid`, besitzt `UdpService`, `TcpService`, `ChatLogModel`, `PeerModel`, `ProfileStore`.
- `Q_PROPERTY`s: `displayName`, `status`, `udpPort`, `tcpPort`, `localAddresses`, `peers`, `chatLog`.
- `Q_INVOKABLE`: `saveProfile`, `sendBroadcast`, `sendDirect(peerId, text)`.
- `start()`: Ports öffnen (TCP belegt → Port 0), sofort `announce`, dann alle 3 s per `QTimer`.
- `saveProfile()`: speichern, `profileChanged`, **sofort** `announce`.
- UDP empfangen: `announce` → `PeerModel::upsert` (IP aus dem Datagramm), `bye` → offline, `text` → Verlauf.
- `sendDirect()`: Verlaufseintrag „wird gesendet“ → offene Verbindung zum Peer wiederverwenden oder
  neu aufbauen → senden bzw. in die **Outbox**, bis die Verbindung steht → 5-s-Timer starten.
- TCP verbunden: `hello` senden, Outbox leeren. `hello` empfangen: Verbindung dem Peer zuordnen.
  `dm` empfangen: Verlauf + sofort `ack`. `ack` empfangen: „zugestellt“.
- TCP getrennt (auch: Aufbau gescheitert): alle offenen DMs dieser Verbindung → „nicht zugestellt“.
- Destruktor: `bye` senden.

**Was du hier verstehen musst**
- Drei kleine Tabellen tragen den DM-Zustand: `m_connectionByPeer` (Peer → Verbindung),
  `m_outbox` (Verbindung → wartende DMs), `m_pending` (messageId → Zeile im Verlauf + Verbindung).
- Der 5-s-Timer prüft nur `m_pending.contains(id)`: Kam das ack schon, ist der Eintrag weg und nichts passiert.
  Ein Timer pro DM ist hier einfacher als einer für alle, und `this` als Kontext macht ihn sicher.
- Eine abgebrochene Verbindung ist **kein Sonderfall**, nur ein Signal: aufräumen, DMs als fehlgeschlagen
  markieren. Die nächste DM baut eine neue Verbindung auf. Deshalb kann sie die App nicht abstürzen lassen.
- QML sieht nur **Properties** (mit `NOTIFY`-Signal) und **`Q_INVOKABLE`**-Methoden. Die Services bleiben
  reine Transportschicht und kennen weder QML noch die Modelle.
- Eigene Nachrichten trägt der Controller selbst in den Verlauf ein (das UDP-Echo wird ja gefiltert).

---

## 10. `src/main.cpp`

Startpunkt.

- Setzt Organisation + App-Name (bestimmt, wo `QSettings` speichert).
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

## 11. `qml/Main.qml`

Die Oberfläche – deklarativ, ohne Logik.

- `required property ChatController controller` – wird aus C++ gesetzt.
- `import QtQuick.Controls.Material`: fester **Material-Stil**, damit die App auf Windows, macOS und Linux
  gleich aussieht. In `main.cpp` wird die kompakte Desktop-Variante `Dense` gewählt.
- Aufbau: Kopfzeile (Profil, *Profil …*, Meine IP, TCP-/UDP-Port) · links *Peers im LAN* aus dem
  `PeerModel` (Punkt grün/grau, Name, Status) · rechts der Verlauf · unten **ein** Eingabefeld.
- Ziel: Klick auf einen Peer setzt `targetPeerId`, *An alle (Broadcast)* setzt sie auf `""`.
  `send()` ruft je nach Ziel `sendBroadcast` oder `sendDirect(targetPeerId, …)`.
- Profil-Dialog: `Dialog` mit zwei Feldern; `onAboutToShow` füllt die aktuellen Werte ein,
  `onAccepted` ruft `saveProfile`. *Cancel* verwirft also Änderungen.
- Eigene DMs zeigen unter dem Kopf der Blase den Zustellstatus, **rot** bei „nicht zugestellt“.
- Verlauf als **Sprechblasen**: eigene rechts, fremde links, grün = an alle, orange = direkt,
  Systemmeldungen klein und grau in der Mitte.
- `textFormat: Text.PlainText`: Text aus dem Netz wird **nie als HTML** interpretiert.

**Was du hier verstehen musst**
- **Bindungen**: `text: controller.tcpPort` aktualisiert sich von selbst, sobald das `NOTIFY`-Signal kommt.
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

## 12. `CMakeLists.txt` und `CMakePresets.json`

- `p2pcore` (statische Bibliothek) ← `eda-p2p` (App) und `tst_*` (Tests).
- `tst_peermodel` kompiliert `PeerModel.cpp` direkt mit (es liegt in `src/app`, nicht in `p2pcore`) und
  linkt `Qt6::Qml` nur für den Header von `QML_ELEMENT` – keine Grafik nötig.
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

## 13. Tests

| Datei | Prüft |
|---|---|
| `tst_message.cpp` | Rundreise JSON (inkl. Umlaute/Emoji), alle 6 Typen, neue `messageId` je Nachricht, UTC-Format, 13 Arten ungültiger Eingaben (u. a. fehlende `messageId`, Version 1 und 3) – datengetrieben. |
| `tst_framecodec.cpp` | Header-Format, Byte-für-Byte-Empfang, mehrere Frames in einem Stück, zu großer Header. |
| `tst_network.cpp` | Echte Sockets: TCP in beide Richtungen, 5 schnelle Nachrichten, Trennen ohne Fehler, abgelehnte Verbindung, UDP-Broadcast an andere aber nicht an sich selbst, doppelt ankommender Broadcast (gleiche `messageId`) wird nur einmal gemeldet. |
| `tst_peermodel.cpp` | announce legt an / aktualisiert (keine Doppelzeile), offline nach Timeout (100 ms), bye → offline, erneutes announce → wieder online. |

Die UDP-Tests **überspringen** sich (SKIP statt FAIL), wenn das System keinen Broadcast erlaubt –
etwa ohne Netzwerk oder wenn eine Firewall ihn blockiert.
