<div align="center">

<img src="assets/branding/orbit-banner.svg" alt="ORBIT — La communication moderne pour PlayStation 3 et PlayStation 4" width="100%">

<br>

**Texte. Voix. Amis. Communautés. PS3 et PS4, enfin connectées.**

[![Dernière version](https://img.shields.io/github/v/release/C2V4ZA/ORBIT?label=derni%C3%A8re&color=4f8cff&style=flat-square)](https://github.com/C2V4ZA/ORBIT/releases/latest)
![Plateforme](https://img.shields.io/badge/plateforme-PlayStation%203-0d0f13?style=flat-square)
![CFW / HEN](https://img.shields.io/badge/fonctionne%20sur-CFW%20%7C%20HEN-a66bff?style=flat-square)
![Langues](https://img.shields.io/badge/langues-9-39d98a?style=flat-square)
[![Licence](https://img.shields.io/badge/licence-GPL--3.0--or--later-4f8cff?style=flat-square)](LICENSE)

[English](README.md) · [Deutsch](README-DE.md) · **Français** · [Español](README-ES.md)

[**⬇ Télécharger ORBIT 1.5.1**](https://github.com/C2V4ZA/ORBIT/releases/tag/v1.5.1) &nbsp;·&nbsp; [Installation](docs/INSTALLATION.md) &nbsp;·&nbsp; [Fonctions](docs/FEATURES.md) &nbsp;·&nbsp; [FAQ](docs/FAQ.md) &nbsp;·&nbsp; [Historique](CHANGELOG.md)

</div>

---

> [!IMPORTANT]
> **Nouveau compte officiel.** ORBIT a d'abord été publié par son créateur sous le compte GitHub **C2V3ZA**. L'accès à ce compte a été perdu à cause d'un problème avec son adresse e-mail, puis le compte a été supprimé. **C2V4ZA est le nouveau compte officiel du même créateur** – ce n'est ni un fork ni une copie, et ORBIT n'est pas abandonné. [Lire l'annonce complète](docs/ACCOUNT-MIGRATION.md#français).

## Qu'est-ce qu'ORBIT ?

ORBIT est une application homebrew indépendante qui apporte une communication moderne à la PlayStation 3 et à la PlayStation 4 : chat textuel, chat vocal, amis, messages privés et serveurs communautaires avec salons et rôles – de console à console, avec crossplay PS3 ↔ PS4.

- **Sans compte, sans mot de passe.** Chaque console se connecte avec sa propre clé secrète.
- **Sans réglage du routeur, sans PC.** Par Internet, ORBIT ouvre son propre tunnel. Le **Privacy Shield** (activé par défaut) garantit qu'aucune autre console ne se connecte directement à ton adresse IP.
- **Tes données restent sur tes consoles.** Chaque serveur est hébergé par la PS3 ou PS4 qui l'a créé. Seule exception : l'**ORBIT Lounge** officiel, un serveur communautaire toujours en ligne géré par le projet ORBIT (voir plus bas).
- **Parle ta langue.** 10 langues, choisies automatiquement selon la langue du système.

<div align="center">
<img src="docs/screenshots/languages/home-fr.png" alt="ORBIT 1.3.0 en français : accueil avec Spotlight, amis en ligne, messages et tes serveurs" width="88%">
<br><sub>Accueil d'ORBIT 1.3.0 – rendu par le vrai code d'interface de l'application avec des données d'exemple.</sub>
</div>

## Nouveautés de la 1.5.1 : discussions entre amis chiffrées, Internet PS4, relais

- **Discussions entre amis chiffrées de bout en bout** – seuls toi et ton ami pouvez lire le texte.
- **✕ sur un ami** passe à *Messages* et ouvre votre discussion.
- **« écrit … »**, **Nouveautés** après chaque mise à jour, corrections du **relais** (bascule automatique vers le relais officiel, port 31400 puis 443).
- **PS4 :** Internet fonctionne, OPTIONS quitte proprement, notifications, liste des jeux installés.

Testé sur une vraie PS3 et PS4. Problème connu : les notifications PS4 ont encore un bug. Tout : [CHANGELOG.md](CHANGELOG.md).

## Nouveautés de la 1.5.0 : serveurs 24/7 pour tous

**Créer un serveur › Serveur 24/7 (ORBIT Cloud)** : ton serveur tourne sur le serveur ORBIT et **reste en ligne même quand ta console est éteinte**. Tu en es admin, les salons portent des noms dans ta langue, et ça marche sur PS3 et PS4. C'est gratuit, sans compte. Chaque serveur reste léger (environ 8 Mo de RAM, quelques Ko sur le disque, images jusqu'à 16 Mo), pour que beaucoup de joueurs puissent en avoir un. Les serveurs sur ta console fonctionnent comme avant.

## Nouveautés de la 1.4.0

| | |
|---|---|
| **Images dans le chat** | Envoie des captures d'écran et des photos dans chaque salon textuel et chat privé : □ dans le chat, choisis une image du dossier de captures de la console ou d'une clé USB, ajoute un texte si tu veux. Tout le salon la voit ; ✕ › *Voir l'image* l'ouvre en plein écran |
| **Images et vie privée** | Le fichier d'origine ne quitte jamais ta console : ORBIT redessine l'image (max. 640 × 360, sans métadonnées, sans position, sans nom de fichier) et n'envoie que cette copie. Seuls les membres qui peuvent lire le message peuvent la charger |
| **Internet sans configuration** | ORBIT utilise maintenant par défaut le relais officiel ORBIT : les invitations marchent pour tous avec le **Privacy Shield** activé, sans PC ni réglages du routeur |
| **Découvrir dans le monde entier** | La liste Découvrir vient maintenant de l'annuaire officiel et signé d'ORBIT : serveurs publics PS3 et PS4 de partout, sans configuration |
| **ORBIT Lounge – toujours en ligne** | Le serveur communautaire officiel tourne 24 h/24, même quand toutes les consoles sont éteintes. Rejoins-le dans **Découvrir** ou avec le code `BQP2P-5ABTS-ZEAPZ-FL3GB` |
| **Compatible** | Les consoles en 1.3 et 1.2 discutent toujours avec la 1.4 : elles voient un court texte *[Image]* à la place de l'image |

> [!NOTE]
> **La 1.4.0 est une préversion.** Testée sur PC (116 tests automatiques, dont deux consoles qui échangent une image et une image envoyée par Internet via le relais ORBIT au serveur permanent). Pas encore testée sur une vraie PS3 ou PS4. Signale les problèmes dans [Issues](https://github.com/C2V4ZA/ORBIT/issues).

**Serveurs officiels ORBIT et vie privée :** le relais ORBIT ne fait que transmettre des connexions chiffrées ; les consoles ne voient jamais l'adresse IP des autres. La liste Découvrir compte seulement combien de consoles l'ont ouverte par jour, avec une clé qui change chaque jour – aucune adresse IP n'est enregistrée.

## Nouveautés de la 1.3.0

| | |
|---|---|
| **ORBIT sur PS4** | Première version publique pour PS4 jailbreakée (GoldHEN), compilée avec la chaîne libre OpenOrbis – 1080p natif, transitions, verre dépoli. Expérimental. Code : [`ps4/`](ps4/) |
| **Crossplay PS3 ↔ PS4** | Mêmes serveurs, amis, messages privés et salons vocaux ; petit badge PS3 / PS4 à côté des noms |
| **Découvrir entre consoles** | Serveurs publics PS3 et PS4 dans une seule liste, chacun avec son badge |
| **Privacy Shield** | Activé par défaut : aucune console ne se connecte directement à ton IP – tout passe par le tunnel Orbit ou un relais. [Détails](docs/PRIVACY-SHIELD.md) |
| **Confidentialité persistante** | Une nouvelle clé par connexion entre deux consoles 1.3 |
| **Jaquettes : d'abord demander** | Les jaquettes déjà sur la console sont toujours affichées ; les officielles ne sont téléchargées qu'après ton *Oui* |
| **Messages en arrière-plan sur PS4** | Plugin GoldHEN expérimental : nouveaux messages en notification pendant que tu joues |
| **Corrections** | La voix pouvait devenir du bruit entre compilateurs différents (PS3 ↔ PS4), faille du Shield dans le plugin de notifications PS3, sécurité des threads, sortie audio PS4 |

> [!NOTE]
> **La 1.3.0 est une préversion, pas encore testée sur une vraie PS3 ou PS4** (seulement sur PC : 107 tests automatiques, sanitizers, fuzzing). Elle contient tout de la 1.2.1, qui n'a pas été publiée séparément. Signale les problèmes dans [Issues](https://github.com/C2V4ZA/ORBIT/issues).

## Nouveautés de la 1.2.1

| | |
|---|---|
| **Jaquettes de jeux** | Les jaquettes de tes jeux installés, téléchargées sur ta PS3 depuis [GameTDB](https://www.gametdb.com) – d'abord celle de ta langue |
| **Page Jeux** | Tuiles en format portrait remplies par la jaquette ; ✕ sur un jeu ouvre *Trouver des serveurs pour ce jeu*, *Inviter des amis*, *Découvrir des communautés* |
| **Accueil** | Affiche **automatiquement ton dernier jeu joué** ; nouvelle rangée **Tes serveurs** pour accéder vite à tes communautés |
| **Quitter un serveur** | Fonctionne même quand la PS3 hôte est éteinte – elle en est informée dès son retour |
| **Polski** | 10e langue, avec clavier polonais et suggestions de mots |
| **Corrections** | Les longs textes russes/ukrainiens ne sont plus coupés, textes UTF-8 sûrs partout, moins de redessins |

> [!NOTE]
> **La 1.2.1 est une préversion.** Testée sur PC (tests automatiques, sanitizers) et dans l'émulateur RPCS3, pas encore sur une vraie PS3. Signale les problèmes dans les [Issues](https://github.com/C2V4ZA/ORBIT/issues). ORBIT 1.2.0 propose cette mise à jour tout seul : *Paramètres › À propos d'Orbit › Rechercher des mises à jour*.

## Nouveautés de la 1.2.0

| | |
|---|---|
| **Nouvelle interface** | Design en verre, barre supérieure commune (L1/R1), accueil Spotlight, 8 thèmes, nouvelle intro, sons, clavier emoji, Ne pas déranger |
| **Découvrir** | Communautés publiques sur les PS3 connectées – recherche, filtres, tri, détails, badges en ligne/hors ligne, liste enregistrée quand un hôte est hors ligne |
| **Jeux** | Tes jeux PS3 installés, et quels amis les indiquent ou y jouent |
| **Notifications en arrière-plan** | Les nouveaux messages s'affichent en haut à droite dans le XMB et en jeu – même quand ORBIT est fermé (plugin) |
| **Photos de profil** | Depuis une clé USB ou depuis ton **téléphone** (scanne le QR code) |
| **Images animées** | Avatars GIF et icônes de serveur (max. 10 img/s, 15 s, 150 images), pause en cas de charge, réglage *Réduire les animations* |
| **Apparence du serveur** | Icône fixe ou animée, symbole, couleur, bannière, réinitialisation, aperçu avec recadrage, **journal des modifications** – seulement le propriétaire et les rôles *Gérer le serveur*, vérifié par l'hôte |
| **Modération** | Signalements, liste des signalements pour les modérateurs, bannissements temporaires (1 / 7 / 30 jours / jusqu'à levée), filtre de noms |
| **Langues** | Français, English, Deutsch, Español, Italiano, Português, **Русский, Українська, Norsk bokmål** – formes du pluriel, claviers cyrillique et nordique, suggestions de mots locales |
| **Mises à jour signées** | ORBIT recherche des mises à jour signées Ed25519 ; rien ne s'installe tout seul |

Tout ce qui existait dans la 1.0.3 est toujours là : amis, discussions privées et de groupe, messages hors ligne, serveurs communautaires avec catégories, rôles et permissions, salons vocaux, profils. Liste complète : [CHANGELOG.md](CHANGELOG.md)

> [!NOTE]
> **La 1.2.0 est nouvelle.** Les notifications en arrière-plan ont été confirmées sur une vraie PS3. La plupart des autres fonctions 1.2 ont été testées sur PC (tests automatiques, sanitizers, fuzzing) et sont encore en cours de test sur une vraie PS3. Merci de signaler les problèmes dans les [Issues](https://github.com/C2V4ZA/ORBIT/issues).

## Captures d'écran

<table>
<tr>
<td width="50%"><img src="docs/screenshots/discover.png" alt="Découvrir : cartes de communautés avec badges en ligne et hôte hors ligne"><br><sub><b>Découvrir</b> – trouve des communautés PS3 et PS4, même quand un hôte est hors ligne</sub></td>
<td width="50%"><img src="docs/screenshots/games.png" alt="Jeux : grille des jeux PS3 installés"><br><sub><b>Jeux</b> – tes jeux PS3 et ce à quoi jouent tes amis</sub></td>
</tr>
<tr>
<td><img src="docs/screenshots/servers.png" alt="Serveur communautaire avec catégories, salons textuels et vocaux et chat"><br><sub><b>Serveurs communautaires</b> – salons, rôles, voix</sub></td>
<td><img src="docs/screenshots/phone-picture.png" alt="Photo de profil depuis le téléphone : QR code et attente"><br><sub><b>Photo depuis ton téléphone</b> – scanne, choisis, c'est fait</sub></td>
</tr>
<tr>
<td><img src="docs/screenshots/privacy-shield.png" alt="Paramètres de confidentialité avec le Privacy Shield activé"><br><sub><b>Privacy Shield</b> – ton IP reste cachée, uniquement par tunnel ou relais</sub></td>
<td><img src="docs/screenshots/covers-question.png" alt="Question au premier lancement sur les jaquettes officielles"><br><sub><b>Jaquettes</b> – demander avant de télécharger</sub></td>
</tr>
</table>

<sub>Toutes les captures proviennent du moteur d'interface d'ORBIT 1.3.0 (le même code C que sur la PS3) avec des noms et messages d'exemple.</sub>

## Langues

Complètes : **Français, English, Deutsch, Español, Italiano, Português, Русский, Українська, Norsk bokmål, Polski** (nouveau dans la 1.2.1).

La page Langue indique aussi les langues **pas encore disponibles**, et pourquoi : le japonais, le coréen, le chinois et le hindi ont besoin d'une police qu'ORBIT ne fournit pas encore ; l'arabe a besoin du texte de droite à gauche et de la liaison des lettres ; les autres langues européennes ne sont pas encore traduites. ORBIT n'indique jamais une langue comme complète si elle ne l'est pas.

## Serveurs 24/7

Depuis la 1.5, tout le monde peut créer un **serveur 24/7** dans ORBIT (Créer un serveur › Serveur 24/7). Il tourne sur le serveur ORBIT et reste en ligne jour et nuit, même quand toutes les consoles sont éteintes. L'**ORBIT Lounge** officiel est aussi toujours en ligne. Un serveur sur une console est en ligne tant que cette console exécute ORBIT. Tu peux aussi héberger ton propre cloud ORBIT : [docs/CLOUD.md](docs/CLOUD.md) (en allemand).

## Télécharger & installer

1. Télécharge **[Orbit-PS3-1.5.1.pkg](https://github.com/C2V4ZA/ORBIT/releases/tag/v1.5.1)** (ID de titre `ORB000001`).
2. Copie-le sur une clé USB en FAT32 et installe-le avec le **Package Manager** sur une PS3 sous **CFW ou HEN**.
3. Lance **Orbit Chat** depuis la colonne Jeu.

Tes données de la 1.0.x sont conservées. Guide détaillé (anglais) : **[docs/INSTALLATION.md](docs/INSTALLATION.md)**

> [!WARNING]
> La mise à jour conserve tes amis, serveurs, messages et ton nom. **Revenir à une ancienne version n'est pas possible.**

## Notifications en arrière-plan, présence en jeu & jaquettes

Rien à télécharger en plus : **les plugins sont dans le paquet ORBIT** et ORBIT les installe pour toi.

**Notifications en arrière-plan** (nouveaux messages en haut à droite dans le XMB et en jeu, même ORBIT fermé)
1. Lance ORBIT › **Paramètres › Notifications** › **Installer le plugin d'arrière-plan**.
2. Active **Afficher les nouveaux messages en haut à droite** (et si tu veux *Afficher le texte du message*).
3. **Redémarre la PS3.** Nécessite Cobra/webMAN (CFW) ou PS3HEN – ORBIT crée `/dev_hdd0/plugins/orbit_notify.sprx` et l'ajoute à `boot_plugins.txt` / `boot_plugins_hen.txt`.
4. Pour le retirer : même menu › **Supprimer le plugin d'arrière-plan**, puis redémarre.

**Présence en jeu** (expérimental, amis uniquement, désactivé par défaut) : Paramètres › Notifications › **Installer le plugin de détection** (un `orbit_presence.sprx` séparé), puis redémarre la PS3. Pas encore testé sur une vraie PS3.

**Jaquettes** : rien à installer. Avec Internet, ORBIT télécharge la jaquette de chaque jeu installé via son Title ID depuis [GameTDB](https://www.gametdb.com) – seul le Title ID quitte ta PS3. Désactiver ou tout recharger : **Paramètres › Confidentialité** (*Télécharger les jaquettes*, *Actualiser les jaquettes*). Les jeux sans jaquette sur GameTDB gardent leur icône normale ; on peut ajouter les jaquettes manquantes sur GameTDB. Aucune image de jaquette n'est incluse dans le paquet.

## Bon à savoir

- Un serveur n'est joignable que tant qu'ORBIT tourne sur la PS3 qui l'héberge (les serveurs 24/7 sont prévus, voir ci-dessus).
- Les connexions entre consoles sont chiffrées, mais **la PS3 hôte peut lire les messages de ses propres serveurs et discussions privées** – ORBIT ne promet pas de chiffrement de bout en bout. Voir [docs/PRIVACY.md](docs/PRIVACY.md).
- Les images sont vérifiées par les lecteurs PNG, JPEG et GIF stricts d'ORBIT ; seule une version réencodée en 96 × 96 quitte ta PS3, jamais le fichier original.
- Pas de chat vocal pendant un jeu (la PS3 n'exécute qu'une application à la fois). Les notifications en arrière-plan fonctionnent en jeu.
- Le micro de la manette PS5 peut être utilisé pour parler ; son haut-parleur ne peut pas lire le chat vocal. Détails : [docs/AUDIO.md](docs/AUDIO.md)
- Toutes les limites et problèmes connus : [docs/FAQ.md](docs/FAQ.md) · [docs/TROUBLESHOOTING.md](docs/TROUBLESHOOTING.md)

## Créé avec l'aide de l'IA

ORBIT a été développé avec **une aide importante de l'intelligence artificielle** : architecture, programmation C, fonctions, interface, réseau, audio, recherche de bugs, tests, traductions, documentation et préparation des versions. L'idée, la direction créative et les décisions importantes viennent du créateur humain, qui teste les versions sur une vraie PlayStation 3. Nous le disons ouvertement, car tu dois savoir comment a été créé le logiciel que tu installes.

## Licence & mentions légales

ORBIT est un logiciel libre sous licence [GPL-3.0-or-later](LICENSE). Composants tiers et leurs licences : [THIRD-PARTY.md](THIRD-PARTY.md).

ORBIT est un projet homebrew indépendant et **n'est ni affilié à, ni approuvé par Sony Interactive Entertainment**. « PlayStation » et « PS3 » sont des marques de leurs propriétaires respectifs, utilisées ici uniquement pour décrire la compatibilité.

<div align="center"><br><img src="assets/branding/orbit-mark.svg" alt="Logo ORBIT" width="56"><br><sub>ORBIT — Reconnecter les joueurs PlayStation 3.</sub></div>
