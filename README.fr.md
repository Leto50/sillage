<img src="assets/icon.svg" width="56" alt="">

# Sillage

Sillage est un lecteur de musique natif et généraliste pour Linux. Son interface animée se personnalise avec des thèmes JSON. Le projet vise une application légère utilisable avec différentes sources de musique.

[Lisez la documentation de référence en anglais](README.md).

La V1 permet de parcourir un catalogue, de rechercher de la musique et de piloter la lecture. Music Assistant est la première intégration et la seule disponible dans cette version. Elle sert à valider la V1. La démonstration fonctionne sans serveur et sans son. L’interface de cette version est en français. L’anglais est la langue de référence de la documentation et la langue prioritaire pour la future interface traduite.

![Accueil de Sillage, données de démonstration](docs/accueil.png)

## Lancer

Une fois la compilation terminée, lancez `./build/sillage`. Pour explorer l’interface avec des données fictives, lancez `./build/sillage --demo`. La démonstration ne se connecte à aucun serveur et ne produit aucun son.

## Compiler et installer

Sur Arch Linux x86-64, compilez et installez le paquet local depuis une copie du dépôt.

```sh
sudo pacman -S --needed base-devel
cd packaging/arch
makepkg -si
```

Le paquet ajoute Sillage au menu du bureau, installe les bibliothèques audio et TLS et fournit une copie privée de [sendspin-cli 1.0.1](https://github.com/Sendspin/sendspin-cpp-cli/releases/tag/v1.0.1). Utilisez une session de bureau avec PipeWire ou PulseAudio fonctionnel. Le paquet inclut le greffon Wayland de Qt et utilise le greffon OpenSSL de Qt et les certificats du système pour WSS.

Pour une installation dans votre dossier personnel depuis les sources sur Arch, utilisez CMake 3.22 ou ultérieur, un compilateur C++20 et Qt 6.6 ou ultérieur. La compilation par défaut requiert Qt Test.

```sh
sudo pacman -S --needed base-devel cmake ninja qt6-base qt6-declarative qt6-websockets qt6-svg qt6-shadertools qt6-imageformats qt6-wayland noto-fonts libsecret openssl ca-certificates alsa-lib portaudio libpulse libpipewire avahi
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
cmake --install build --prefix "$HOME/.local"
```

Le lanceur du menu utilise le chemin absolu de l’exécutable installé. CMake télécharge et vérifie l’archive Linux de la version prévue pour x86-64 ou AArch64 lors de la configuration. Pour compiler hors ligne, indiquez `-DSILLAGE_SENDSPIN_ARCHIVE=/chemin/absolu/vers/archive.tar.gz`. Votre distribution fournit les bibliothèques et les greffons Qt requis. Le paquet Arch cible x86-64. AArch64 reste à valider.

L’intégration continue compile aussi Sillage et prépare une installation sur Debian 13 x86-64. La [matrice de validation Linux](docs/validation.md#linux-build-and-install-matrix-issue-12) indique les dépendances, les paquets produits et les environnements testés.

## Connecter Music Assistant

1. Dans l’interface de Music Assistant, ouvrez **Réglages → Profil**, puis créez un jeton de longue durée selon le [guide officiel](https://www.music-assistant.io/api/). Le compte doit pouvoir consulter la bibliothèque et piloter le lecteur et sa file.
2. Au premier lancement, Sillage demande le serveur. Entrez l’URL de base telle que `https://musique.example.org` ou `http://192.168.1.20:8095` et collez le jeton seul. Sillage ajoute le chemin WebSocket. Sur HTTP le jeton circule en clair. Réservez ce mode à un réseau de confiance.
3. Cliquez sur **Connect**. La mémorisation nécessite `secret-tool` et un service Secret Service déverrouillé. En cas d’échec, la session reste utilisable et le jeton doit être ressaisi au prochain lancement. **Forget this server**, dans **Réglages → Source**, demande la suppression de son jeton dans le trousseau. Révoquez-le dans Music Assistant pour en interdire tout autre usage.
4. Le bouton à côté du volume permet de choisir une sortie. Si vous lancez un morceau avant, la liste s’ouvre et le morceau démarre avec votre choix. Par défaut, Sillage lance Sendspin et sélectionne **This computer**. Le choix d’un autre lecteur arrête la sortie locale. Un choix explicite est conservé. Si la sortie choisie est indisponible, sélectionnez-en une autre.

La cible vérifiée est [Music Assistant Server 2.10.16](https://github.com/music-assistant/server/tree/2.10.16) avec le schéma 65. L’application vérifie la plage de compatibilité annoncée à l’ouverture. Les autres versions restent à tester.

### Certificat local ou autosigné

Si l’autorité HTTPS est inconnue, Sillage suspend la connexion avant l’envoi du jeton et affiche l’adresse, l’émetteur, la date de fin de validité et l’empreinte SHA-256. Vérifiez cette empreinte depuis le serveur par un canal indépendant. En cas de doute, choisissez **Refuser**.

**Pour cette session** accepte uniquement ce certificat jusqu’à la fermeture du processus. **Toujours faire confiance** conserve son empreinte dans les préférences pour cet hôte et ce port. Si le certificat non reconnu change, y compris lors de son renouvellement, une nouvelle confirmation est demandée. Utilisez **Stop trusting it and disconnect**, dans **Réglages → Source**, pour supprimer cette autorisation. Un certificat expiré ou présenté pour un autre hôte reste bloqué.

### Écouter sur ce PC

Sillage démarre et arrête le lecteur Sendspin fourni avec la sortie locale. Laissez le service Sendspin autonome à l’arrêt pour libérer le port TCP 8928. Sillage privilégie PipeWire natif pour éviter les [grésillements au démarrage](docs/validation.md#startup-audio-integrity). Si vous définissez `PULSE_SINK` ou `PULSE_SERVER`, Sillage utilise PulseAudio.

Activez le fournisseur Sendspin du serveur. Le lecteur local démarre à la connexion. Pour revenir d’une autre sortie, ouvrez la liste des sorties et choisissez **This computer**. Si nécessaire, désactivez **Listen on this computer** dans **Réglages → Source**, corrigez l’adresse (par exemple `ws://192.168.1.20:8927/sendspin`) puis réactivez l’option. Le dernier morceau demandé pendant le démarrage est lancé dès que le lecteur est identifié. Vous pouvez l’annuler avec Pause. En cas d’échec, vérifiez l’adresse ou la configuration audio puis sélectionnez **This computer** pour réessayer, ou choisissez une autre sortie. L’adresse audio est distincte de l’API de contrôle. Un proxy HTTPS ne publie pas nécessairement le port audio.

À la première connexion, ouvrez les réglages du lecteur **Sillage** dans Music Assistant et lancez l’appairage. Saisissez le code affiché dans **Réglages → Source** de Sillage. Seul un lecteur appairé, hors groupe et sans autre protocole de sortie est sélectionné automatiquement. Après 35 secondes, relancez le morceau si la demande a expiré. Le client C++ utilise une nouvelle identité. Les anciennes données Python restent intactes.

Sendspin utilise l’appairage Noise dans les deux modes. Sur un réseau local de confiance, utilisez `ws://`. Pour une connexion TLS, saisissez par exemple `wss://music.example.org:8443/audio/sendspin`. Qt vérifie le certificat avec les autorités du système, indépendamment de l’API de contrôle. Consultez le [guide du proxy, des autorités privées et des empreintes](docs/validation.md#secure-sendspin-audio). La sortie par défaut utilise le volume logiciel. Avec Music Assistant 2.10.16, la pause sur **This computer** entraîne un arrêt. Utilisez Lecture pour reprendre.

## Utilisation et personnalisation

- **Ctrl+K** ouvre la recherche. La saisie affiche jusqu’à six suggestions sous le champ, sans quitter la page. Les flèches en choisissent une et Entrée ouvre l’artiste, l’album ou la playlist, ou lance le morceau. Entrée sans suggestion surlignée, ou **All results**, ouvre la page de résultats. Échap ou un clic à l’extérieur ferme les suggestions.
- La page de résultats conserve la recherche validée pendant que vous en saisissez une autre. Elle se filtre par **Tracks**, **Artists**, **Albums** ou **Playlists**. **All** montre un aperçu de chaque type et, lorsqu’un titre est égal à la recherche ou commence par elle, ce résultat le plus proche. Précédent et Suivant restaurent la recherche, le filtre et le défilement.
- Cliquez sur le nom d’une colonne au-dessus des morceaux pour les trier, et une deuxième fois pour inverser l’ordre. Dans une playlist, le **#** au-dessus des numéros ramène son propre ordre, comme un troisième clic. **Ctrl+F**, ou le bouton à côté de ceux de la file et des paroles, cherche dans la playlist ouverte ou dans une section de la bibliothèque. **Échap** ramène la liste entière. La suite de la lecture suit la page : les morceaux dans leur nouvel ordre, ou les morceaux trouvés puis le reste de la playlist.
- **Ctrl+clic** choisit un morceau avec d’autres, **Maj+clic** tous les morceaux jusqu’à celui-ci, et **Ctrl+A** la liste entière. Le menu d’un morceau choisi les lit alors tous, les met dans la file, les ajoute à une playlist ou les retire de celle qui est ouverte, dans l’ordre de la liste. Après une recherche dans la liste, ce sont exactement les morceaux trouvés. **Échap** met fin à la sélection, et un simple clic lit toujours le morceau. Au clavier, **Ctrl+Espace** et **Maj+Espace** choisissent la ligne active.
- Faites glisser un morceau, ou tous ceux que vous avez choisis, sur une playlist de la colonne de gauche pour les y ajouter. La playlist qui les recevrait s’allume, et celles qui ne peuvent pas les prendre s’estompent. Maintenez-les près du haut ou du bas de la colonne pour la faire défiler. **Échap**, ou un dépôt ailleurs, annule.
- **F11** ou le bouton d’agrandissement du lecteur ouvre le [lecteur plein écran](docs/immersive.md). Bougez la souris ou appuyez sur **Tab** pour afficher les commandes. **Ctrl+L** affiche ou masque les paroles. Utilisez le bouton à trois lignes pour les agrandir ou celui de la file pour afficher la file d’attente. Un petit défilement vers le haut montre les morceaux précédents. La lune arrête la lecture après le morceau en cours, si la sortie le permet. Le panneau de la file l’a aussi. Le bouton au bout de la ligne **Up next** vide le reste de la file après un second clic. Dans les paroles, **Haut** et **Bas** sélectionnent une ligne. **Entrée** permet de la lire si la source fournit le minutage et autorise le déplacement dans le morceau. **Échap**, **F11** ou le bouton de fermeture rétablit la fenêtre et la page précédentes.
- Les deux boutons en haut à droite ouvrent la file d’attente et les paroles dans un panneau à côté de la page. Le bouton à côté du volume choisit où joue la musique.
- **Ctrl+L**, ou le bouton micro en haut, affiche les paroles fournies par la source. Les paroles synchronisées suivent la lecture. Cliquez sur une ligne pour lire à partir de celle-ci, faites défiler librement, puis utilisez **Back to current line**. Les boutons **−** et **+** décalent le minutage du morceau en cours de 250 ms. Sillage ne contacte lui-même aucun service de paroles. Consultez [les sources de paroles et la confidentialité](docs/validation.md#source-policy-and-privacy).
- **Ctrl+J** ramène à la page d’où la musique a été lancée, avec le morceau en cours au milieu : une playlist, un album, les morceaux d’un artiste, votre bibliothèque ou une recherche. Le nom de cette page, au-dessus de la file, y mène aussi. Un morceau lancé depuis l’accueil s’ouvre dans son album. **Ctrl+I** ouvre la fiche du morceau. Le menu du morceau dans le lecteur propose les deux.
- Espace lance la lecture ou la met en pause, **M** coupe le son et rend à la sortie son volume, **Ctrl+S** active la lecture aléatoire et **Ctrl+R** la répétition, aussi en plein écran, sauf pendant une saisie. La molette au-dessus du volume le règle.
- **Ctrl+,** ouvre les réglages. **Alt+Gauche** et **Alt+Droite**, ou les boutons latéraux de la souris, passent à la page précédente ou suivante. Échap ferme le panneau.
- **Tab** passe par tous les liens et tous les boutons, et la page défile avec lui. Les flèches vont d’un morceau ou d’une pochette à l’autre, dans une page, dans la file et dans les playlists de la colonne de gauche. Entrée ouvre ou lance ce qui est entouré. Espace actionne aussi un bouton entouré.
- Cliquez sur une pochette pour ouvrir sa fiche. Le clic droit sur une carte ou un titre propose la lecture immédiate, la lecture suivante et l’ajout en fin de file. Un clic sur une piste de la file y passe directement.
- Cliquez sur la ligne d’un morceau pour le lire. La suite de son album, de sa playlist ou de sa liste vient après lui, jusqu’à 100 morceaux d’une liste. Un résultat de recherche se lit seul. Un nouveau clic sur la ligne, ou sur le grand bouton de la page, met en pause puis reprend. Le titre affiché dans le lecteur, dans le panneau ou en plein écran ouvre la fiche du morceau. Un clic sur l’image en haut d’une page l’agrandit, et un autre clic la referme.
- Faites glisser un titre à venir de la file pour le déplacer, dans le panneau ou en plein écran. Une poignée apparaît dans la ligne sous le pointeur. Maintenez la ligne près du haut ou du bas pour faire défiler la liste. **Échap**, ou un dépôt à côté de la liste, annule. Au clavier, **Alt+Haut** et **Alt+Bas** déplacent la ligne active, et son menu propose **Move up** et **Move down**. [Ce que la source autorise (anglais)](docs/validation.md#queue-reordering-issue-36).
- **Add to playlist…**, dans le menu d’un morceau ou d’un album, liste les playlists que vous pouvez modifier. **New playlist** y crée une playlist pour ce morceau. Dans une playlist, le même menu propose **Remove from playlist** pour la ligne choisie. Le menu d’une playlist propose **Rename playlist…** et **Delete playlist…** lorsque la source le permet. [Ce que Music Assistant autorise (anglais)](docs/validation.md#playlist-editing-issue-35).
- Ouvrez les réglages avec **Ctrl+,** pour choisir un lecteur flottant, ou fixe en bas ou en haut, la densité, les couleurs, la police, le fond, le flou et les animations. **Restore defaults** rétablit la disposition sombre intégrée.
- Copiez un exemple et sélectionnez **Custom** pour l’essayer. Sillage recharge le thème quand le fichier change. **Reload the theme file** et **Ctrl+Maj+R** déclenchent aussi le rechargement. Consultez le [guide des thèmes](docs/themes.fr.md).

```sh
dir="${XDG_CONFIG_HOME:-$HOME/.config}/Sillage/Sillage"
mkdir -p "$dir"
cp themes/lagune.json "$dir/theme.json"
# Pour un thème clair, utilisez themes/papier.json.
```

Les préférences se trouvent dans `$XDG_CONFIG_HOME/Sillage/Sillage.conf`, les données propres à Sendspin dans le dossier du thème sous `sendspin-cli/`, les images dans `$XDG_CACHE_HOME/Sillage/Sillage/images`. Par défaut, les racines sont `~/.config` et `~/.cache`.

### Touches multimédias et contrôles du bureau

Sillage publie sa lecture par MPRIS sous le nom `org.mpris.MediaPlayer2.sillage`. Une deuxième instance utilise `org.mpris.MediaPlayer2.sillage.instance<PID>`. Les widgets du bureau, `playerctl` et les touches multimédias pilotent la sortie sélectionnée. Sillage ne capture aucun raccourci global : c’est le bureau ou le compositeur qui associe les touches.

```sh
playerctl -l                  # sillage doit apparaître
playerctl -p sillage status
playerctl -p sillage metadata
playerctl -p sillage play-pause
```

Sans `-p`, `playerctl` envoie la commande au premier lecteur listé qui l’accepte, par exemple une autre application de musique ou un navigateur ouvert. Sous Hyprland, associez les touches au dernier lecteur actif grâce à `playerctld`, que D-Bus démarre à la demande :

```ini
bindl = , XF86AudioPlay, exec, playerctl -p playerctld play-pause
bindl = , XF86AudioPause, exec, playerctl -p playerctld play-pause
bindl = , XF86AudioNext, exec, playerctl -p playerctld next
bindl = , XF86AudioPrev, exec, playerctl -p playerctld previous
```

Pour privilégier Sillage dès qu’il a quelque chose à lire, utilisez plutôt `-p sillage,%any`. `hyprctl binds` liste les associations actives. Si `playerctl -p sillage play-pause` fonctionne mais pas la touche, vérifiez l’association du compositeur.

Lecture/pause suit le bouton du lecteur. Quand la sortie ne sait pas se mettre en pause, comme **This computer** avec Music Assistant 2.10.16, la lecture s’arrête et Lecture reprend à la position enregistrée. MPRIS indique alors `Stopped` et `CanPause=false`. Les contrôles du bureau reçoivent la pochette sous forme de fichier local dans `$XDG_CACHE_HOME/Sillage/Sillage/mpris-artwork`. Sillage la télécharge avec les mêmes décisions de certificat que l’interface, conserve au plus 32 images et ne place jamais d’identifiants du serveur dans l’adresse. [Validation et limites](docs/validation.md#mpris-and-media-keys-issue-39)

### Discord Rich Presence

Sillage peut afficher le morceau en cours sur votre profil Discord, sous **Écoute Sillage**. La fonction est désactivée par défaut. Activez-la dans **Réglages → Services → Discord**. Elle dialogue avec l’application Discord installée sur le même ordinateur, sans clé d’API, jeton ni compte supplémentaire. Ce sont vos réglages Discord qui décident qui voit votre activité.

- Choisissez ce qui est partagé : titre, artiste, album, pochette et temps de lecture. Les deux lignes de texte acceptent les variables `{title}`, `{artist}` et `{album}`. Un champ masqué disparaît aussi de ces lignes.
- Un morceau en pause est masqué par défaut. **Show**, sous **While paused**, le conserve sans chronomètre.
- Une pochette n’est envoyée que si son original provient d’un hébergeur d’images public connu, comme Cover Art Archive, TheAudioDB ou un catalogue de streaming. Les pochettes stockées sur votre serveur ne sont jamais envoyées : Sillage ne les téléverse pas et affiche son icône à la place.
- **Public link** ajoute un bouton vers le morceau sur un catalogue de streaming public. Discord ne montre en général les boutons qu’aux autres personnes.
- Les emplacements de socket natifs, Flatpak et Snap de Discord et Vesktop sont examinés. Sillage n’est pas isolé dans un bac à sable et ne demande aucune permission supplémentaire.

Les builds utilisent l’identifiant d’application public du projet Sillage. Pour tester une autre application Discord, définissez `SILLAGE_DISCORD_APPLICATION_ID` à l’exécution ou comme variable de cache CMake. Son nom apparaît sur le profil, et l’icône de repli demande une ressource graphique de clé `sillage`. [Validation et limites (anglais)](docs/validation.md#discord-rich-presence-issue-38)

## État de la V1

| Domaine | Disponible | Limites |
|---|---|---|
| Catalogue | Accueil, albums, artistes, morceaux, playlists, fiches, pochettes, recherche | L’accueil montre les rayons de la source, comme les recommandations de Music Assistant, puis un rayon par section de la bibliothèque, chacun limité à 24 éléments. [Détails](docs/architecture.md#home-page). Recherche limitée à 25 résultats par type, sans pagination. La fiche artiste liste ses titres. Music Assistant ne sait pas trier la bibliothèque par album. |
| Playlists | Création, renommage, suppression, ajout de morceaux et d’albums par leur menu ou en faisant glisser des morceaux, retrait d’une ou de plusieurs lignes | Renommage et suppression limités aux playlists conservées par Music Assistant lui-même. Le serveur ignore les morceaux déjà présents. Pas de réorganisation des lignes. [Détails (anglais)](docs/validation.md#playlist-editing-issue-35). |
| Lecture | Sélection de sortie, lecture, pause, reprise, précédent, suivant, position, volume, aléatoire, répétition, ajout à la file | Une longue file s’affiche par parties, au fil du défilement. Fonctions tributaires du lecteur. Seuls les titres à venir que le lecteur n’a pas encore chargés se déplacent. |
| Linux | Wayland et XCB, bureau, MPRIS, trousseau, configuration XDG | Tests graphiques sous Hyprland et XWayland. GNOME, Plasma et une session Xorg autonome restent à valider. |
| Apparence | Thème JSON, accents, police, densité, animations et barre latérale | Pas de raccourcis personnalisés ni d’exécution de QML externe. Les coins des pochettes restent carrés en rendu logiciel Qt Quick. |
| Sources et réseau | Music Assistant, authentification par jeton, reconnexion, synchronisation événementielle | Un seul serveur actif. Pas de découverte de serveur, de connexion via Home Assistant Ingress ni de lecture hors ligne ou directe de fichiers locaux. |

[Architecture (anglais)](docs/architecture.md) · [Validation (anglais)](docs/validation.md) · [Licence des icônes Lucide](assets/icons/LICENSE)
