<div align="center">

<img src="assets/branding/orbit-banner.svg" alt="ORBIT — Moderne Kommunikation für PlayStation 3 und PlayStation 4" width="100%">

<br>

**Text. Sprache. Freunde. Communitys. PS3 und PS4, verbunden.**

[![Neueste Version](https://img.shields.io/github/v/release/C2V4ZA/ORBIT?label=neueste&color=4f8cff&style=flat-square)](https://github.com/C2V4ZA/ORBIT/releases/latest)
![Plattform](https://img.shields.io/badge/Plattform-PlayStation%203-0d0f13?style=flat-square)
![CFW / HEN](https://img.shields.io/badge/l%C3%A4uft%20auf-CFW%20%7C%20HEN-a66bff?style=flat-square)
![Sprachen](https://img.shields.io/badge/Sprachen-9-39d98a?style=flat-square)
[![Lizenz](https://img.shields.io/badge/Lizenz-GPL--3.0--or--later-4f8cff?style=flat-square)](LICENSE)

[English](README.md) · **Deutsch** · [Français](README-FR.md) · [Español](README-ES.md)

[**⬇ ORBIT 1.5.1 herunterladen**](https://github.com/C2V4ZA/ORBIT/releases/tag/v1.5.1) &nbsp;·&nbsp; [Anleitung](docs/Anleitung-DE.md) &nbsp;·&nbsp; [Installation](docs/INSTALLATION.md) &nbsp;·&nbsp; [Funktionen](docs/FEATURES.md) &nbsp;·&nbsp; [FAQ](docs/FAQ.md) &nbsp;·&nbsp; [Änderungen](CHANGELOG.md)

</div>

---

> [!IMPORTANT]
> **Neues offizielles Konto.** ORBIT wurde von seinem Entwickler zuerst unter dem GitHub-Konto **C2V3ZA** veröffentlicht. Der Zugang ging wegen eines Problems mit der hinterlegten E-Mail-Adresse verloren, und das Konto wurde gelöscht. **C2V4ZA ist das neue offizielle Konto desselben Entwicklers** – kein Fork, keine Kopie, und ORBIT wird weiterentwickelt. [Zur vollständigen Ankündigung](docs/ACCOUNT-MIGRATION.md#deutsch).

## Was ist ORBIT?

ORBIT ist eine unabhängige Homebrew-App, die moderne Kommunikation auf die PlayStation 3 und PlayStation 4 bringt: Textchat, Sprachchat, Freunde, private Nachrichten und Community-Server mit Kanälen und Rollen – von Konsole zu Konsole, mit Crossplay PS3 ↔ PS4.

- **Kein Konto, kein Passwort.** Jede Konsole meldet sich mit einem eigenen geheimen Schlüssel an.
- **Keine Router-Einstellungen, kein PC.** Übers Internet öffnet ORBIT einen eigenen Tunnel. Der **Privacy Shield** (standardmäßig an) sorgt dafür, dass sich keine andere Konsole direkt mit deiner IP-Adresse verbindet.
- **Deine Daten bleiben auf deinen Konsolen.** Jeder Server liegt auf der PS3 oder PS4, die ihn erstellt hat. Einzige Ausnahme ist die offizielle **ORBIT Lounge**, ein immer erreichbarer Community-Server des ORBIT-Projekts (siehe unten).
- **Spricht deine Sprache.** 10 Sprachen, automatisch nach der Systemsprache.

<div align="center">
<img src="docs/screenshots/languages/home-de.png" alt="ORBIT 1.3.0 auf Deutsch: Startseite mit Spotlight, Freunden online, Nachrichten und deinen Servern" width="88%">
<br><sub>Startseite von ORBIT 1.3.0 – gerendert vom echten Oberflächen-Code der App mit Beispieldaten.</sub>
</div>

## Neu in 1.5.1: verschlüsselte Freundes-Chats, PS4-Internet und Relay-Fixes

- **Ende-zu-Ende-verschlüsselte Freundes-Chats** – nur du und dein Freund könnt den Text lesen.
- **✕ auf einen Freund** wechselt zu *Nachrichten* und öffnet euren Chat (liegt auf der ORBIT Cloud, auch wenn eine Konsole aus ist).
- **„schreibt gerade …“**, **Was ist neu** nach jedem Update und eine **Absturz-Spur** nach einem unerwarteten Beenden.
- **Relay-Fixes:** automatischer Wechsel zum offiziellen Relay (Port 31400, dann 443).
- **PS4:** Internet funktioniert, OPTIONS beendet sauber, Mitteilungen auf dem Startbildschirm und im Hintergrund, Liste der installierten Spiele.

Getestet auf echter PS3 und PS4. Bekannter Fehler: Mitteilungen auf der PS4 haben noch einen Bug. Alles: [CHANGELOG.md](CHANGELOG.md).

## Neu in 1.5.0: 24/7-Server für alle

**Server erstellen › 24/7-Server (ORBIT Cloud)**: Dein Server läuft auf dem ORBIT-Server und **bleibt online, auch wenn deine Konsole aus ist**. Du bist Admin, die Kanäle heißen in deiner Sprache, und das funktioniert auf PS3 und PS4. Es ist kostenlos und braucht kein Konto. Jeder Server ist sparsam (rund 8 MB RAM, wenige KB auf der Platte, Bilder bis 16 MB), damit viele Spieler einen haben können. Server auf deiner eigenen Konsole funktionieren wie bisher.

## Neu in 1.4.0

| | |
|---|---|
| **Bilder im Chat** | Screenshots und Fotos in jedem Textkanal und privaten Chat senden: □ im Chat, Bild aus dem Screenshot-Ordner der Konsole oder vom USB-Stick wählen, auf Wunsch mit Text. Alle im Kanal sehen es; ✕ › *Bild ansehen* öffnet es im Vollbild |
| **Datenschutz bei Bildern** | Die Originaldatei verlässt deine Konsole nie: ORBIT zeichnet das Bild neu (max. 640 × 360, keine Metadaten, kein Standort, kein Dateiname) und sendet nur diese Kopie. Laden können es nur Mitglieder, die die Nachricht lesen dürfen |
| **Übers Internet ohne Einrichtung** | ORBIT nutzt jetzt standardmäßig den offiziellen ORBIT-Vermittler – Einladungen funktionieren für alle mit eingeschaltetem **Privacy Shield**, ohne PC und ohne Router-Einstellungen |
| **Entdecken weltweit** | Die Entdecken-Liste kommt jetzt vom offiziellen, signierten ORBIT-Verzeichnis: öffentliche PS3- und PS4-Server von überall, ohne Einrichtung |
| **ORBIT Lounge – immer online** | Der offizielle Community-Server läuft rund um die Uhr, auch wenn alle Konsolen aus sind. Beitreten über **Entdecken** oder mit dem Code `BQP2P-5ABTS-ZEAPZ-FL3GB` |
| **Kompatibel** | Konsolen mit 1.3 und 1.2 chatten weiter mit 1.4: Sie sehen statt des Bildes einen kurzen Text *[Bild]* |

<div align="center">
<img src="docs/screenshots/languages/chat-picture-de.png" alt="ORBIT 1.4.0: ein Bild im Chat" width="88%">
<br><sub>Ein Bild im Chat – gerendert vom echten Oberflächen-Code von ORBIT 1.4.0 mit einem gezeichneten Beispielbild.</sub>
</div>

> [!NOTE]
> **1.4.0 ist eine Vorschau.** Getestet am PC (116 automatische Tests, darunter zwei Konsolen, die ein Bild austauschen, und ein Bild, das übers Internet über den ORBIT-Vermittler an den Dauer-Server geht). Auf einer echten PS3 oder PS4 noch nicht getestet. Probleme bitte in [Issues](https://github.com/C2V4ZA/ORBIT/issues) melden.

**Offizielle ORBIT-Server und deine Privatsphäre:** Der ORBIT-Vermittler leitet nur verschlüsselte Verbindungen weiter; Konsolen sehen nie die IP-Adresse der anderen. Die Entdecken-Liste zählt nur, wie viele Konsolen sie pro Tag geöffnet haben – mit einem Schlüssel, der täglich wechselt, ohne gespeicherte IP-Adressen. Eigenen Dauer-Server betreiben: [docs/CLOUD.md](docs/CLOUD.md).

## Neu in 1.3.0

| | |
|---|---|
| **ORBIT für PS4** | Erste öffentliche Version für PS4 mit Jailbreak (GoldHEN), gebaut mit der Open-Source-Toolchain OpenOrbis – natives 1080p, Übergänge, Milchglas. Experimentell. Quellcode: [`ps4/`](ps4/) |
| **Crossplay PS3 ↔ PS4** | Gleiche Server, Freunde, Privatchats und Sprachkanäle; kleines PS3-/PS4-Schild neben Namen |
| **Entdecken über Konsolen** | Öffentliche PS3- und PS4-Server in einer Liste, jeweils mit Schild |
| **Privacy Shield** | Standardmäßig an: Keine Konsole verbindet sich direkt mit deiner IP – alles läuft über den Orbit-Tunnel oder einen Vermittler. [Details](docs/PRIVACY-SHIELD.md) |
| **Forward Secrecy** | Frischer Schlüssel pro Verbindung zwischen zwei 1.3-Konsolen |
| **Cover: erst fragen** | Cover auf deiner Konsole werden immer gezeigt; offizielle Cover werden erst nach deinem *Ja* geladen |
| **PS4-Hintergrund-Nachrichten** | Experimentelles GoldHEN-Plugin: neue Nachrichten als Meldung, während du spielst |
| **Fehler behoben** | Stimme konnte zwischen verschiedenen Compilern zu Rauschen werden (PS3 ↔ PS4), Shield-Lücke im PS3-Benachrichtigungs-Plugin, Thread-Fehler, Tonausgabe der PS4 |

> [!NOTE]
> **1.3.0 ist eine Vorschau und wurde noch nicht auf einer echten PS3 oder PS4 getestet** (nur am PC: 107 automatische Tests, Sanitizer, Fuzzing). Enthält alles aus 1.2.1 (nicht einzeln veröffentlicht). Probleme bitte in [Issues](https://github.com/C2V4ZA/ORBIT/issues) melden.

### PS4: Installation und Hintergrund-Nachrichten
1. **ORBIT-PS4-1.5.1.pkg** mit dem Paket-Installer von GoldHEN (oder Debug-Einstellungen › Package Installer) installieren.
2. Nachrichten beim Spielen (optional, experimentell): braucht **GoldHEN 2.3+** mit eingeschaltetem *Plugins laden*. In ORBIT: **Einstellungen › Benachrichtigungen › Hintergrund-Plugin installieren**. ORBIT kopiert `orbit_notify.prx` nach `/data/GoldHEN/plugins/` und fügt eine Zeile unter `[default]` in `/data/GoldHEN/plugins.ini` ein (Sicherung `plugins.ini.orbit-backup`). *Entfernen* löscht genau diese Zeile wieder. Aktiv ab dem nächsten Spielstart; Protokoll in `/data/orbit/plugin-log.txt`.

## Neu in 1.2.1

| | |
|---|---|
| **Spiele-Cover** | Hüllen-Cover deiner installierten Spiele, auf der PS3 von [GameTDB](https://www.gametdb.com) geladen – zuerst das Cover in deiner Sprache |
| **Spiele-Seite** | Kacheln im Hochformat, vom Cover ausgefüllt; ✕ auf ein Spiel öffnet *Server zu diesem Spiel finden*, *Freunde einladen*, *Communitys entdecken* |
| **Home** | Zeigt **automatisch dein zuletzt gespieltes Spiel**; neue Reihe **Deine Server** für den schnellen Zugriff auf deine Communitys |
| **Server verlassen** | Klappt jetzt auch, wenn die PS3 des Servers aus ist – sie erfährt es, sobald sie wieder online ist |
| **Polski** | 10. Sprache, mit polnischer Tastatur und Wortvorschlägen |
| **Fehler behoben** | Lange russische/ukrainische Texte werden nicht mehr abgeschnitten, UTF-8-sichere Texte überall, weniger Neuzeichnen |

> [!NOTE]
> **1.2.1 ist eine Vorschau.** Getestet am PC (automatische Tests, Sanitizer) und im Emulator RPCS3, noch nicht auf einer echten PS3. Probleme bitte unter [Issues](https://github.com/C2V4ZA/ORBIT/issues) melden. ORBIT 1.2.0 bietet dieses Update selbst an: *Einstellungen › Über Orbit › Nach Updates suchen*.

## Neu in 1.2.0

| | |
|---|---|
| **Neue Oberfläche** | Glas-Design, gemeinsame obere Leiste (L1/R1), Spotlight-Startseite, 8 Designs, neues Intro, Klänge, Emoji-Tastatur, Nicht stören |
| **Entdecken** | Öffentliche Communitys auf verbundenen PS3s – Suche, Filter, Sortierung, Details, Online/Offline-Anzeige, gespeicherte Liste, wenn ein Gastgeber offline ist |
| **Spiele** | Deine installierten PS3-Spiele und welche Freunde sie angeben oder gerade spielen |
| **Hintergrund-Benachrichtigungen** | Neue Nachrichten erscheinen oben rechts im XMB und in Spielen – auch wenn ORBIT geschlossen ist (Plugin) |
| **Profilbilder** | Vom USB-Stick oder vom **Handy** (QR-Code scannen) |
| **Animierte Bilder** | GIF-Profilbilder und Server-Icons (max. 10 Bilder/s, 15 s, 150 Bilder), Pause bei hoher Last, Einstellung *Bewegung reduzieren* |
| **Server-Aussehen** | Eigenes Bild oder animiertes Icon, Symbol, Farbe, Banner, Zurücksetzen, Vorschau mit Zuschnitt, **Änderungsprotokoll** – nur Besitzer und Rollen mit *Server verwalten*, geprüft vom Gastgeber |
| **Moderation** | Meldungen, Meldeliste für Moderatoren, zeitlich begrenzte Sperren (1 / 7 / 30 Tage / bis aufgehoben), Namensfilter |
| **Sprachen** | Deutsch, English, Français, Español, Italiano, Português, **Русский, Українська, Norsk bokmål** – Pluralformen, kyrillische und nordische Tastatur, lokale Wortvorschläge |
| **Signierte Updates** | ORBIT prüft auf Ed25519-signierte Updates; nichts wird von selbst installiert |

Alles aus 1.0.3 ist weiterhin da: Freunde, private und Gruppenchats, Offline-Nachrichten, Community-Server mit Kategorien, Rollen und Rechten, Sprachkanäle, Profile. Alle Änderungen: [CHANGELOG.md](CHANGELOG.md)

> [!NOTE]
> **1.2.0 ist neu.** Die Hintergrund-Benachrichtigungen wurden auf einer echten PS3 bestätigt. Die meisten anderen 1.2-Funktionen wurden am PC getestet (automatische Tests, Sanitizer, Fuzzing) und werden gerade noch auf echter PS3-Hardware getestet. Probleme bitte unter [Issues](https://github.com/C2V4ZA/ORBIT/issues) melden.

## Screenshots

<table>
<tr>
<td width="50%"><img src="docs/screenshots/discover.png" alt="Entdecken: Community-Karten mit Online- und Gastgeber-offline-Anzeige"><br><sub><b>Entdecken</b> – PS3- und PS4-Communitys finden, auch wenn ein Gastgeber offline ist</sub></td>
<td width="50%"><img src="docs/screenshots/games.png" alt="Spiele: Raster der installierten PS3-Spiele"><br><sub><b>Spiele</b> – deine PS3-Spiele und was Freunde spielen</sub></td>
</tr>
<tr>
<td><img src="docs/screenshots/servers.png" alt="Community-Server mit Kategorien, Text- und Sprachkanälen und Chat"><br><sub><b>Community-Server</b> – Kanäle, Rollen, Sprache</sub></td>
<td><img src="docs/screenshots/phone-picture.png" alt="Profilbild vom Handy: QR-Code und Warteanzeige"><br><sub><b>Profilbild vom Handy</b> – scannen, auswählen, fertig</sub></td>
</tr>
<tr>
<td><img src="docs/screenshots/privacy-shield.png" alt="Datenschutz-Einstellungen mit eingeschaltetem Privacy Shield"><br><sub><b>Privacy Shield</b> – deine IP bleibt verborgen, nur über Tunnel oder Vermittler</sub></td>
<td><img src="docs/screenshots/covers-question.png" alt="Frage beim ersten Start zu offiziellen Spiel-Covern"><br><sub><b>Cover</b> – erst fragen, dann laden</sub></td>
</tr>
</table>

<sub>Alle Screenshots stammen vom Oberflächen-Renderer von ORBIT 1.3.0 (derselbe C-Code wie auf der PS3) mit Beispielnamen und -nachrichten.</sub>

## Sprachen

Vollständig: **Deutsch, English, Français, Español, Italiano, Português, Русский, Українська, Norsk bokmål, Polski** (neu in 1.2.1).

Die Sprachseite zeigt auch, welche Sprachen **noch nicht verfügbar** sind, und warum: Japanisch, Koreanisch, Chinesisch und Hindi brauchen eine Schrift, die ORBIT noch nicht mitbringt; Arabisch braucht Rechts-nach-links-Text und Buchstabenverbindungen; die übrigen europäischen Sprachen sind noch nicht übersetzt. ORBIT zeigt eine Sprache nie als vollständig an, wenn sie es nicht ist.

## 24/7-Server

Seit 1.5 kann jeder in ORBIT einen **24/7-Server** erstellen (Server erstellen › 24/7-Server). Er läuft auf dem ORBIT-Server und ist rund um die Uhr online, auch wenn alle Konsolen aus sind. Die offizielle **ORBIT Lounge** ist ebenfalls immer online. Server auf einer Konsole sind online, solange diese Konsole ORBIT ausführt. Eine eigene ORBIT-Cloud kannst du auch betreiben: [docs/CLOUD.md](docs/CLOUD.md).

## Herunterladen & installieren

1. **[Orbit-PS3-1.5.1.pkg](https://github.com/C2V4ZA/ORBIT/releases/tag/v1.5.1)** herunterladen (Titel-ID `ORB000001`).
2. Auf einen FAT32-USB-Stick kopieren und mit dem **Package Manager** auf einer PS3 mit **CFW oder HEN** installieren.
3. **Orbit Chat** in der Spalte „Spiel“ starten.

Deine Daten aus 1.0.x bleiben erhalten. Ausführlich: **[Anleitung (Deutsch)](docs/Anleitung-DE.md)** · [Installation (Englisch)](docs/INSTALLATION.md)

> [!WARNING]
> Beim Update bleiben Freunde, Server, Nachrichten und Name erhalten. **Zurück auf eine ältere Version ist nicht möglich.**

## Hintergrund-Benachrichtigungen, Spiel-Anzeige & Cover

Nichts extra herunterladen: **Die Plugins sind im ORBIT-Paket enthalten**, ORBIT installiert sie für dich.

**Hintergrund-Benachrichtigungen** (neue Nachrichten oben rechts im XMB und in Spielen, auch wenn ORBIT geschlossen ist)
1. ORBIT starten › **Einstellungen › Benachrichtigungen** › **Hintergrund-Plugin installieren**.
2. **Neue Nachrichten oben rechts zeigen** einschalten (wahlweise *Nachrichtentext anzeigen*).
3. **PS3 neu starten.** Braucht Cobra/webMAN (CFW) oder PS3HEN – ORBIT legt `/dev_hdd0/plugins/orbit_notify.sprx` an und trägt es in `boot_plugins.txt` / `boot_plugins_hen.txt` ein.
4. Entfernen: gleiches Menü › **Hintergrund-Plugin entfernen**, dann neu starten.

**Spiel-Anzeige** (experimentell, nur für Freunde, standardmäßig aus): Einstellungen › Benachrichtigungen › **Erkennungs-Plugin installieren** (eigenes `orbit_presence.sprx`), dann PS3 neu starten. Noch nicht auf einer echten PS3 getestet.

**Spiele-Cover**: nichts zu installieren. Mit Internet lädt ORBIT das Cover jedes installierten Spiels über die Title ID von [GameTDB](https://www.gametdb.com) – nur die Title ID verlässt deine PS3. Ausschalten oder alle Cover neu laden: **Einstellungen › Datenschutz** (*Spiel-Cover herunterladen*, *Cover neu laden*). Spiele ohne Cover bei GameTDB behalten ihr normales Symbol; fehlende Cover kann man bei GameTDB ergänzen. Im Paket sind keine Cover-Bilder enthalten.

## Gut zu wissen

- Ein Server ist nur erreichbar, solange ORBIT auf der Gastgeber-PS3 läuft (24/7-Server sind geplant, siehe oben).
- Die Verbindungen zwischen den Konsolen sind verschlüsselt, aber **die Gastgeber-PS3 kann die Nachrichten ihrer eigenen Server und privaten Chats lesen** – ORBIT verspricht keine Ende-zu-Ende-Verschlüsselung. Siehe [docs/PRIVACY.md](docs/PRIVACY.md).
- Bilder werden von ORBITs eigenen, strengen PNG-, JPEG- und GIF-Lesern geprüft; nur eine neu kodierte 96 × 96-Version verlässt deine PS3, nie die Originaldatei.
- Kein Sprachchat während eines Spiels (die PS3 führt nur ein Programm gleichzeitig aus). Hintergrund-Benachrichtigungen funktionieren aber in Spielen.
- Der PS5-Controller kann als Mikrofon genutzt werden; über seinen Lautsprecher kann der Sprachchat nicht wiedergegeben werden. Mehr: [docs/AUDIO.md](docs/AUDIO.md)
- Alle Grenzen und bekannten Probleme: [docs/FAQ.md](docs/FAQ.md) · [docs/TROUBLESHOOTING.md](docs/TROUBLESHOOTING.md)

## Mit KI-Unterstützung entwickelt

ORBIT wurde mit **umfangreicher Hilfe künstlicher Intelligenz** entwickelt: Architektur, C-Programmierung, Funktionen, Oberfläche, Netzwerk, Audio, Fehlersuche, Tests, Übersetzungen, Dokumentation und Release-Vorbereitung. Die Idee, die kreative Richtung und die wichtigen Entscheidungen kommen vom menschlichen Entwickler, der die Versionen auf echter PlayStation-3-Hardware testet. Wir sagen das offen, weil du wissen sollst, wie die Software entstanden ist, die du installierst.

## Lizenz & Rechtliches

ORBIT ist freie Software unter der [GPL-3.0-or-later](LICENSE). Fremdkomponenten und ihre Lizenzen: [THIRD-PARTY.md](THIRD-PARTY.md).

ORBIT ist ein unabhängiges Homebrew-Projekt und **steht in keiner Verbindung zu Sony Interactive Entertainment**. „PlayStation“ und „PS3“ sind Marken der jeweiligen Inhaber und werden nur zur Beschreibung der Kompatibilität genannt.

<div align="center"><br><img src="assets/branding/orbit-mark.svg" alt="ORBIT-Logo" width="56"><br><sub>ORBIT — PlayStation-3-Spieler wieder verbinden.</sub></div>
