# Validation de la V1

Mesures du 15 décembre 2026 sur Arch Linux, Hyprland, Qt 6.12.1, GCC 16.2, compilation Release, NVIDIA GeForce RTX 4060 Laptop GPU. Les chiffres caractérisent cette machine et une petite bibliothèque de test.

## Tests

`ctest --test-dir build --output-on-failure` a réussi sur les deux cibles.

- **protocol** vérifie la conversion de métadonnées, les URL de sortie y compris IPv6, les insertions du catalogue, le dialogue avec un serveur WebSocket local, les fragments de playlist et la reconnexion après coupure.
- Le test TLS de **protocol** utilise OpenSSL pour créer un certificat temporaire et un serveur WebSocket local. Il vérifie le refus, l’absence d’authentification avant accord, l’acceptation pour la session, la reconnexion et le retrait de confiance. Il est ignoré si la commande openssl manque.
- **ui** parcourt l’accueil, le détail, les deux panneaux, les quatre catégories, la recherche et les réglages. Il exécute le scénario en rendu logiciel hors écran et traite les diagnostics QML comme des échecs. Ce parcours ne simule pas chaque interaction souris et clavier.

Le test facultatif **live** a également réussi sur un conteneur Music Assistant 2.10.16 isolé. Trois fichiers FLAC stéréo silencieux de 90 secondes constituaient l’album Étude. Les titres étaient Silence 1 à 3. Le serveur a indexé les fichiers depuis son fournisseur local. Le scénario a vérifié l’authentification, les quatre catégories, les détails, la recherche, l’enregistrement du lecteur Sillage, la lecture, les deux titres à suivre, la progression, la pause, la reprise, le déplacement à 30 secondes, le volume à 42, les commandes suivant et précédent, l’ajout en file et l’arrêt. La trace Sendspin a confirmé un flux FLAC à 44,1 kHz, deux canaux, décodé vers le périphérique par défaut. Un contrôle visuel ultérieur a confirmé l’affichage des pochettes intégrées aux fichiers après synchronisation.

Une vérification complémentaire avec un morceau musical et une sortie virtuelle PipeWire dédiée a produit 98 304 échantillons PCM 16 bits, avec un pic absolu de 1 392 et une valeur efficace de 333. Une relance du client a confirmé le démarrage de son processus Sendspin et la sélection du lecteur local en présence d’un navigateur. Ce contrôle ne mesure pas la qualité acoustique des haut-parleurs.

Les données silencieuses permettent de contrôler le flux et le transport. Elles ne valident pas la qualité auditive, la synchronisation multiroom ou la stabilité sur plusieurs heures. Sur cette sortie, la pause a parfois été rapportée comme idle par le serveur. Le test accepte cet état et vérifie ensuite le retour à playing. MPRIS peut donc afficher Stopped pendant la pause. Un essai avec playerctl a confirmé le titre, la position, la pause et la reprise. La restauration du jeton a été testée avec un substitut local de secret-tool sans toucher au trousseau personnel. L’écriture dans un vrai trousseau reste à vérifier.

### Reproduire le test réel

Utiliser exclusivement une instance de test avec la bibliothèque décrite, les playlists intégrées et aucune autre sortie disponible. Le test remplace la file de lecture et change le volume. Créer un jeton sur cette instance et le fournir sur l’entrée standard. Les ports suivants sont ceux de la redirection locale du conteneur de test.

```bash
export SILLAGE_TEST_URL=http://127.0.0.1:18095
export SILLAGE_TEST_SPIN=ws://127.0.0.1:18927/sendspin
read -rs -p "Jeton du serveur isolé " token
printf '%s' "$token" | XDG_CONFIG_HOME="$(mktemp -d)" ./build/tests live
unset token SILLAGE_TEST_URL SILLAGE_TEST_SPIN
```

Sans SILLAGE_TEST_URL, le test réel est ignoré. Une installation dans un préfixe temporaire a aussi été vérifiée. Le bureau a signalé un avertissement d’enregistrement redondant auprès du portail XDG pendant les lancements graphiques. Les fenêtres sont restées fonctionnelles.

## Mémoire et processeur

Deux fenêtres de dix secondes ont été échantillonnées par `tests/measure.py` sur les processus connectés au même serveur. Le serveur Docker est exclu. Sendspin 9.1.0 était lancé séparément avec les mêmes options audio que dans l’application afin de mesurer chaque PID. Le RSS inclut des pages partagées. Le CPU représente un pourcentage d’un cœur logique à partir des compteurs utilisateur et noyau de /proc.

| Processus | État | RSS début → fin | CPU moyen |
|---|---|---:|---:|
| Sillage | Connecté, au repos | 224,8 → 227,8 Mio | 0,80 % |
| Sendspin | Connecté, au repos | 118,4 → 118,4 Mio | 0,20 % |
| Sillage | Lecture FLAC | 236,4 → 238,0 Mio | 1,80 % |
| Sendspin | Lecture FLAC | 129,4 → 129,4 Mio | 1,50 % |

Pour répéter, relever les PID de Sillage et de Sendspin, puis lancer `python tests/measure.py PID_SILLAGE PID_SENDSPIN --seconds 10`. Le rendu actif dépend de la taille de fenêtre, du facteur d’échelle et des interactions. Ces mesures brèves ne constituent pas une limite maximale.

## GPU, démarrage et transitions

- Lors d’une autre passe, `nvidia-smi pmon -s um -c 10` indiquait 25 Mio de mémoire vidéo pour Sillage sur les dix échantillons au repos et les dix en lecture. Le taux d’activité GPU était signalé par un tiret. Il reste inconnu. La consommation électrique n’a pas été mesurée.
- Avec `--measure`, les premiers échanges de trame ont été observés à 321 et 350 ms lors de deux lancements connectés. L’horloge démarre à l’entrée de main. Elle exclut le chargeur dynamique et ne mesure pas le délai avant réception de la bibliothèque.
- Le scénario graphique final lancé avec `--smoke` a affiché sa première trame après 394 ms sous Wayland et 383 ms avec XCB sous XWayland. Après exclusion des 100 premières millisecondes qui suivent cette trame, les intervalles entre notifications de présentation avaient une médiane de 16,66 ms sous Wayland (199 intervalles, 95e centile 25,39 ms) et 16,68 ms sous XCB (188 intervalles, 95e centile 52,32 ms). Les intervalles incluent les pauses entre transitions. Ils ne mesurent pas directement les images perdues.
- Pour répéter, exécuter `QT_FORCE_STDERR_LOGGING=1 QT_QPA_PLATFORM=wayland ./build/sillage --smoke 2>frames.log`, puis substituer xcb. Les lignes frame-us donnent les horodatages en microsecondes à la réception de frameSwapped. Pour isoler le coût de chaque effet, une trace GPU et un scénario contrôlé par animation restent nécessaires.
