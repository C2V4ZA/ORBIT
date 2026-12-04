# Changelog

All public releases of ORBIT. Downloads: [Releases](https://github.com/C2V4ZA/ORBIT/releases).

## [1.5.1] — Encrypted friend chats, PS4 internet and relay fixes

Tested on a real PS3 and a real PS4. **Known issue:** notifications on the PS4 still have a bug (see below).

### Added
- **End-to-end encrypted friend chats.** 1:1 chats with friends are encrypted on the console (X25519 + XChaCha20-Poly1305, key from both Orbit IDs, never from the host). Only the two of you can read the text; the host stores only ciphertext. A divider shows from where a chat is encrypted, a message that is not encrypted gets a clear "not encrypted" label, notifications show only "Encrypted message". Pictures are not encrypted yet.
- **Message your friends.** ✕ on a friend switches straight to *Messages* and opens your chat; the keyboard opens as soon as it is there. The chat lives on the ORBIT Cloud, so it works even when one console is off. If that is not possible, ORBIT tries the friend's console and then your own one.
- **"… is typing"** in chats.
- **What's new** is shown once after every update (again under *Settings › Update › What's new?*).
- **Crash trail:** if ORBIT closed unexpectedly, the next start shows the last steps, so a photo of the screen helps to find the bug.
- **PS4:** your installed games in the *Games* list, notifications on the home screen while ORBIT is open, and background notifications while ORBIT is closed through a GoldHEN payload (*Settings › Notifications*, needs GoldHEN 2.4b18.10+ with AutoRun; experimental).

### Fixed
- **Relay:** when the configured relay does not answer twice in a row, the console switches to the official ORBIT relay (port 31400, then **port 443** for networks that block 31400) and stays on the one that works. A "host offline" answer is no longer asked again on the second port, reconnects back off from 6 s to 30 s, and the more useful error reason is shown.
- **Relay server:** limits per address over time (new connections a minute, new server ids an hour), owners file written at most every 5 s, overlong lines no longer break a connection, LAN discovery answers the home network only.
- **PS4 internet:** the PS4 refuses `fcntl(O_NONBLOCK)` on sockets, so every outgoing connection (relay, tunnel, router setup) stopped before it started. Sockets now use `SO_NBIO`.
- **PS4:** OPTIONS quits ORBIT cleanly (it used to look like a crash); the hints show OPTIONS / TOUCHPAD.
- **24/7 servers:** creating one from a PS3 failed (the PS3 C library prints no `%zu`, so the request had no valid length), and slow answers from the ORBIT Cloud were given up after 3 s.
- **Discover / ORBIT Lounge** show "online" correctly when the console clock is wrong.
- **✕ on a friend did nothing** (the chat was searched on the wrong tab).
- **Leaving a server:** no "you were removed" note when you left yourself; leaving during a voice call ends the call first.
- Layout: long names no longer cut the Home title, and the footer bar always fits on the screen.

### Known issues
- **PS4 notifications:** there is still a bug with notifications on the PS4. A fix follows in the next update.

### Thanks
**n0tt_zx** for testing every PS4 build on real hardware and sending logs again and again.

## [1.5.0] — 24/7 servers for everyone · preview

Preview build: tested on the desktop (118 automated tests plus a 24/7 end-to-end run: relay, cloud manager and a console) and live on the ORBIT server. **Not yet tested on a real PS3 or PS4.**

### Added
- **24/7 servers (PS3 and PS4).** *Create server › 24/7 server (ORBIT Cloud)* asks the ORBIT cloud for a server and joins it at once:
  - The server runs on the ORBIT server and stays online when every console is off.
  - The person who creates it becomes **Admin**.
  - Channels are named in the console's language.
  - Joining goes through the ORBIT relay with the Privacy Shield on.
- **Small footprint per server.** Each 24/7 server is its own small host: about 8 MB RAM (the headless build keeps only 2 connection slots instead of 16) and a few KB on disk.
- **Picture limit per server.** 16 MB per 24/7 server. When it is full, the oldest pictures are removed and their messages keep their text.
- **Fair use.** At most 3 new 24/7 servers per internet connection and day (counted with a daily random key, no IP addresses stored). Servers nobody joined within a day are removed.
- **Operator tools.** `orbit_cloud_manager.py` (start, restart after a crash, clean-up), `orbit-servers-ctl` (list, manage, remove) and dashboard tiles for number, RAM and disk of all 24/7 servers ([docs/CLOUD.md](docs/CLOUD.md), German).

### Changed
- Relay and directory service accept a `--trust` address, so the cloud hosts on the same machine are not limited by the per-address limits.

## [1.4.1] — "Offline" fix · preview

### Fixed
- **"Offline" although the console is online** (reported on a PS4): when the system did not report the console's LAN address, ORBIT showed `127.0.0.1` and *Offline* even with a working relay or tunnel. ORBIT now finds the address itself (from the routing table, no data sent), and a working relay or tunnel always counts as *Internet*.
- **Stuck at "Internet tunnel: starting …"**: the free bore.pub tunnel that ORBIT 1.3 relies on is currently unreachable. 1.4.x does not need it: it connects through the official ORBIT relay. **If you are on 1.3, please update.**

## [1.4.0] — Pictures in chat & always-on ORBIT · preview

Preview build: tested on the desktop (116 automated tests, including two complete apps exchanging a chat picture, and a picture sent over the internet with the Privacy Shield on, through the ORBIT relay to the always-on server and loaded back). **Not yet tested on a real PS3 or PS4.** PS3 and PS4 builds come from the same code.

### Added
- **Pictures in chat** (PS3 and PS4): □ in a text channel or private chat opens a picture list – the console's screenshot/photo folder (PS3: `/dev_hdd0/photo`, `/dev_hdd0/PICTURE`; PS4: `/user/av_contents/photo`) and USB sticks, newest first. Preview, then *Send* or *Send with text*. In the chat the picture is shown under the message; ✕ › *View picture* opens it full screen. Sending needs a connection to the server (pictures are never queued on the console).
- **Picture privacy**: the picked file is never sent. ORBIT decodes it with its strict readers and redraws it as an ORBIT picture (max. 640 × 360 pixels, ≤ 384 KB, no metadata, no location, no file name). The server only hands it to members who can read a message showing it, and deletes it with the last such message.
- **Official ORBIT relay by default**: without your own `relay.txt`, ORBIT uses the ORBIT relay, so invitations work over the internet with the Privacy Shield on – no PC, no router settings. The relay only forwards encrypted connections and never shows a console's IP address to another.
- **Worldwide Discover**: the official, signed ORBIT directory is built in (PS3 and PS4). Its list is signed with a pinned key, so nobody in between can change it.
- **ORBIT Lounge**: the official community server, online 24/7 – in Discover or with the code `BQP2P-5ABTS-ZEAPZ-FL3GB`.
- **Run your own always-on ORBIT server**: `orbit-cloud` (headless host), install script with sandboxed systemd services, firewall, daily backups and a private usage dashboard. Guide: [docs/CLOUD.md](docs/CLOUD.md) (German).
- Directory server: anonymous daily count of consoles that opened Discover (a key that changes every day, no IP addresses stored).

### Compatibility
- 1.4 talks to 1.3 and 1.2 as before. Older versions see a short *[Picture]* text in the language of the sender instead of the picture; 1.4 hides that text under the picture.
- With your own `relay.txt` or `directory.cfg` (or `directory.off`) ORBIT keeps using your settings.

## [1.3.0] — Crossplay & Privacy Shield · preview

Preview build: tested on the desktop (107 automated tests, also under AddressSanitizer/UBSan and ThreadSanitizer, fuzzing, static analysis). **ORBIT 1.3.0 itself has not been tested on a real PS3 or PS4 yet.** It also contains everything from the unreleased 1.2.1 (below).

### Added
- **ORBIT for PS4** (first public build, experimental): the same app built with the open-source [OpenOrbis](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain) toolchain for jailbroken PS4 consoles (GoldHEN), native 1080p with transitions, frosted glass and motion. Source in [`ps4/`](ps4/). Earlier PS4 test builds ran on a real PS4; this release has not been checked on one yet.
- **Crossplay PS3 ↔ PS4**: PS3 and PS4 with ORBIT 1.3 share servers, friend lists, private chats and voice channels. A small **PS3** / **PS4** tag next to names. ORBIT 1.2.x on the PS3 can still join, without the tag.
- **Discover across consoles**: public servers of PS3 and PS4 in one list, each card tagged PS3 or PS4. A worldwide list needs a directory server (`orbit-dird`, see [docs/DIRECTORY.md](docs/DIRECTORY.md)).
- **Privacy Shield** (Settings › Privacy, **on by default**): no console ever connects to your own IP address – everything goes through the Orbit tunnel or an Orbit relay, voice included. Invitation and friend codes never contain your IP, no UPnP and no LAN discovery while it is on; if no tunnel or relay is reachable ORBIT refuses to connect instead of silently going direct. Details: [docs/PRIVACY-SHIELD.md](docs/PRIVACY-SHIELD.md).
- **Forward secrecy**: two consoles running 1.3 use a fresh key per connection (ECDHE-PSK). With 1.2 everything works as before.
- **Background messages in games on the PS4** (experimental): a GoldHEN plugin (`orbit_notify.prx`, GoldHEN 2.3+ with *Load plugins* on). Settings › Notifications › *Install background plugin* adds one line under `[default]` in `/data/GoldHEN/plugins.ini` (with a one-time backup) and *Remove* deletes exactly that line again. **Not tested on a real PS4 yet**; it logs every step to `/data/orbit/plugin-log.txt`.

### Changed
- **Game covers: ask first.** Covers already on the console (multiMAN, webMAN, stealthMAN, ManaGunZ folders, a USB `covers` folder) are always shown. Official covers from GameTDB are only downloaded after you answer *Yes* to a question at the first start (also after updating). Change it in Settings › Privacy.
- The PS3 build keeps the 1.2.1 layout and intro; the PS4-only effects are off on the PS3.

### Fixed
- PS4: no UI sounds on a real PS4 (reported for a test build). The audio port is now opened for the system user like other PS4 homebrew, with fallbacks; the result is shown in Settings › Audio. Not yet confirmed on hardware.
- Voice chat: the ADPCM encoder computed two samples in one expression with unspecified order – another compiler could turn the voice into noise (important for PS3 ↔ PS4, which use different compilers).
- With the Privacy Shield on, the PS3 background-notification plugin could still receive a friend's direct IP address from old codes; now it only gets tunnel or relay addresses.
- Thread-safety fixes found by ThreadSanitizer (voice "speaking" indicator, JSON parser error pointer, host language).

## [1.2.1] — Covers & Communities · not released separately

Included in 1.3.0. Preview build: tested on the desktop (automated tests, sanitizers) and in the RPCS3 emulator, not yet on real PS3 hardware.

### Added
- **Game covers**: box art for your installed games, downloaded on the PS3 from [GameTDB](https://www.gametdb.com) by Title ID. EU games use your language's cover first, then English, other EU languages and the US cover. Settings › Privacy: *Download game covers* (on by default) and *Refresh covers*. No cover images are shipped in the package.
- **Games page in box shape**: portrait tiles filled by the cover (7 × 2 per page, page counter). Without a cover the game icon sits on a tile in the game's colour.
- **Game menu** (✕ on a game): *Find servers for this game* (Discover searches the title without subtitle), *Invite friends*, *Discover communities*.
- **Home**: the hero shows the **last played game automatically**; *Find players* opens Discover with servers for that game.
- **Your servers** row on Home: your joined community servers (members, online, host offline, unread) – ✕ opens one; last card *Discover communities*.
- **Leave a server while its host PS3 is offline**: the server disappears at once, stays gone after a restart, and the host is told when it is back. *Leave server* is also at the end of Server settings.
- **Polski** – 10th interface language, with Polish keyboard and word suggestions.
- GameTDB credit and link in Settings › About.

### Fixed
- Long texts in Russian and Ukrainian were cut in Settings › About and in some dialogs.
- Text copies into fixed buffers never cut a character in half (UTF-8 safe everywhere).
- Fewer redraws: frames that would look identical are skipped (less work on the PS3).
- The update check compares three-part versions correctly (1.2.0 → 1.2.1).

### Changed
- The game strip on Home is replaced by *Your servers*; games are opened from the Games page.

## [1.2.0] — Next Update · preview

Preview build: most new features are tested on the desktop (automated tests, sanitizers, fuzzing), not yet on real PS3 hardware.

### Added
- Glass interface with a shared top bar, Spotlight Home, Discover and Games grids, 8 themes, new intro, UI sounds, emoji keyboard, Do not disturb.
- Discover: public communities on connected PS3s with search, filters, sorting, details, saved list for offline hosts; public directory support (server not online yet).
- Games page (installed PS3 games, friends who list or play them); experimental game presence plugin (friends only, off by default).
- Background notifications plugin: new messages top right in the XMB and in games.
- Profile pictures from USB or phone (QR code); animated GIF pictures for profiles and server icons (10 fps, 15 s, 150 frames), Reduce motion and Animated pictures settings.
- Server Appearance: own still/animated icon, symbol, colour, banner, reset, preview with crop, change log; permission checked by the host.
- Reports, moderator report list, timed bans, name rules and filter.
- Signed updates (Ed25519), nothing installs on its own.
- Languages: Italiano, Português, Русский, Українська, Norsk bokmål (9 in total); Language page with all 27 planned languages and their honest status; plural rules; Cyrillic and Nordic keyboards; local word suggestions.

### Security
- Own strict PNG, JPEG and GIF readers with limits against decompression bombs; only re-encoded 96 × 96 pictures leave the PS3; fuzz tests.
- Language files are checked line by line (placeholders must match English, strict UTF-8).
- Phone upload page: single-use token, 10-minute expiry, home network only.

### Known limits
- Servers are only online while the host PS3 runs ORBIT (24/7 servers are planned).
- Japanese, Korean, Chinese, Hindi (font) and Arabic (shaping) are not available yet.

## [1.0.3] — Major Community Update

The step from a simple group chat to a friends-and-communities platform for the PS3. Tested by the developer on real PlayStation 3 hardware.

### Added
- **Interface in four languages** (English, German, French, Spanish), chosen automatically from the PS3 system language; English fallback; manual choice in Settings.
- **New navigation** with five sections (Home, Friends, Messages, Servers, Settings) and a **message mode** (L2).
- **Friends:** 20-character friend code, requests (accept / decline), remove, block, persistent **Orbit ID** (Ed25519 identity bound to each PS3), shared servers, message, call, add to your server.
- **Private messages:** one-to-one and group chats, replies, editing, deleting, six reactions, search, mute, unread markers.
- **Offline queue:** messages wait on your PS3 (“Waiting for delivery”) and are delivered once the host is reachable.
- **Community servers:** categories, multiple text and voice channels, server template, description, welcome message, icon, colour, banner, public/private, private and announcement channels.
- **Roles & permissions:** Owner, Admin, Moderator, Member, custom roles, ten permissions – all checked by the host PS3.
- **Profiles:** avatar symbol, colour, about me, favourite game, custom status, Online / Away / Busy / Invisible.
- **Voice channels:** switch channels, per-person mute and volume (0–200 %), server-wide moderator mute.
- **Notifications** for requests, messages, mentions, calls, invitations and moderation, individually switchable.
- **Four themes:** Dark, Blue, Purple, Minimal.
- **Microphone test** (Settings › Audio) with level, noise floor and device information.
- **Keyboard layouts** for German, English, French and Spanish.

### Improved
- Voice playback runs in a high-priority thread with a larger buffer; if it is ever late, silence is played instead of repeated sound.
- Noise gate learns the background noise, so a constant hum is no longer transmitted.
- Lighter background work on the host (no full data copy for read-only requests, faster channel overview).
- Error messages from another PS3 appear in your own language.

### Changed
- 0.9.5 groups are converted to servers on first start (text channel with the old messages + voice channel). Data format version 2 – **no downgrade to 0.9.5**.
- Protocol version 10; 0.9.x clients are still served with basic features.
- The PS5 controller is used through the PS3's own USB audio handling (microphone supported, controller speaker not supported).

### Fixed
- Microphone audio could turn into constant noise in the internal 1.0 builds because an experimental DualSense driver took the controller away from the PS3; that driver is disabled in 1.0.3.
- Voice could turn into a buzzing sound in the internal 1.0 builds when the interface used too much processing time.

### Known limitations
- Servers are only available while ORBIT runs on the host PS3.
- No voice chat while a game is running.
- The host PS3 can read the messages it hosts (not strict end-to-end encryption).
- No Japanese, Korean or Chinese characters in the bundled font.
- Limits per PS3: 48 slots (servers, private chats, friend inbox), 32 people, 512 stored messages, 16 connected PS3s.

## Internal development (not released)

**1.0, 1.0.1 and 1.0.2** were internal development milestones on the way to 1.0.3. They were never published.

## [0.9.5] — Original Release

The first official public version.

- Text chat in groups with timestamps and saved history
- Voice chat (headset), keeps running in the XMB
- Groups with up to 32 people per host and 24 groups per PS3
- 20-character invitation codes
- Local network discovery, automatic UPnP/PCP, built-in internet tunnel (no PC, no router settings), optional relay
- Animated intro, own on-screen keyboard
- Saved conversations with backup copy, automatic reconnection
- German user interface

[1.0.3]: https://github.com/C2V4ZA/ORBIT/releases/tag/v1.0.3
[0.9.5]: https://github.com/C2V4ZA/ORBIT/releases/tag/v0.9.5
