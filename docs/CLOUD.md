# ORBIT Cloud – der Server, der immer online ist

Läuft seit 01.12.2026 auf dem one.com Cloud Server S (Ubuntu, 81.88.23.210).

## Was dort läuft
| Dienst | Port | Aufgabe |
|---|---|---|
| `orbit-relay` | 31400/TCP | Vermittler: Konsolen verbinden sich, ohne sich gegenseitig ihre IP-Adresse zu zeigen |
| `orbit-cloud` | – (nur über das Relay) | ORBIT-Host ohne Bildschirm (`tools/orbit_cloud.c`); speichert Server und Nachrichten |
| `orbit-dird` | 8470/TCP | Discover-Liste (signiert) + anonyme Tageszahl der Apps |
| `orbit-dashboard` | nur 127.0.0.1:8480 | Dashboard für dich, nur per SSH-Schlüssel erreichbar |

Installiert mit `tools/cloud/install.sh`. Alle Dienste laufen als eigener Benutzer `orbit` in einer
systemd-Sandbox (kein Schreibzugriff aufs System, keine Rechte, Speicherlimit, Neustart bei Absturz).

## ORBIT Lounge
Offizieller Server, öffentlich in Discover. Einladungscode: **BQP2P-5ABTS-ZEAPZ-FL3GB**
(ein Relay-Code: funktioniert mit eingeschaltetem Privacy Shield).

So wirst du dort Admin:
1. Mit dem Code beitreten.
2. Auf dem Server `sudo orbit-ctl members 1` ausführen und deine Nutzernummer ablesen.
3. `sudo orbit-ctl give-role 1 <Nummer> 1` ausführen (Rolle 1 = Admin).

Weitere Befehle: `sudo orbit-ctl` ohne Argumente (status, create-full, invite, roles, public,
describe, welcome, read, take-role, delete, kick).

## Dashboard
Unter Windows: `powershell -File tools\cloud\orbit-dashboard.ps1`. Das öffnet einen SSH-Tunnel
mit deinem Schlüssel `orbit_vps` und danach den Browser auf http://127.0.0.1:8480. Angezeigt werden:
* ORBIT-Apps pro Tag
* Mitglieder und wer online ist
* Konsolen am Relay
* Communities in Discover
* Zustand der Dienste

## Schutz vor Doxxing
* Privacy Shield: Konsolen verbinden sich nur über das Relay. Kein Nutzer sieht die IP-Adresse
  eines anderen, und der Cloud-Host nimmt keine direkten Verbindungen an.
* Das Relay schreibt keine IP-Adressen ins Log. Mit `--quiet` loggt es nur Warnungen, also auch
  nicht, wer wann beitritt.
* Discover speichert keine Adressen. Die Tageszahl entsteht über einen täglich neuen
  Zufallsschlüssel; gespeichert wird nur die Zahl. Die Liste ist signiert, die App prüft die
  Signatur mit dem eingebauten Schlüssel.
* Eingehende Ports sind nur 22, 31400 und 8470 (ufw). SSH geht nur mit Schlüssel, Root-Login ist
  aus. fail2ban und automatische Sicherheitsupdates sind aktiv.
* Systemlogs werden nach 7 Tagen gelöscht. Das Dashboard ist aus dem Internet nicht erreichbar.
* Grenze: Die Verbindungen sind verschlüsselt (TLS), aber nicht Ende-zu-Ende. Wer den Server
  betreibt (du), könnte die Servernachrichten lesen (siehe next/E2EE.md).

## Nachrichten und Backups
Nachrichten liegen in `/var/lib/orbit-cloud` und bleiben nach Neustarts erhalten (getestet).
Jeden Tag sichert `/etc/cron.daily/orbit-backup` alles nach `/var/backups/orbit` und behält die
Kopien 14 Tage.

## App
* Konsolen-Builds (PS3 und PS4) haben ab dem nächsten Build Discover fest eingebaut
  (`ORBIT_DIRECTORY_URL`/`_PUB` in include/orbit.h). Die Datei `directory.cfg` überschreibt das,
  `directory.off` schaltet es aus. PC-Tests kontaktieren den Server nie.
* Eigene Server immer erreichbar machen: In den ORBIT-Einstellungen als Vermittler/Relay
  `81.88.23.210:31400` eintragen. Dann gibt die Konsole Relay-Codes aus, die auch mit Shield gehen.

## Aktualisieren
Den Quellcode als tar hochladen, nach /opt/orbit/src entpacken und
`sudo bash orbit-ps3/tools/cloud/install.sh 81.88.23.210` ausführen. Die Daten bleiben erhalten.

## Grenzen
* Ein Cloud-Host kennt höchstens 32 verschiedene Nutzer insgesamt (ORBIT_USERS, wie eine PS3).
  Für mehr: eine zweite Instanz mit eigenem Datenordner und Port.
* orbit-dird arbeitet einen Abruf nach dem anderen ab. Bei sehr vielen Nutzern gehört ein
  TLS-Proxy davor.
