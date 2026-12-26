# Testplan und Fehlersuche

## 0. Automatische Tests (vor jedem Push)

```sh
cmake --build --preset debug && ctest --preset debug          # macOS/Linux
cmake --build --preset windows-debug; ctest --preset windows-debug   # Windows
```

Erwartet: `100% tests passed`. Beim UDP-Test ist **SKIP** erlaubt, wenn das System
keinen Broadcast zulässt (siehe Fehlersuche). Die Begründung steht in der Ausgabe.

## 1. Drei Instanzen auf einem PC

Profile werden pro TCP-Port gespeichert. Für einen frischen Test („erster Start“) vorher
das gespeicherte Profil löschen: macOS `defaults delete de.th-koeln."EDA P2P"`,
Windows Registry-Schlüssel `HKCU\Software\TH Koeln\EDA P2P` löschen.
Der Verlauf liegt in `history-<TCP-Port>.sqlite` (Windows: `%APPDATA%\TH Koeln\EDA P2P`, macOS:
`~/Library/Application Support/TH Koeln/EDA P2P`). Auch diese Datei löschen. Empfangene und gesendete Bilder liegen daneben in `images-<TCP-Port>`.

| # | Schritt | Erwartet | ✓ |
|---|---|---|---|
| 1.1 | Instanz A starten: `--name Anna --tcp-port 50001` | Fenster „EDA P2P – Anna“; Verlauf: „UDP-Broadcast aktiv auf Port 45454, sende an: …“ (Broadcast-Adresse eures Netzes), „Warte auf TCP-Verbindungen auf Port 50001“ | |
| 1.2 | B (`--name Ben --tcp-port 50002`) und C (`--name Cem --tcp-port 50003`) starten | Nach höchstens 3 s steht bei **jeder** Instanz links *Peers im LAN (2)* mit den anderen beiden, **grüner** Punkt. Sich selbst sieht niemand. | |
| 1.3 | In A *Profil …* → Status „In der Mensa“, Name „Anna K.“ → *Save* | Profilbereich unten links in A zeigt „Anna K.“ / „In der Mensa“. Bei B und C ändert sich der Eintrag **sofort** (nicht erst nach 3 s). | |
| 1.4 | A schließen und mit demselben Befehl neu starten | Profil „Anna K.“ + Status bleiben erhalten (QSettings), obwohl `--name Anna` übergeben wurde | |
| 1.5 | In A links *An alle (Broadcast)* → „Hallo von Anna“ → *Senden* | B und C zeigen je **eine grüne** Blase links: „Anna K. · an alle · HH:mm“. A zeigt sie **genau einmal** rechts (kein Echo). | |
| 1.6 | In B links auf „Anna K.“ klicken → Text → *Senden* | Unten steht „An Anna K.:“. A zeigt eine **orange** Blase „Ben · direkt“. C bekommt **nichts**. Bei B wechselt der Status in der Blase von „wird gesendet“ auf **„zugestellt“**. | |
| 1.7 | In A Direktnachricht an Ben | B empfängt, A zeigt „zugestellt“. Die Verbindung von 1.6 wird wiederverwendet. | |
| 1.8 | A **normal schließen** | Bei B und C wird A **sofort** grau (bye). | |
| 1.9 | A wieder starten | Nach höchstens 3 s ist A bei B und C wieder grün. | |
| 1.10 | A **hart beenden**: `kill -9 <PID>` (macOS) bzw. Task-Manager → *Task beenden* | Kein bye: A wird bei B und C nach **etwa 10 s** grau. | |
| 1.11 | Direkt nach 1.10 (A noch grün oder schon grau) in B eine DM an A | Nach spätestens 5 s **„nicht zugestellt“** (rot). B bleibt bedienbar, kein Absturz. | |
| 1.12 | Zweite Instanz **ohne** `--tcp-port` starten, während eine mit Standardport läuft | „Ausweich-Port gewählt“; oben steht der neue Port; die anderen erreichen sie trotzdem per DM (Port kommt aus dem announce) | |
| 1.13 | Umlaute/Emoji senden („Grüße 🚀“), an alle und direkt | Kommen unverändert an | |
| 1.14 | In A links *An alle (Broadcast)* wählen. B schickt A zwei Direktnachrichten | In A steht neben Ben ein **oranges Badge „2“**. Die Nachrichten stehen trotzdem im Verlauf. | |
| 1.15 | In A auf Ben klicken | Das Badge verschwindet. Weitere DMs von Ben, solange Ben gewählt ist, erzeugen **kein** Badge. | |
| 1.16 | In A wieder *An alle* wählen, C schickt A eine DM, dann ein paar Sekunden warten | Badge „1“ neben C bleibt stehen (das announce alle 3 s setzt es nicht zurück) | |
| 1.17 | A normal schließen und mit demselben Befehl neu starten | Die früheren Nachrichten stehen wieder im Verlauf, mit Zustellstatus, darunter „Verlauf geladen. …“ | |
| 1.18 | C hart beenden, sofort in A eine DM an C, C neu starten, dann A neu starten | A zeigt die DM auch nach dem Neustart als „nicht zugestellt“ | |
| 1.19 | Die Instanz aus 1.12 (Ausweich-Port) beenden und neu starten | Kein alter Verlauf; im Verlauf steht „… Profil und Verlauf werden nicht gespeichert.“ | |
| 1.20 | In A eine Nachricht mit „Mensa“ senden, dann im Feld über dem Verlauf „mensa“ eingeben | Nur passende Nachrichten, keine Systemmeldungen, rechts im Feld die Zahl der Treffer | |
| 1.21 | `Esc` drücken, dann `Strg+F` (macOS: `Cmd+F`) und „ben“ eingeben | Nach `Esc` ist der ganze Verlauf wieder da; die Suche zeigt Nachrichten von und an Ben | |
| 1.22 | Während die Suche aktiv ist, selbst eine Nachricht senden | Die Suche wird beendet, die eigene Nachricht ist zu sehen | |
| 1.23 | A, B und C laufen. In A *An alle* → *Bild …* → ein JPEG-Foto wählen | A zeigt ein Vorschaubild mit „an alle“, dann „zugestellt“; B und C zeigen dasselbe Bild | |
| 1.24 | Auf das Vorschaubild klicken, dann `Esc` | Die Großansicht öffnet und schließt sich | |
| 1.25 | In B auf „Anna K.“ klicken → *Bild …* | Nur A bekommt das Bild (orange, „direkt“), C nichts; B zeigt „zugestellt“ | |
| 1.26 | Ein Hochformat-Foto vom Handy senden | Es steht bei allen aufrecht | |
| 1.27 | Eine Bilddatei über 5 MB wählen | „Bild nicht gesendet. Das Bild ist größer als 5 MB.“, bei den anderen erscheint nichts | |
| 1.28 | C hart beenden und sofort (C noch grün) in A ein Bild an alle senden | B bekommt es; A zeigt „nicht zugestellt“ und „Bild nicht zugestellt an: Cem“ | |
| 1.29 | B und C beenden, warten bis beide grau sind, in A ein Bild wählen | „Niemand ist online – das Bild wurde nicht gesendet.“ | |
| 1.30 | A normal schließen und neu starten | Die Bilder stehen wieder im Verlauf | |

## 2. Drei Instanzen auf zwei PCs

Vorbereitung: beide im **selben** WLAN/Netz. Am besten ein **Handy-Hotspot**
(Uni-WLAN blockiert oft Broadcast, siehe unten). PC 1: Anna (50001) + Ben (50002), PC 2: Cem (50001).

| # | Schritt | Erwartet | ✓ |
|---|---|---|---|
| 2.1 | Alle drei starten | Jeder sieht die anderen beiden grün. Unter dem Namen steht bei leerem Status `IP:Port` – die IP von PC 2 liegt im selben Netz (z. B. 172.20.10.x). | |
| 2.2 | Broadcast von PC 1 und von PC 2 | Kommt überall genau einmal an | |
| 2.3 | Profiländerung auf PC 2 | Auf PC 1 bei beiden Instanzen sofort sichtbar | |
| 2.4 | DMs Anna → Cem und Cem → Ben | kommen an, Absender sieht „zugestellt“ | |
| 2.5 | WLAN an PC 2 ausschalten | Cem wird auf PC 1 nach ca. 10 s grau. DM an Cem → „nicht zugestellt“ nach 5 s. | |
| 2.6 | Windows ↔ macOS gemischt | wie 2.1–2.4 | |
| 2.7 | Ein Foto von PC 1 an alle und von PC 2 direkt an Anna | Kommt an, Absender sieht „zugestellt“ | |

## 3. Fehlersuche

### Windows-Firewall
Beim ersten Start fragt Windows: *„Windows Defender Firewall hat einige Funktionen blockiert“*.
→ **Private Netzwerke** anhaken, *Zugriff zulassen*.
Wurde das weggeklickt: *Windows-Sicherheit → Firewall- & Netzwerkschutz → Zugriff von Apps durch die
Firewall zulassen* → `eda-p2p.exe` für *Privat* erlauben.
Prüfen: Ist das WLAN als **Öffentlich** eingestuft, blockiert Windows eingehende Verbindungen strenger →
*Einstellungen → Netzwerk → WLAN → Eigenschaften → Privates Netzwerk*.
Notfall-Test (nur kurz!): Firewall testweise aus, testen, wieder an.

### macOS: „Broadcast fehlgeschlagen: Unable to send a message“
Das war unser eigener Fehler in der ersten Version: Sie sendete an `255.255.255.255`, und macOS
antwortet darauf zeitweise mit „No route to host“. Seit der Korrektur sendet die App an die
Broadcast-Adresse jeder Netzwerkkarte (steht beim Start im Verlauf: „sende an: …“).
Kommt die Meldung trotzdem, mit der Adresse in Klammern:
→ Fragt macOS „… Geräte im lokalen Netzwerk finden?“ → **Erlauben**. Nachträglich:
  *Systemeinstellungen → Datenschutz & Sicherheit → Lokales Netzwerk* → **EDA P2P** einschalten.
→ *Systemeinstellungen → Netzwerk → Firewall* → eingehende Verbindungen für EDA P2P erlauben.

### Uni-WLAN (eduroam) blockiert Broadcast / isoliert Geräte
Viele Firmen- und Uni-WLANs haben **Client-Isolation**: Geräte sehen sich gegenseitig nicht,
Broadcasts werden verworfen. Symptom: Auf einem PC mit zwei Instanzen geht alles, zwischen zwei PCs
nichts, auch kein TCP.
→ **Handy-Hotspot** aufmachen, beide Laptops verbinden. Für die Demo von vornherein einplanen.
→ Alternative: beide Laptops per LAN-Kabel an einen kleinen Switch/Router.

### Falsche Netzwerkkarte
`QHostAddress::Broadcast` (255.255.255.255) geht je nach Betriebssystem nur über **eine** Karte –
meist die mit der Standardroute. Aktive **VPNs**, **VirtualBox/Hyper-V/WSL/Docker**-Adapter oder
LAN + WLAN gleichzeitig können dazu führen, dass der Broadcast im falschen Netz landet.
Deshalb sendet die App an die Broadcast-Adresse **jeder** aktiven Karte (`QNetworkInterface`).
Beim Start steht im Verlauf „sende an: …“ – dort muss das gemeinsame Netz dabei sein
(z. B. `172.20.10.15` beim iPhone-Hotspot, `192.168.43.255` bei vielen Android-Hotspots).
→ Fehlt es: VPN trennen, unnötige Adapter deaktivieren, nur **ein** Netzwerk aktiv lassen.
→ „Meine IP“ in der App zeigt alle IPv4-Adressen. Eine davon muss im gemeinsamen Netz liegen.
→ Windows prüfen: `ipconfig`, macOS/Linux: `ifconfig` bzw. `ip addr`.

### Port belegt
Symptom: „TCP-Port 45455 konnte nicht geöffnet werden: The bound address is already in use“.
Die App weicht beim TCP-Port automatisch aus und zeigt den neuen Port an. Ansonsten:
→ anderen Port mit `--tcp-port 50003` wählen, oder herausfinden, wer ihn belegt:
- Windows: `netstat -ano | findstr :45455` → PID im Task-Manager
- macOS/Linux: `lsof -nP -i :45455`

Der UDP-Port darf (gewollt) von mehreren Instanzen geteilt werden. Belegt ihn ein **anderes**
Programm ohne Teilen-Option, mit `--udp-port 45460` ausweichen – dann **auf allen Rechnern**.

### Nachrichten kommen nur in eine Richtung an
Fast immer Firewall auf der **empfangenden** Seite oder unterschiedliche UDP-Ports.

### Peer ist grün, aber DMs sind „nicht zugestellt“
UDP (announce) kommt durch, TCP nicht: Die Firewall des **Empfängers** blockiert eingehende
TCP-Verbindungen. Prüfen mit `nc -vz <IP> <tcpPort>` (siehe unten), dann Firewall freigeben.

### Peer erscheint gar nicht
Kein announce angekommen → wie bei Broadcast-Problemen: gleicher UDP-Port? Firewall? Client-Isolation?
Nachrichten mit Protokollversion 1 (alter Stand) werden verworfen → **alle** auf denselben Stand bringen.

### Schnelltest ohne unsere App
- TCP erreichbar? Windows: `Test-NetConnection 192.168.0.42 -Port 45455` · macOS/Linux: `nc -vz 192.168.0.42 45455`
- Wireshark mit Filter `udp.port == 45454` zeigt, ob Broadcasts überhaupt das Netz erreichen.
