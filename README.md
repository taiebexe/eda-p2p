# EDA P2P

Plattformübergreifender LAN-Chat ohne zentralen Server, geschrieben in C++17 mit Qt 6 und QML. Projekt im Modul EDA an der TH Köln (WS 2026/27).

![EDA P2P – Hauptfenster mit Peer-Liste, Broadcast- und Direktnachrichten](docs/screenshot.png)

## Funktionen (Stand 25.12.2026)

- **Automatische Peer-Suche:** Jede Instanz sendet alle 3 s ein `announce` per UDP-Broadcast. Nach 10 s ohne Rückmeldung oder sofort bei `bye` wird ein Peer als offline markiert.
- **Öffentliches Profil:** Anzeigename, kurzer Status (max. 80 Zeichen) und Geschlecht (`male` / `female` / `other`) werden lokal mit `QSettings` gespeichert und überleben einen Neustart.
- **Broadcast-Chat (UDP):** Nachrichten an alle im LAN werden über jede aktive IPv4-Netzwerkkarte gesendet. Eigene Pakete (`senderId`) und Duplikate (`messageId`) filtert der Empfänger heraus.
- **Direktnachrichten (TCP):** Direktverbindungen mit 4-Byte-Längenpräfix, Empfangsbestätigung (`ack`) und Statusanzeige (*wird gesendet*, *zugestellt* oder *nicht zugestellt* nach 5 s).
- **Verlauf:** Broadcast- und Direktnachrichten werden lokal in einer SQLite-Datei gespeichert (eine pro TCP-Port) und beim nächsten Start wieder angezeigt. Bilder liegen als Dateien daneben im Ordner `images-<TCP-Port>`.
- **Bilder:** Über *Bild …* geht ein PNG-, JPEG-, GIF- oder BMP-Bild (höchstens 5 MB und 8000 Pixel Kantenlänge) an alle oder an den gewählten Peer. Der Chat zeigt ein Vorschaubild, ein Klick öffnet die Großansicht. Übertragen wird per TCP an jeden Empfänger einzeln.
- **Suche:** Das Feld über dem Verlauf zeigt nur Nachrichten, deren Text oder Absender den Suchbegriff enthält, unabhängig von Groß- und Kleinschreibung. `Strg+F` (macOS: `Cmd+F`) springt hinein, `Esc` beendet die Suche.
- **Ungelesen-Badge:** Eingehende Direktnachrichten von nicht ausgewählten Peers zeigen ein oranges Badge mit der Anzahl in der Peer-Liste.
- **Mehrere Instanzen auf einem PC:** Über verschiedene `--tcp-port`-Werte lassen sich beliebig viele Instanzen parallel testen.
- **Tests:** 8 Qt-Test-Suiten für JSON-Protokoll, TCP-Framing, echte Sockets, Peer-Modell, Verlauf, Suche, Bildprüfung und Bildversand.

## Voraussetzungen

- Qt 6.5 oder neuer (getestet mit Qt 6.10 und 6.12; Komponenten *Qt Quick*, *Qt Network* und *Qt SQL*)
- CMake >= 3.21 und Ninja (über den Qt-Installer unter *Developer and Designer Tools*)
- Compiler: MSVC 2022 (Windows), Xcode Command Line Tools (macOS) oder GCC/Clang (Linux)

### Einmalig: `QTDIR` setzen

`CMakePresets.json` liest den Qt-Pfad aus der Umgebungsvariablen `QTDIR`, damit keine lokalen Pfade im Repository stehen.

| Betriebssystem | Beispielwert | Wo setzen |
|---|---|---|
| Windows | `C:\Qt\6.12.0\msvc2022_64` | Benutzervariable in den Windows-Umgebungsvariablen, danach Visual Studio neu starten |
| macOS | `$HOME/Qt/6.12.0/macos` | `export QTDIR=...` in `~/.zshrc` |
| Linux | `$HOME/Qt/6.12.0/gcc_64` | `export QTDIR=...` in `~/.bashrc` |

## Schnellstart

### macOS

```sh
export PATH="$HOME/Qt/Tools/CMake/CMake.app/Contents/bin:$HOME/Qt/Tools/Ninja:$PATH"
export QTDIR="$HOME/Qt/6.12.0/macos"

cmake --preset debug
cmake --build --preset debug
ctest --preset debug --output-on-failure

# Zwei Instanzen zum Testen auf einem Mac:
open -n build/debug/eda-p2p.app --args --name Anna --tcp-port 50001
open -n build/debug/eda-p2p.app --args --name Ben  --tcp-port 50002
```

### Windows (Visual Studio 2022 & PowerShell)

In **Visual Studio 2022** (Workload *Desktopentwicklung mit C++*; *Qt VS Tools* ist optional):

1. *Datei -> Öffnen -> Ordner…* und den Repo-Ordner wählen (Visual Studio erkennt `CMakePresets.json`).
2. Oben die Konfiguration **Debug (Windows, MSVC x64)** und als Startelement `eda-p2p.exe` wählen.
3. Mit **F5** bauen und starten. Tests laufen über *Test -> Test-Explorer*.
4. Für eine zweite Instanz per *Developer PowerShell for VS 2022* starten oder in `launch.vs.json` Argumente ergänzen (`"args": ["--name", "Ben", "--tcp-port", "50002"]`).

Oder direkt in der **Developer PowerShell for VS 2022**:

```powershell
cmake --preset windows-debug
cmake --build --preset windows-debug
ctest --preset windows-debug --output-on-failure

$env:Path = "$env:QTDIR\bin;$env:Path"
.\build\windows-debug\eda-p2p.exe --name Anna --tcp-port 50001
.\build\windows-debug\eda-p2p.exe --name Ben  --tcp-port 50002
```

> Meldet Windows beim Start außerhalb von Visual Studio eine fehlende `Qt6Core.dll`, liegt `%QTDIR%\bin` nicht im `PATH`. Alternativ einmal `%QTDIR%\bin\windeployqt.exe --qmldir qml build\windows-debug\eda-p2p.exe` ausführen.

### Linux

```sh
export PATH="$HOME/Qt/Tools/CMake/bin:$HOME/Qt/Tools/Ninja:$PATH"
export QTDIR="$HOME/Qt/6.12.0/gcc_64"

cmake --preset debug
cmake --build --preset debug
ctest --preset debug --output-on-failure

./build/debug/eda-p2p --name Anna --tcp-port 50001 &
./build/debug/eda-p2p --name Ben  --tcp-port 50002 &
```

Unter Ubuntu/Debian fehlen bei Bedarf `libgl1-mesa-dev`, `libxkbcommon-dev` und `libxcb-cursor0`.

### Qt Creator

*Datei -> Datei oder Projekt öffnen…* -> `CMakeLists.txt` -> Desktop-Qt-6-Kit wählen -> **Strg+R**. Startargumente stehen unter *Projekte -> Ausführen*.

## Bedienung und Demo

Alle Geräte müssen im selben Netzwerk sein. Weil Uni-WLANs wie eduroam Broadcasts oft blockieren, empfiehlt sich für Demos ein Handy-Hotspot.

| Option | Standard | Bedeutung |
|---|---|---|
| `-n, --name` | Benutzername | Anzeigename beim ersten Start; danach zählt das gespeicherte Profil |
| `-u, --udp-port` | `45454` | Gemeinsamer Broadcast-Kanal (muss bei allen Instanzen gleich sein) |
| `-t, --tcp-port` | `45455` | Eigener Port für DMs (pro Rechner eindeutig; belegt -> automatischer Ausweich-Port). Profil und Verlauf werden pro TCP-Port gespeichert |

**Kurzer Ablauf mit 3 Instanzen (2 Rechner):**

1. Rechner 1 startet Anna (`--tcp-port 50001`) und Ben (`--tcp-port 50002`), Rechner 2 startet Cem (`--tcp-port 50001`). Nach spätestens 3 s erscheinen alle in der linken Peer-Liste mit grünem Punkt.
2. Über **Profil …** unten links lassen sich Name, Status und Geschlecht ändern. Die Änderung erscheint sofort bei allen anderen.
3. Mit **An alle (Broadcast)** gehen Nachrichten grün per UDP an alle; ein Klick auf einen Peer sendet orange per TCP direkt mit Empfangsbestätigung.
4. Trifft eine Direktnachricht von einem gerade nicht ausgewählten Peer ein, zeigt die Liste neben seinem Namen ein oranges Badge. Ein Klick darauf setzt den Zähler auf 0.
5. Über **Bild …** neben *Senden* ein Foto verschicken; die anderen sehen es als Vorschaubild.

Bei Firewall- oder WLAN-Problemen (macOS-Dialog *Lokales Netzwerk*, Windows-Netzwerkprofil *Privat*, Ports prüfen) hilft [docs/testplan.md](docs/testplan.md).

## Projektstruktur

```
CMakeLists.txt        Targets: Bibliothek p2pcore, App eda-p2p und 8 Testprogramme
CMakePresets.json     Gemeinsame Build-Konfiguration über QTDIR
packaging/            macOS Info.plist (Bundle-ID und Hinweis für Lokales Netzwerk)
qml/Main.qml          QML-Oberfläche (adaptiver Hell-/Dunkelmodus)
src/main.cpp          Einstiegspunkt, Kommandozeile, Start von Controller und QML-Engine
src/core/             Message (JSON-Protokoll v2), FrameCodec (4-Byte-TCP-Framing)
src/network/          UdpService, TcpService – reine Netzwerkschicht ohne GUI
src/app/              ChatController, ChatLogModel, PeerModel, ProfileStore, HistoryStore, ChatSearchModel, ImageStore
tests/                Qt-Test-Programme (tst_message, tst_framecodec, tst_network, tst_peermodel, tst_historystore, tst_chatsearch, tst_imagestore, tst_controller)
docs/                 Protokoll, Architektur, Code-Erklärung, Testplan, Präsentation, Screenshot
```

## Weitere Dokumentation

| Dokument | Inhalt |
|---|---|
| [docs/protocol.md](docs/protocol.md) | Protokoll v2: Felder, 7 Nachrichtentypen, Timeouts und Beispiele |
| [docs/architecture.md](docs/architecture.md) | Schichten, Klassendiagramm, Ablauf einer DM und Erweiterbarkeit |
| [docs/code-explained.md](docs/code-explained.md) | Datei-für-Datei-Erklärung für die Präsentation |
| [docs/testplan.md](docs/testplan.md) | Manuelle Testfälle und Fehlersuche (Firewall, WLAN, Ports) |
| [docs/presentation.md](docs/presentation.md) | Stichpunkte für den Meilenstein und typische Betreuerfragen |
| [CONTRIBUTING.md](CONTRIBUTING.md) | Branch-Modell, Pull Requests und Code-Stil im Team |
