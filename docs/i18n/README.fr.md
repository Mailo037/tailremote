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
- **Application Android :** enregistrez vos ordinateurs, scannez des codes QR, voyez qui est en ligne, répondez aux demandes de confirmation de Windows, éteignez et réveillez vos ordinateurs, et mettez à jour vos ordinateurs et l’application.
- **Voir votre téléphone (bêta) :** partagez l’écran d’un téléphone Android et regardez-le dans le navigateur d’un autre appareil, sur le même Wi-Fi ou via Tailscale. Pour l’instant, en lecture seule et sans son.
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

Certaines fonctions dépendent de votre système et de votre carte graphique.

Le réveil utilise Wake-on-LAN. Il fonctionne le mieux depuis la veille. Après un arrêt, Wake-on-LAN doit être activé dans le BIOS de l’ordinateur, et beaucoup d’ordinateurs ne se réveillent alors que par câble réseau. Un Mac éteint ne peut pas être réveillé. Pour réveiller un ordinateur depuis un autre endroit, un autre ordinateur avec TailRemote doit être allumé dans son réseau.

## Décidez qui peut faire quoi

Ouvrez **Accès** dans TailRemote et choisissez ce qui se passe quand une nouvelle personne se connecte.

- **Contrôle total :** la personne peut utiliser l’ordinateur. C’est le réglage après l’installation.
- **Lecture seule :** elle peut regarder et écouter. Souris, clavier, presse-papiers, fichiers et réglages d’affichage sont bloqués.
- **Demander d’abord :** vous approuvez chaque nouveau spectateur. Comparez le numéro de la demande avant d’accepter. Les demandes expirent après 90 secondes.

Les spectateurs ne peuvent ni cliquer ni taper dans les fenêtres de TailRemote, même avec le contrôle total. Le contrôle total couvre quand même le reste de l’ordinateur, y compris le terminal et le gestionnaire des tâches. Choisissez **Lecture seule** ou **Demander d’abord** pour les personnes à qui vous ne faites pas entièrement confiance.

## Mises à jour

TailRemote cherche les nouvelles versions dans les publications de ce fork. La version 2.6.6 et les plus anciennes interrogent encore le projet d’origine : installez donc la 2.7.0 ou une version plus récente une fois à la main. Sur Arch Linux, vous construisez le paquet vous-même, il n’y a donc pas de mises à jour automatiques.

## Ligne de commande

```sh
tailremote status              # Afficher l’adresse, les écrans et les appareils
tailremote start               # Démarrer l’hôte (Linux: tailremote up)
tailremote stop                # Arrêter l’hôte (Linux: systemctl --user stop tailremote-host.service)
tailremote wake <device>       # Réveiller un ordinateur en veille
```

## Le construire vous-même

Voir [docs/DEVELOPMENT.md](../../docs/DEVELOPMENT.md) pour l’hôte, [hub/README.md](../../hub/README.md) pour la fenêtre de bureau et [tailrtc/README.md](../../tailrtc/README.md) pour la connexion vidéo.

## Crédits et licence

TailRemote a été créé par [Lewis Orton](https://github.com/LewisOrton). Ce fork est maintenu par [Mailo037](https://github.com/Mailo037) et n’est affilié ni au projet d’origine ni à Tailscale Inc. Merci de ne pas signaler les problèmes de ce fork au projet d’origine.

Vous trouverez les benchmarks, le site web et les applications natives d’origine sur [tailremote.com](https://tailremote.com). Ils décrivent la version d’origine, pas ce fork.

Sous licence [AGPL-3.0](../../LICENSE), comme l’original. Voir aussi les [licences tierces](../../THIRD_PARTY_LICENSES.md) et la [sécurité](../../SECURITY.md).
