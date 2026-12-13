# EDA P2P – LAN-Chat ohne Server

Plattformübergreifende Desktop-App (C++17, Qt 6, QML) für Peer-to-Peer-Kommunikation
im lokalen Netz. Projekt im Modul EDA, TH Köln, WS 2026/27.

**Stand Meilenstein 15.12.2026 (Aufgabenblatt 2)**
- Peers finden sich **automatisch** (UDP-`announce` alle 3 s, offline nach 10 s oder `bye`)
- Öffentliches **Profil** (Name + Status + Auswahl male/female/other), gespeichert mit QSettings
- Textnachrichten an alle per **UDP-Broadcast**, Duplikate per `messageId` erkannt
- **Direktnachrichten per TCP** mit Empfangsbestätigung (`ack`), sonst „nicht zugestellt“
- **Badge für ungelesene Direktnachrichten** in der Peer-Liste (zurückgesetzt beim Anklicken)
- Mehrere Instanzen auf einem PC möglich (verschiedene `--tcp-port`)
- Unit-Tests (Qt Test) für Nachrichtenformat, Framing, Netzwerk und Peer-Liste

| Dokument | Inhalt |
|---|---|
| [docs/protocol.md](docs/protocol.md) | Protokoll v2: Felder, 6 Nachrichtentypen, Zeiten, Beispiele |
| [docs/architecture.md](docs/architecture.md) | Klassen, Ablauf einer Direktnachricht, TCP-Framing, Erweiterbarkeit |
| [docs/code-explained.md](docs/code-explained.md) | Jede Datei erklärt + „Was du hier verstehen musst“ |
| [docs/testplan.md](docs/testplan.md) | Testplan und Fehlersuche (Firewall, WLAN, Ports) |
| [docs/presentation.md](docs/presentation.md) | Stichpunkte für die Präsentation + Betreuerfragen |
| [CONTRIBUTING.md](CONTRIBUTING.md) | Git-Workflow im Team |

## Voraussetzungen

- **Qt 6.5 oder neuer** (getestet mit 6.12.0), Komponenten: *Qt Quick*, *Qt Network*
  (beide im Standard-Desktop-Paket enthalten)
- **CMake ≥ 3.21** und **Ninja** (beides über den Qt-Installer unter *Developer and Designer Tools* installierbar)
- Compiler: Windows **MSVC 2022** (Visual Studio 2022) · macOS **Xcode Command Line Tools** · Linux **GCC/Clang**

### Einmalig: Umgebungsvariable `QTDIR`

`CMakePresets.json` findet Qt über `QTDIR`. So steht kein persönlicher Pfad im Repo.

| System | Beispielwert |
|---|---|
| Windows | `C:\Qt\6.12.0\msvc2022_64` |
| macOS | `$HOME/Qt/6.12.0/macos` |
| Linux | `$HOME/Qt/6.12.0/gcc_64` |

Windows: *Systemsteuerung → System → Erweiterte Systemeinstellungen → Umgebungsvariablen*,
neue Benutzervariable `QTDIR`. Danach Visual Studio **neu starten**.
macOS/Linux: `export QTDIR=...` in `~/.zshrc` bzw. `~/.bashrc`.

## Bauen und Starten

### Windows – Visual Studio 2022

1. Visual Studio Installer: Workload **„Desktopentwicklung mit C++“** (enthält CMake, Ninja und MSVC).
2. Optional: Erweiterung **Qt VS Tools** (Hilfe zu Qt-Typen, QML-Syntaxfarben). Für das
   Bauen ist sie *nicht* nötig – das macht CMake.
3. *Datei → Öffnen → Ordner…* → Repo-Ordner wählen. Visual Studio erkennt `CMakePresets.json`.
4. Oben in der Symbolleiste Konfiguration **„Debug (Windows, MSVC x64)“** wählen.
5. Startelement **eda-p2p.exe** wählen → **F5** (Debuggen) oder **Strg+F5**.
6. Parameter für die zweite Instanz: Rechtsklick auf `CMakeLists.txt` →
   *Debug- und Starteinstellungen hinzufügen* → in `launch.vs.json` ergänzen:
   ```json
   "args": [ "--name", "Ben", "--tcp-port", "50002" ]
   ```
   Oder einfach die exe aus `build\windows-debug\` per PowerShell starten (siehe unten).
7. Tests: *Test → Test-Explorer* oder `ctest --preset windows-debug` in der *Developer PowerShell*.

> Fehlt beim Starten außerhalb von Visual Studio eine `Qt6Core.dll`, liegt
> `%QTDIR%\bin` nicht im `PATH`. Entweder in den PATH aufnehmen oder einmal
> `%QTDIR%\bin\windeployqt.exe --qmldir qml build\windows-debug\eda-p2p.exe` ausführen.

Kommandozeile (Developer PowerShell for VS 2022):

```powershell
cmake --preset windows-debug
cmake --build --preset windows-debug
ctest --preset windows-debug
$env:Path = "$env:QTDIR\bin;$env:Path"
.\build\windows-debug\eda-p2p.exe --name Anna --tcp-port 50001
.\build\windows-debug\eda-p2p.exe --name Ben  --tcp-port 50002
```

### Windows/macOS/Linux – Qt Creator

*Datei → Datei oder Projekt öffnen…* → `CMakeLists.txt` → Kit „Desktop Qt 6.x“ wählen →
*Ausführen* (Strg+R). Kommandozeilenargumente: *Projekte → Ausführen → Kommandozeilenargumente*.

### macOS

```sh
export PATH="$HOME/Qt/Tools/CMake/CMake.app/Contents/bin:$HOME/Qt/Tools/Ninja:$PATH"
export QTDIR="$HOME/Qt/6.12.0/macos"
cmake --preset debug
cmake --build --preset debug
ctest --preset debug

# Zwei Instanzen:
open -n build/debug/eda-p2p.app --args --name Anna --tcp-port 50001
open -n build/debug/eda-p2p.app --args --name Ben  --tcp-port 50002
```

Beim ersten Start fragt macOS: *„EDA P2P möchte Geräte im lokalen Netzwerk finden“* →
**Erlauben**. Ohne diese Erlaubnis schlägt der Broadcast mit „No route to host“ fehl
(Details in [docs/testplan.md](docs/testplan.md)).

### Linux

```sh
export PATH="$HOME/Qt/Tools/CMake/bin:$HOME/Qt/Tools/Ninja:$PATH"
export QTDIR="$HOME/Qt/6.12.0/gcc_64"
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
./build/debug/eda-p2p --name Anna --tcp-port 50001 &
./build/debug/eda-p2p --name Ben  --tcp-port 50002 &
```

Ubuntu/Debian brauchen evtl. `sudo apt install libgl1-mesa-dev libxkbcommon-dev libxcb-cursor0`.

## Demo mit 3 Instanzen

Alle Rechner im **selben Netz/WLAN** (kein Gäste-WLAN mit Client-Isolation).
UDP-Port bleibt überall 45454; der TCP-Port muss nur **pro Rechner** verschieden sein.

| | Rechner | Befehl (macOS; Windows: `.\build\windows-debug\eda-p2p.exe …`) |
|---|---|---|
| 1 | Rechner 1 | `open -n build/debug/eda-p2p.app --args --name Anna --tcp-port 50001` |
| 2 | Rechner 1 | `open -n build/debug/eda-p2p.app --args --name Ben --tcp-port 50002` |
| 3 | Rechner 2 | `open -n build/debug/eda-p2p.app --args --name Cem --tcp-port 50001` |

Nach spätestens 3 s steht jeder bei den anderen links in der Peer-Liste (grüner Punkt).

### Firewall / macOS

- **macOS:** Beim ersten Start *„EDA P2P möchte Geräte im lokalen Netzwerk finden“* → **Erlauben**.
  Nachträglich: *Systemeinstellungen → Datenschutz & Sicherheit → Lokales Netzwerk*.
  Bei aktiver macOS-Firewall eingehende Verbindungen für `eda-p2p` zulassen.
- **Windows:** Beim ersten Start fragt die Windows-Firewall → Zugriff für **private Netzwerke** erlauben.
  Ist das Netz als „Öffentlich“ eingestuft, kommen Broadcasts nicht an → in den
  Netzwerkeinstellungen auf **Privat** umstellen.
- Firmen-/Uni-WLAN (z. B. eduroam) blockiert oft Broadcasts → Handy-Hotspot oder eigener Router.
  Mehr in [docs/testplan.md](docs/testplan.md).

## Bedienung

| Kommandozeilenoption | Standard | Bedeutung |
|---|---|---|
| `-n, --name` | Benutzername | Anzeigename beim **ersten** Start; danach gilt das gespeicherte Profil |
| `-u, --udp-port` | 45454 | Broadcast-„Kanal“ – **bei allen gleich** |
| `-t, --tcp-port` | 45455 | eigener Port für Direktnachrichten – **pro Instanz auf einem Rechner verschieden**. Ist er belegt, wählt die App automatisch einen freien. Das Profil wird pro TCP-Port gespeichert. |

1. **Profil:** oben *Profil …* → Name, Status und Dropdown *Geschlecht* (male / female / other) → *Save*.
   Die anderen sehen es sofort in ihrer Peer-Liste (kleine Kapsel neben dem Namen).
2. **An alle:** links *An alle (Broadcast)* wählen → Text → *Senden* (oder Enter). Erscheint **grün**.
3. **Direktnachricht:** links auf einen Peer klicken → Text → *Senden*. Erscheint **orange** mit
   Status *wird gesendet* → *zugestellt* bzw. **nicht zugestellt** (kein Ack in 5 s).
4. **Ungelesen:** Schreibt dir jemand direkt, während ein anderer Eintrag gewählt ist, erscheint
   neben seinem Namen ein **oranges Badge** mit der Anzahl. Klick auf den Peer setzt es auf 0.

## Projektstruktur

```
CMakeLists.txt        Build: Bibliothek p2pcore, App eda-p2p, Tests
CMakePresets.json     gemeinsame Build-Konfiguration (VS, Qt Creator, Kommandozeile)
packaging/            macOS Info.plist (Bundle-ID, Text für die Erlaubnis „Lokales Netzwerk“)
qml/Main.qml          Oberfläche
src/main.cpp          Start: Kommandozeile, Controller, QML-Engine
src/core/             Message (JSON-Format), FrameCodec (TCP-Framing) – ohne Netzwerk
src/network/          UdpService, TcpService, PeerConnection – ohne GUI
src/app/              ChatController, ChatLogModel, PeerModel, ProfileStore – Brücke C++ ↔ QML
tests/                Qt-Test-Programme
docs/                 Dokumentation
```
