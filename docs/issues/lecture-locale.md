# Inclure Sendspin dans l’installation Linux de Sillage

## Problème

Sillage démarre automatiquement la sortie « Ce PC », mais son installation CMake ne fournit pas Sendspin. Sur une machine neuve, la bibliothèque peut donc fonctionner sans que le PC puisse lire de musique. L’environnement audio privé du dossier de compilation masque ce problème en développement.

## Objectif

Après installation de Sillage et connexion à un serveur Music Assistant compatible, l’utilisateur peut écouter un morceau sur son ordinateur sans installer ni configurer manuellement Sendspin.

## Critères d’acceptation

- [ ] Chaque paquet Linux distribué fournit le client Sendspin et ses dépendances audio ou les installe automatiquement.
- [ ] Le lancement depuis le menu du bureau fonctionne sans environnement de développement ni modification du PATH.
- [ ] « Ce PC » est sélectionné par défaut même si un navigateur ou un autre lecteur est disponible. Un choix distant explicite est conservé.
- [ ] Le premier morceau demandé pendant le démarrage est joué dès que la sortie est prête.
- [ ] En cas d’échec, Sillage indique la cause et propose de réessayer ou de sélectionner un autre lecteur.
- [ ] Un test sur une installation vierge vérifie un signal PCM non silencieux sur une sortie virtuelle dédiée et la fermeture du processus audio à la sortie.
- [ ] La documentation décrit l’installation et les éventuelles contraintes du serveur.
