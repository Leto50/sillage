# Architecture de Sillage

## Choix techniques

Qt Quick rend l’ensemble de la fenêtre. Le projet utilise C++20, Qt Network, Qt WebSockets et Qt D-Bus avec CMake. Les modèles et événements transitent directement par QObject et QAbstractListModel. Rust aurait demandé une couche d’interopérabilité supplémentaire pour ces mêmes objets. Le choix de C++ réduit ici la surface à compiler, à empaqueter et à déboguer. Aucun moteur Web, service de bureau particulier ou composant KDE n’est requis.

## Rendu

Les vues officielles [album](https://cider.sh/client/album.webp), [artiste](https://cider.sh/client/artist.webp) et [immersive](https://cider.sh/client/immersive.webp) présentées sur [Cider](https://cider.sh/) ont guidé la composition. Sur la vue album, la navigation et la file encadrent la fiche. La pochette occupe environ un quart de la largeur centrale, les actions principales sont alignées sur sa base et la barre de progression s’étire au-dessus des commandes du lecteur flottant. La vue artiste donne davantage de place à l’image. La vue immersive reprend sa couleur sur toute la surface. Les captures fixes ne permettent pas de mesurer les durées des transitions d’origine.

Sillage reprend la colonne de navigation sombre, les contrôles arrondis, l’image dominante et la file latérale. Sous 1120 pixels, la file recouvre le contenu pour préserver la largeur du lecteur. La toile de fond agrandit une version de 12 × 12 pixels de la pochette sous un dégradé. On évite ainsi le flou plein écran recalculé en continu. Le masque arrondi des pochettes utilise un shader compilé avec Qt Shader Tools. Son coût inclut une texture intermédiaire par pochette visible. Le mode logiciel omet le masque. Les visuels de démonstration sont des compositions géométriques originales et les pictogrammes proviennent de Lucide 0.468.0, adaptés en blanc pour la teinte QML.

## Responsabilités

| Code | Rôle |
|---|---|
| `src/main.cpp` | Assemble les objets, le moteur QML et le cache HTTP sur disque de 96 Mio. Cette limite ne couvre ni les textures GPU ni la mémoire des images décodées. |
| `src/provider.h` | Contrat Provider, modèles Media, Output et Timeline. La clé d’un média est opaque hors du fournisseur. |
| `src/catalog.h` | Modèle incrémental. Une insertion à la fin préserve les index existants. |
| `src/session.*` | Transport WebSocket, authentification, corrélation, assemblage des résultats partiels, délais et reconnexion. |
| `src/musicassistant.*` | Adaptation des URI, commandes, événements, métadonnées et pochettes au contrat commun. |
| `src/playback.*` | Lecteur sélectionné, commandes, file et estimation de la position par horloge monotone. Le rafraîchissement visuel à 1 Hz s’arrête en pause ou une fois la fenêtre minimisée. |
| `src/system.*` | Préférences QSettings, thème JSON, processus de trousseau et supervision de Sendspin. |
| `src/mpris.*` | Adaptateurs D-Bus pour la racine et le lecteur MPRIS, métadonnées, changements de propriétés et commandes. |
| `ui/Navigation.qml` | Historique, requêtes de page, résultats, panneaux et séparation explicite de la démonstration. Un numéro de requête écarte les réponses d’une ancienne page. |
| `ui/Main.qml` | Fenêtre, navigation, chargement des vues, panneaux et raccourcis. Les vues QML utilisent le contexte de navigation de la fenêtre. |
| `ui/T.qml` | Palette, métriques, typographie, opacités et transitions. Les contrôles partagés comprennent ActionButton, Cover, Field, Scrub, AlbumCard, Track, MediaMenu et Dock. |

Les vues de bibliothèque réutilisent les délégués de ListView et GridView. Les images sont demandées de manière asynchrone avec une taille de décodage adaptée. Les appels réseau et les processus externes utilisent les événements Qt. La conversion JSON reste sur le thread principal. Les très longues playlists, assemblées avant affichage, sont un cas à profiler.

## Music Assistant

Vérification croisée avec le [guide des contributeurs](https://contributors.music-assistant.io/api/), le [client officiel](https://github.com/music-assistant/client) et les [contrôleurs du serveur 2.10.16](https://github.com/music-assistant/server/tree/2.10.16/music_assistant/controllers). Le serveur utilise music-assistant-models 1.1.205.

- À la réception du message d’accueil sur `/ws`, Session vérifie que le schéma 65 est accepté puis envoie `auth` avec `args.token`. L’abonnement aux événements est automatique après authentification. Chaque commande a un identifiant unique. Les fragments marqués `partial` sont réunis avant livraison.
- La bibliothèque utilise `music/{albums,artists,tracks,playlists}/library_items` par groupes de 60. Les détails utilisent `album_tracks`, `artist_tracks` et `playlist_tracks` dans les contrôleurs respectifs. La recherche agrège quatre catégories de `music/search`. Les images passent par `/imageproxy/<proxy_id>?size=512` ou par une URL HTTPS directement accessible.
- Après `players/all`, le client résout la file active par `player_queues/get_active_queue`, puis lit `player_queues/items` après l’index courant. Une révision écarte les réponses obsolètes. Les événements rapprochés sont regroupés. Les événements de temps mettent à jour l’horloge sans nouvelle requête.
- `player_queues/play_media` accepte ici les options replace, next et add. Le démarrage sur un titre d’un album ou d’une playlist utilise start_item. Les commandes de transport et de volume passent par `players/cmd`. Les commandes shuffle, repeat et play_index ciblent la file.
- La reconnexion progresse de 1 à 30 secondes. Une authentification refusée ou un schéma incompatible arrête les tentatives. Une commande interrompue n’est pas rejouée automatiquement. Après reconnexion le client redemande le catalogue et les lecteurs.

## Audio et sécurité

La sortie locale est identifiée par l’identifiant public annoncé au démarrage du daemon Sendspin 9.1.0. Le client le compare au player_id et aux output_protocols des lecteurs universels. Un appareil homonyme ou le premier navigateur disponible ne reçoit pas la lecture par défaut. La demande en attente expire après 35 secondes. En cas de changement du format des journaux de Sendspin, cette identification devra être adaptée.

Le [catalogue Sendspin](https://www.sendspin-audio.com/build/sdks/) présente notamment le SDK C++, son [lecteur autonome](https://github.com/Sendspin/sendspin-cpp-cli) et aiosendspin. La V1 utilise le client Python en mode daemon, avec URL explicite, identité séparée, MPRIS propre désactivé et volume logiciel. Cette voie permet de lancer une sortie à la demande sans service permanent. Elle ajoute un processus et une consommation mémoire mesurée dans la validation. Le lecteur C++ externe peut être administré séparément, notamment pour l’appairage. L’intégrer directement demanderait de prendre en charge son cycle d’appairage et de comparer ses coûts sur la même installation.

Le jeton reste en mémoire pour les reconnexions. Quand il est mémorisé, il est transmis à secret-tool par l’entrée standard après authentification. Le fichier de préférences contient l’adresse et les choix du lecteur. Les URL contenant des identifiants, une requête ou un fragment sont refusées. La connexion à une autre adresse ne supprime pas automatiquement l’ancienne entrée du trousseau.

## Extension

Pour ajouter une source, implémenter Provider et convertir les réponses en Media, Output et Timeline. L’assemblage du client et le panneau de connexion sont encore spécifiques à Music Assistant. Le catalogue et le lecteur ne manipulent aucun objet JSON du serveur.

Le thème externe est limité à 64 Kio. Les couleurs reconnues par QColor sont acceptées, avec alpha en tête dans le format hexadécimal à huit chiffres. Les bornes sont de 11 à 18 px pour le corps, 5 à 12 pour l’espacement, 0 à 24 pour le rayon, 185 à 260 pour la barre latérale et 0 à 500 ms pour la transition de base. Le mode compact et l’accent explicite ont priorité.

Un futur remplacement de composants pourrait passer par des emplacements nommés, un contrat versionné et un Loader avec retour au composant intégré. Un fichier QML est exécutable. Charger du QML arbitraire avec les objets de session exposerait les commandes du lecteur et des fonctions système. Une extension non fiable demanderait un processus isolé avec accès limité. La V1 accepte uniquement des valeurs de thème.
