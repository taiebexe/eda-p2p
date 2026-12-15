# Präsentation Meilenstein 15.12.2026 (Aufgabenblatt 2)

> Die Fassung für den Meilenstein 10.11.2026 steht in der Git-Historie dieser Datei.

## 1. Was seit dem 10.11. dazugekommen ist

| 10.11. | **15.12.** |
|---|---|
| Peer per Hand verbinden: IP + Port eintippen | Peers finden sich **automatisch** (`announce` per UDP alle 3 s) |
| Name nur per `--name` | **Profil**: Name, Status, Geschlecht (male/female/other), gespeichert mit `QSettings` |
| Peer verschwindet nur bei Verbindungsabbruch | Peer-Liste mit **online/offline** (10 s ohne `announce` oder sofort bei `bye`) |
| Direktnachricht ohne Rückmeldung | **Empfangsbestätigung** (`ack`): *wird gesendet* → *zugestellt* / *nicht zugestellt* (5 s) |
| Neue Direktnachrichten leicht zu übersehen | **Badge** mit der Anzahl ungelesener Direktnachrichten neben dem Peer |
| Protokoll v1 | **Protokoll v2**: `messageId` in jeder Nachricht, Duplikaterkennung |
| 3 Testprogramme | 4 Testprogramme (neu: `tst_peermodel`) |

## 2. Entwicklungsumgebung

- Gemeinsames Build-System: **CMake + CMakePresets.json**, Qt wird über `QTDIR` gefunden.
  Jede/r nutzt die IDE der Wahl (Visual Studio 2022, Qt Creator, Kommandozeile).
- Mindestens **Qt 6.5** (`find_package(Qt6 6.5 ...)`). Im Team gebaut mit Qt 6.10 und 6.12.
- Plattformen: **Windows** (MSVC 2022) und **macOS** (Apple Clang). `ctest` → alle 4 Tests grün.

## 3. Architektur (1 Folie)

![EDA P2P Software-Architektur](architecture.svg)

- Drei Schichten: **QML** (Anzeige) → **ChatController** (Brücke + Zustand) → **UdpService / TcpService** (Netzwerk)
- Grundregel: Netzwerk kennt die Oberfläche nicht, die Oberfläche fasst keinen Socket an –
  alles über **Signale/Slots**, kein Blockieren, keine eigenen Threads
- `src/core/` + `src/network/` bilden die statische Bibliothek `p2pcore` (ohne GUI in `ctest` testbar)
- Neu in `src/app`: **PeerModel** (Peer-Liste mit Offline-Timer und Ungelesen-Zähler) und
  **ProfileStore** (persistentes Profil inkl. `peerId`)

## 4. Protokoll v2 (1 Folie)

- Jede Nachricht = **ein JSON-Objekt**: `v, type, senderId, senderName, messageId, timestamp, payload`
- 6 Typen:
  - UDP-Broadcast: `announce` (Profil + TCP-Port), `text` (an alle), `bye` (beim Beenden)
  - TCP: `hello` (nach Verbindungsaufbau), `dm` (Direktnachricht), `ack` (Bestätigung jeder `dm`)
- Zeiten: **3 s** announce · **10 s** bis offline · **5 s** bis „nicht zugestellt“
- TCP-Framing mit **4-Byte-Längenpräfix** (Big Endian, max. 16 MiB)
- Details und Beispiele: `docs/protocol.md`

## 5. Demo-Ablauf (ca. 5–7 Minuten)

Vorbereitung: zwei Laptops im **Handy-Hotspot**, App vorher einmal gestartet
(Firewall-/macOS-Dialog bestätigt), Schriftgröße groß, Benachrichtigungen aus.

1. **Laptop 1**: `--name Anna --tcp-port 50001` starten. Oben „Meine IP“ und Ports zeigen.
2. **Laptop 1**, zweite Instanz: `--name Ben --tcp-port 50002`.
   → Nach höchstens 3 s sehen sich beide links in der Peer-Liste (**grüner Punkt**), ohne IP einzutippen.
3. **Laptop 2**: `--name Cem --tcp-port 50001` → erscheint bei Anna und Ben, beide erscheinen bei Cem.
   Hinweis: TCP-Port muss nur **pro Rechner** verschieden sein.
4. **Profil**: Bei Anna *Profil …* → Status „In der Bibliothek“, Geschlecht wählen → *Save*.
   → Bei Ben und Cem ändert sich der Eintrag sofort (announce wird direkt nach dem Speichern gesendet).
5. **An alle**: Cem schreibt „Hallo zusammen“ an *An alle (Broadcast)* → bei allen **grün**, beim Absender
   nur **einmal** (eigener Broadcast wird über die `senderId` gefiltert).
6. **Direktnachricht + Badge**: Anna hat *An alle* gewählt. Ben klickt auf Anna, schreibt „Mensa?“ und
   „Um 12?“ → **orange**, Status *wird gesendet* → *zugestellt*. Bei Anna erscheint neben Ben ein
   **Badge „2“**. Anna klickt auf Ben → Badge verschwindet, Anna antwortet direkt.
7. **Neustart – Profil bleibt erhalten**: Anna schließt die App → bei Ben und Cem sofort **offline** (`bye`).
   Anna startet neu, **mit demselben** `--tcp-port 50001` → Name, Status und Geschlecht sind noch da
   (`QSettings`). Weil auch die `peerId` pro Profil gespeichert wird, wechselt **derselbe** Eintrag bei
   Ben und Cem nach höchstens 3 s wieder auf **grün** (kein doppelter Eintrag).
   Achtung: Mit einem anderen Port (oder automatischem Ausweich-Port) startet eine Instanz mit eigenem Profil und eigener ID.
8. **Fehlerfall 1 – sauber beenden**: Cem schließt die App → bei Anna und Ben sofort **offline** (`bye`).
9. **Fehlerfall 2 – nicht zugestellt**: Laptop 2 aus dem Hotspot nehmen (oder App hart beenden), Ben schickt
   Cem eine DM → nach 5 s **„nicht zugestellt“**, App läuft weiter. Ohne `bye` wird Cem nach 10 s offline.
10. Optional: `ctest` live – 4 Testprogramme grün.

**Plan B** (Netz geht nicht): Demo mit drei Instanzen auf einem Laptop
(`--tcp-port 50001/50002/50003`, Testplan Abschnitt 1).

## 6. Aufgabenverteilung im Team

| Mitglied | Schwerpunkte in Meilenstein 2 |
|---|---|
| **Taieb Bourbia** | Protokoll v2 (`messageId`, Dedup), Peer Discovery, `PeerModel`, `ProfileStore`, TCP-DMs mit `ack`, Refactoring (`PeerConnection` in `TcpService` integriert), Bugfixes, UI-Redesign, README |
| **Nouha Soua** | Badge für ungelesene Direktnachrichten inkl. Unit-Tests (PR #3), Protokoll- und Präsentationsdoku (`gender`, Neustart-Demo; PR #1 & #2) |
| **Mohammad Amin Daneshkhah** | `gender`-Feld im Profil und im `announce` (Normalisierung auf `male`/`female`/`other`), Basis aus Meilenstein 1 |

Zusammenarbeit über gemeinsames GitHub-Repository (Branches, Pull Requests, gemeinsame Code-Durchsprache anhand von `docs/code-explained.md`).

## 7. Aufgetretene Probleme und Lösungen

| Problem | Ursache | Lösung |
|---|---|---|
| Broadcast an `255.255.255.255` scheiterte unter macOS (*No route to host*) | Unspezifische Broadcast-Adresse; OS rät die Netzwerkkarte (unter Windows oft VPN/VirtualBox) | An die Subnetz-Broadcast-Adresse **jeder** aktiven IPv4-Karte senden (`QNetworkInterface`); Duplikate über die letzten 500 `messageId`s filtern |
| DMs nach WLAN-Abbruch dauerhaft fehlgeschlagen | Halb-offener TCP-Socket blieb nach 5-s-Ack-Timeout in `m_connectionByPeer` | Bei Ack-Timeout (und bei IP-/Port-Wechsel) tote Verbindung sofort mit `abort` schließen; nächste DM verbindet neu |
| Alter Peer-Name in der Eingabezeile nach Umbenennung | QML hielt eine eigene Kopie (`targetName`) getrennt vom Controller | `ChatController` ist einzige Quelle der Wahrheit (`activePeerId`, `activePeerName`, `sendMessage()`) |
| Doppelter Peer-Eintrag nach Neustart & Port-Kollision | `senderId` wurde bei jedem Start neu erzeugt; Profil wurde vor dem TCP-Port-Fallback geladen | `peerId` pro Profil in `QSettings` speichern; TCP zuerst binden, bei Ausweich-Port Profil nur im Speicher halten |
| Zwei Instanzen auf einem PC / Uni-WLAN (eduroam) | TCP-Port nicht teilbar; eduroam isoliert Clients und blockiert Broadcasts | UDP mit `ShareAddress \| ReuseAddressHint`; TCP über `--tcp-port` (+ Ausweich-Port `0`); Demo über Handy-Hotspot |

## 8. Wie wir KI genutzt haben

- KI-Assistenten als **Tutor und Pair-Programmer**: Architekturvorschlag, Code-Gerüst, Review/Refactoring, UI-Entwurf, Erklärungen und Dokumentation
- Vorgehen in Phasen: Plan → Code → Tests → Doku. Nach jeder Phase haben wir geprüft und selbst entschieden (z. B. **QML statt Widgets**, `PeerConnection` wieder in `TcpService` zusammenführen, Deutsch als Teamsprache)
- **Alles selbst gebaut, getestet und durchgesprochen**. Erklärungen in `docs/code-explained.md`
- Grenzen: KI sieht lokale Netzwerkprobleme (Firewall, Uni-WLAN) und visuelles Rendering erst, wenn man sie konkret misst bzw. prüft
- Erfahrungen:
  - **Korrigiert:** Der erste Vorschlag nutzte Qt Widgets. Weil der Kurs QML nutzt, haben wir umgestellt.
  - **Korrigiert:** Beim macOS-Broadcast-Fehler war die erste KI-Erklärung (fehlende Berechtigung) falsch; ein kleines Testprogramm zeigte `255.255.255.255` als Ursache.
  - **Gelernt:** Ein grüner Testlauf kann `SKIP`s verstecken (`ctest -V` prüfen), und eine plausible Erklärung zählt erst nach Messung.

## 9. Offene Fragen an den Betreuer

- Dürfen wir für Abgabe/Demo einen Handy-Hotspot nutzen, oder muss es im Uni-Netz laufen?
- Wie soll der lokale Verlauf gespeichert werden – JSON-Datei, SQLite (Qt SQL) oder egal?
- Gibt es Vorgaben zur Bildgröße beim Bildversand?
- Reicht „nicht zugestellt“ nach 5 s, oder sollen DMs automatisch erneut gesendet werden?

## 10. Nächste Schritte

1. **Bilder**: neuer Typ `image` über TCP (Längenpräfix ist schon binärfähig, bis 16 MiB)
2. **Verlauf**: `HistoryStore` speichert Nachrichten lokal (`QStandardPaths::AppDataLocation`)
   und füllt `ChatLogModel` beim Start
3. GitHub Actions: automatisch bauen + testen auf Windows, macOS, Linux

---

## 11. Mögliche Betreuerfragen

**1. Wie finden sich die Peers, ohne dass man eine IP eintippt?**
Jede Instanz sendet alle 3 s ein `announce` per UDP-Broadcast mit Name, Status, Geschlecht und TCP-Port.
Die IP steht nicht im Paket: Der Empfänger nimmt die Absenderadresse des Datagramms. `PeerModel` speichert
den Peer unter seiner `senderId`. Ein QTimer prüft jede Sekunde: 10 s ohne `announce` → offline.
Bei `bye` sofort offline.

**2. Woher weiß der Sender, dass eine Direktnachricht angekommen ist?**
Jede `dm` hat eine eigene `messageId`. Der Empfänger antwortet sofort über dieselbe TCP-Verbindung mit
einem `ack`, das diese `messageId` enthält. Der Sender startet beim Senden einen 5-s-Timer
(`QTimer::singleShot`). Kommt das `ack` vorher → *zugestellt*, sonst *nicht zugestellt*. Bricht die
Verbindung ab, werden alle offenen DMs dieser Verbindung sofort als *nicht zugestellt* markiert.

**3. Woher weiß der Empfänger bei TCP, wo eine Nachricht endet?**
TCP ist ein Bytestrom ohne Nachrichtengrenzen. Vor jeder Nachricht steht ihre Länge als 4-Byte-Zahl
(Big Endian). Der Empfänger puffert, bis Header und N Bytes da sind, und verarbeitet in einer Schleife,
weil ein `readyRead` mehrere Nachrichten enthalten kann. Längen über 16 MiB → Verbindung trennen.
Getestet in `tst_framecodec` (Byte für Byte und zusammengeklebt).

**4. Warum empfangt ihr eure eigenen Broadcasts nicht, und warum nicht über die IP?**
Ein Broadcast kommt auch beim Sender an. Zwei Instanzen auf einem PC haben dieselbe IP. Deshalb hat
jedes Profil eine eindeutige `QUuid` als `senderId` (persistent in `QSettings`, bei Ausweich-Port einmalig neu).
Ist sie gleich der eigenen → verwerfen.

**5. Wozu braucht ihr die `messageId` bei UDP?**
Wir senden über **jede** Netzwerkkarte. Wer mit zwei Karten im selben Netz hängt (z. B. LAN + WLAN),
bekäme dieselbe Nachricht doppelt. `UdpService` merkt sich die letzten 500 `messageId`s und verwirft
Wiederholungen. Bei TCP bezieht sich das `ack` auf die `messageId`.

**6. Wie können zwei Instanzen auf einem PC denselben UDP-Port nutzen, aber nicht denselben TCP-Port?**
Beim UDP-`bind` setzen wir `ShareAddress | ReuseAddressHint`, dann bekommen alle Sockets den Broadcast.
Ein TCP-Server-Port muss eindeutig sein, damit das Betriebssystem neue Verbindungen einem Programm
zuordnen kann. Deshalb `--tcp-port`; ist er belegt, wählt die App automatisch einen freien und meldet ihn
im `announce`.

**7. Warum friert die Oberfläche nicht ein, obwohl ihr keine Threads benutzt?**
Alle Qt-Netzwerkaufrufe sind asynchron: `connectToHost` und `write` kehren sofort zurück, Ergebnisse
kommen als Signale (`connected`, `readyRead`, `errorOccurred`) über die Ereignisschleife. Kein `waitFor…`.
Auch Timeouts sind `QTimer`s.

**8. Was passiert bei Müll im Netz oder einem Verbindungsabbruch?**
`Message::fromJson` prüft Version, Typ, UUIDs, Zeitstempel und payload und liefert sonst `std::nullopt`
→ Paket wird ignoriert. Unbekannte Typen werden ignoriert, `gender` wird auf `male`/`female`/`other`
normalisiert. Ein zu großer TCP-Header trennt die Verbindung. Text wird in QML als `PlainText` angezeigt
(kein HTML-Einschleusen). Abbrüche melden `peerDisconnected()` genau einmal, `deleteLater()` räumt auf,
und ein Ack-Timeout bricht eine tote Verbindung ab, damit die nächste DM neu verbindet.

**9. Wie funktioniert das Badge für ungelesene Nachrichten?**
`PeerModel` hat pro Peer einen Zähler `unread`, den QML über die Rolle `unread` liest. Kommt eine `dm`,
erhöht `ChatController` den Zähler des Absenders – außer der Absender ist gerade ausgewählt. Beim Klick
auf einen Peer ruft QML `setActivePeer()` auf, das den Zähler auf 0 setzt. Das `announce` alle 3 s ändert
den Zähler nicht. Das Protokoll bleibt unverändert: Das Badge ist reiner Zustand der Oberfläche.
Getestet in `tst_peermodel` (zählen, zurücksetzen, unbekannter Absender).

**Bonus: Warum QML und nicht Qt Widgets?** / **Warum CMake?**
QML trennt Darstellung (deklarativ) klar von Logik (C++); die C++-Klassen sind über `QML_ELEMENT`
eingebunden. CMake ist seit Qt 6 Qts Standard-Build-System und läuft auf allen drei Betriebssystemen,
in jeder IDE und in CI.
