<div align="center">

<br />

<img src="../assets/logo.png" width="88" height="88" alt="TailRemote" />

# TailRemote (fork)

**Voyez et contrôlez votre ordinateur depuis n’importe quel navigateur, via Tailscale ou votre réseau local.**

Un fork non officiel de [TailRemote par Lewis Orton](https://github.com/LewisOrton/tailremote), avec une fenêtre de bureau commune, un contrôle d’accès des spectateurs et une application Android.

**[Télécharger](https://github.com/Mailo037/tailremote/releases/latest)** &nbsp;·&nbsp; **[Journal des modifications](../../CHANGELOG.md)** &nbsp;·&nbsp; **[Projet d’origine](https://github.com/LewisOrton/tailremote)**

<sub>
<a href="../../README.md">English</a> · <a href="README.de.md">Deutsch</a> · <b>Français</b> · <a href="README.es.md">Español</a> · <a href="README.pt.md">Português</a> · <a href="README.ja.md">日本語</a> · <a href="README.ko.md">한국어</a> · <a href="README.zh-CN.md">简体中文</a> · <a href="README.zh-TW.md">繁體中文</a>
</sub>

</div>

<br />

Installez TailRemote sur l’ordinateur que vous voulez contrôler. Ouvrez ensuite son lien ou scannez son code QR sur un autre ordinateur, une tablette ou un téléphone. L’image et le son passent directement entre les deux appareils, sans compte TailRemote ni serveur cloud entre les deux.

## Ce que ce fork ajoute

Ce fork est parti de TailRemote 2.4.0.

- **Une seule fenêtre de bureau :** le Hub a le même design et le même code sur Windows, macOS et Linux.
- **Accès des spectateurs :** choisissez entre Contrôle total, Lecture seule et Demander d’abord. Vous pouvez modifier ou déconnecter un spectateur à tout moment.
- **Application Android :** enregistrez vos ordinateurs, scannez des codes QR, voyez qui est en ligne et si votre téléphone est connecté à Tailscale, répondez aux demandes de confirmation de Windows, éteignez et réveillez vos ordinateurs, et mettez à jour vos ordinateurs et l’application.
- **Voir votre téléphone (bêta) :** partagez l’écran d’un téléphone Android et regardez-le sur un autre appareil, sur le même Wi-Fi ou via Tailscale. Cliquez sur **Se connecter** à côté du téléphone dans la liste de votre PC Windows, et le téléphone vous demande de l’autoriser. Activez l’accessibilité Android pour le contrôler. À partir d’Android 10, le son de lecture peut aussi être partagé.
- **Carte du réseau :** voyez quels ordinateurs enregistrés sont sur le même LAN que le téléphone ou ce PC, dans l’application Android et le Hub de bureau.
- **Présence du téléphone (bêta) :** laissez les PC Windows enregistrés afficher le téléphone dans leur liste d’appareils et leur carte du réseau, et demander son écran avec une notification quand l’application est fermée.
- **Nouveau design du visualiseur :** gris et noir apaisants, avec une barre d’outils que vous pouvez déplacer ou ancrer à n’importe quel bord.
- **Vos noms et icônes d’appareils :** choisissez un nom, une icône ou votre propre image pour chaque ordinateur.

Le cœur rapide pour la vidéo, l’audio et le réseau vient du projet d’origine.

## Téléchargement

Récupérez les fichiers dans la [dernière version](https://github.com/Mailo037/tailremote/releases/latest).

| Système | Nécessite | Fichier | Taille |
| :--- | :--- | :--- | ---: |
| **Windows** | Windows 10 ou 11 (x64) | `windows-x64-setup.exe`, ou le `.zip` portable | 2,5 MB |
| **macOS** | macOS 13 ou plus récent, Apple Silicon | `macos-arm64.dmg` | 4,1 MB |
| **Linux** | Ubuntu 24.04+ ou Debian avec Wayland (amd64, arm64) | `.deb` | 2,5 MB |
| **Android** (visualiseur, partage d’écran en bêta) | Android 8 ou plus récent | `android.apk` | 0,6 MB |

Les tailles viennent de la version 2.11.0.

## Premiers pas

1. **Installez l’hôte** sur l’ordinateur que vous voulez contrôler.
   - **Windows :** lancez le fichier d’installation.
   - **macOS :** glissez TailRemote dans Applications, puis autorisez **Enregistrement de l’écran** et **Accessibilité**.
   - **Linux :** installez le `.deb` et lancez `systemctl --user enable --now tailremote-host.service`. Voir [linux/README.md](../../linux/README.md) pour les bureaux pris en charge.
2. **Choisissez une connexion.**
   - **Tailscale :** activez les certificats HTTPS dans la [console d’administration Tailscale](https://login.tailscale.com/admin/dns). Les deux appareils doivent avoir accès à votre tailnet.
   - **LAN / VPN :** passez TailRemote dans ce mode pour votre réseau domestique, Headscale, NetBird, ZeroTier ou WireGuard.
3. **Connectez-vous.** Ouvrez le lien affiché dans TailRemote ou scannez le code QR. Tout navigateur moderne convient.

Si la connexion reste bloquée à cause de règles Tailscale strictes ou d’un pare-feu, autorisez `tcp:7443` et `udp:*` du visualiseur vers l’hôte.

## Ce qu’il sait faire

- Diffuser l’écran en HEVC ou H.264 matériel, jusqu’à 120 fps
- Jouer le son de l’ordinateur
- Partager le presse-papiers et envoyer des fichiers par glisser-déposer
- Commandes tactiles pour téléphones et tablettes
- Ajouter des écrans virtuels, aussi pour les ordinateurs sans moniteur
- Mettre vos autres ordinateurs en veille, les éteindre et les réveiller, depuis la fenêtre de bureau et l’application Android
- Déverrouiller à distance l’écran de verrouillage sur Windows et macOS
- Lister, ouvrir et mettre à jour vos ordinateurs depuis le terminal, aussi avec des agents IA
- Répondre aux demandes de confirmation de Windows (UAC) depuis le visualiseur ou depuis une notification sur vos autres ordinateurs et votre téléphone Android, y compris avec le mot de passe ou le code PIN

Certaines fonctions dépendent de votre système et de votre carte graphique.

Double-cliquez sur un appareil pour vous y connecter. S’il est éteint, TailRemote le réveille d’abord et se connecte dès qu’il est allumé. Pour seulement le réveiller, utilisez son menu.

Le réveil utilise Wake-on-LAN. Il fonctionne le mieux depuis la veille. Après un arrêt, Wake-on-LAN doit être activé dans le BIOS de l’ordinateur, et beaucoup d’ordinateurs ne se réveillent alors que par câble réseau. Un Mac éteint ne peut pas être réveillé. Pour réveiller un ordinateur depuis un autre endroit, un autre ordinateur avec TailRemote doit être allumé dans son réseau.

## Les raccourcis vont à l’autre ordinateur

Sous Windows, un ordinateur que vous ouvrez depuis la fenêtre TailRemote reçoit aussi Alt+Tab, la touche Windows et ses raccourcis, Ctrl+Échap, Alt+F4 et Impr. écran. Cliquez d’abord dans son écran. Pour les utiliser de nouveau sur cet ordinateur, cliquez sur une autre fenêtre ou sur la barre des tâches. Ctrl+Alt+Suppr et les touches de volume restent toujours sur cet ordinateur. Les deux ordinateurs ont besoin de cette version. Dans un onglet du navigateur, et sur macOS et Linux, cela ne marche qu’en plein écran dans Chrome ou Edge.

## Voyez comment vos appareils sont connectés

Sous **Mes appareils**, le bouton en haut à droite passe de la liste à la carte. La carte montre cet ordinateur, vos autres appareils et le temps que chacun met à répondre. Faites glisser les appareils où vous voulez, ou faites glisser l’espace vide pour tourner toute la carte. Cliquez sur un appareil pour vous y connecter ou pour changer son nom et son icône.

Si **Réseau direct** est activé sur un appareil et qu’il est dans le même réseau, la carte montre une deuxième ligne pour **LAN**. Cliquez sur une ligne pour préférer ce chemin pour l’appareil, ou cliquez sur l’appareil et faites glisser le chemin en haut. TailRemote revient à Tailscale quand l’appareil ne répond pas sur le LAN. Tailscale reste le choix par défaut car il chiffre tout. Sur le LAN, la page et le code d’accès sont envoyés sans chiffrement : préférez-le donc seulement dans des réseaux de confiance. Activez **Automatique** pour laisser TailRemote choisir : il prend le chemin le plus stable et le plus rapide, et LAN seulement s’il est nettement plus rapide.

Si deux de vos autres appareils sont dans le même réseau, mais pas cet ordinateur, la carte montre aussi les lignes **LAN** et **Tailscale** entre eux, avec leurs temps. Le chemin utilisé est en trait plein. Les temps viennent de l’un des deux, qui doit être un PC Windows avec cette version.

## Accéder aux ordinateurs sans Tailscale

Si l’un de vos PC Windows a dans son réseau local un ordinateur qui n’utilise pas Tailscale, votre liste et la carte l’affichent aussi, avec le PC par lequel on y accède. Cliquez sur **Se connecter** et le PC intermédiaire transmet tout. Vous n’avez besoin d’aucun autre compte ni site web.

- L’ordinateur sans Tailscale doit avoir **Réseau direct** activé. Il demande son code d’accès la première fois.
- Le PC intermédiaire doit être allumé, avoir cette version et vous donner le **Contrôle total**.
- Vous ne voulez pas le voir ? Sélectionnez-le sur la carte et cliquez sur **Masquer**. **Afficher**, sous les appareils, le fait revenir.

L’image, le son et les commandes restent chiffrés de bout en bout. La page et le code ne sont pas chiffrés entre les deux ordinateurs du réseau local : ne l’utilisez que dans des réseaux de confiance.

## Gardez vos adresses privées

La fenêtre TailRemote floute les codes QR et les adresses. Cliquez sur l’un d’eux pour le voir, et cliquez encore pour le masquer. Ils sont aussi de nouveau floutés quand vous ouvrez une autre page. Le bouton à côté de **Copier le lien** agrandit un code QR.

## Décidez qui peut faire quoi

Ouvrez **Accès** dans TailRemote et choisissez ce qui se passe quand une nouvelle personne se connecte.

- **Contrôle total :** la personne peut utiliser l’ordinateur. C’est le réglage après l’installation.
- **Lecture seule :** elle peut regarder et écouter. Souris, clavier, presse-papiers, fichiers et réglages d’affichage sont bloqués.
- **Demander d’abord :** vous approuvez chaque nouveau spectateur. Comparez le numéro de la demande avant d’accepter. Les demandes expirent après 90 secondes.

Les spectateurs ne peuvent ni cliquer ni taper dans les fenêtres de TailRemote, même avec le contrôle total. Le contrôle total couvre quand même le reste de l’ordinateur, y compris le terminal et le gestionnaire des tâches. Choisissez **Lecture seule** ou **Demander d’abord** pour les personnes à qui vous ne faites pas entièrement confiance.

## Répondre aux demandes de Windows depuis un autre appareil

Quand Windows demande une confirmation, TailRemote peut afficher la demande sur vos autres ordinateurs et sur votre téléphone Android. Vous y saisissez le mot de passe ou le code PIN, sans vous connecter d’abord.

1. Sur le PC qui demande, ouvrez **Notifications** et choisissez les appareils qui peuvent répondre. Activez aussi **Déverrouillage à distance**.
2. Sur les autres ordinateurs, ouvrez **Notifications** et activez **Me prévenir sur ce PC**. Dans l’application Android, ouvrez **Requests** et activez le PC.

Vos ordinateurs ont besoin de Tailscale pour cela. L’application Android marche aussi sans, sur le même Wi-Fi ou LAN qu’un PC Windows : passez TailRemote sur le PC en **LAN / VPN**, scannez le code QR avec l’application, ouvrez **Requests** dans l’application, puis autorisez le téléphone sur le PC sous **Notifications**. Le code QR contient la clé du PC, personne d’autre sur le réseau ne peut donc lire ni modifier vos réponses. La mise à jour du PC depuis le téléphone fonctionne de la même façon.

Choisissez seulement vos propres appareils : ils peuvent alors approuver des changements sur tout le PC. N’autorisez une demande que si vous l’avez lancée vous-même.

## Mises à jour

Ouvrez **Réglages → À propos de TailRemote** dans TailRemote pour voir quelle version tourne sur cet ordinateur et sur vos autres appareils, et pour les mettre à jour. L’application Android propose la même chose sous **Settings → About TailRemote**. Sur Windows, vous pouvez y activer **Mettre à jour automatiquement**. Les mises à jour sont alors installées quand personne n’est connecté. Si TailRemote est installé, activez aussi **Déverrouillage à distance**, sinon Windows demande une confirmation.

TailRemote cherche les nouvelles versions dans les publications de ce fork. La version 2.6.6 et les plus anciennes interrogent encore le projet d’origine : installez donc la 2.7.0 ou une version plus récente une fois à la main. Sur Arch Linux, vous construisez le paquet vous-même, il n’y a donc pas de mises à jour automatiques.

## Ligne de commande

`tailremote` fonctionne dans n’importe quel terminal sur Windows, macOS et Linux.

```sh
tailremote devices             # Lister vos ordinateurs, qui est en ligne et leur version
tailremote info <device>       # Afficher la version, l’adresse et les écrans d’un ordinateur
tailremote connect <device>    # Ouvrir son écran
tailremote ssh <device>        # Y ouvrir un terminal (ajoutez une commande pour n’exécuter qu’elle)
tailremote update --check      # Chercher une mise à jour (ajoutez un appareil pour chercher là-bas)
tailremote update <device>     # L’installer sur cet appareil (sans nom : ici)
tailremote wake <device>       # Réveiller un ordinateur en veille
tailremote status              # Montrer comment le partage fonctionne sur cet ordinateur
tailremote start               # Démarrer l’hôte (Linux: tailremote up)
tailremote stop                # Arrêter l’hôte
```

Sur Linux, arrêtez l’hôte avec `systemctl --user stop tailremote-host.service`.

`<device>` est le nom affiché par `tailremote devices`. Ces commandes trouvent les autres ordinateurs via Tailscale.

`tailremote ssh` utilise le programme `ssh` de votre système et vos clés ou votre mot de passe existants. L’autre ordinateur doit accepter SSH : **Serveur OpenSSH** sur Windows, **Session à distance** sur macOS, un serveur SSH ou `tailscale set --ssh` sur Linux.

**Pour les agents IA et les scripts :** ajoutez `--json` à `devices`, `info`, `connect`, `update` ou `status`. La réponse a les mêmes champs sur tous les systèmes. Le code de sortie 0 veut dire réussi, 1 échec, 2 mauvaise utilisation. [SKILL.md](../../SKILL.md) est un guide prêt à l’emploi pour les agents.

## Crédits et licence

TailRemote a été créé par [Lewis Orton](https://github.com/LewisOrton). Ce fork est maintenu par [Mailo037](https://github.com/Mailo037) et n’est affilié ni au projet d’origine ni à Tailscale Inc. Merci de ne pas signaler les problèmes de ce fork au projet d’origine.

Vous trouverez les benchmarks, le site web et les applications natives d’origine sur [tailremote.com](https://tailremote.com). Ils décrivent la version d’origine, pas ce fork.

Sous licence [AGPL-3.0](../../LICENSE), comme l’original. Voir aussi les [licences tierces](../../THIRD_PARTY_LICENSES.md), la [sécurité](../../SECURITY.md) et [comment le construire vous-même](../../BUILD.md).
