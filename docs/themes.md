# Thèmes Sillage · version 1

Sillage conserve sa disposition inspirée de Cider, avec une barre latérale, des fiches centrées sur les pochettes et un lecteur flottant. La palette par défaut reprend le thème sombre du portfolio de Leto. Les couleurs OKLCH ont été converties en sRGB. Le fond est noir (`#000000`), le texte blanc chaud (`#f9f8f6`), l’accent ambre (`#fea82f`) et l’indicateur de focus bleu (`#2f85fe`).

## Installer ou modifier un thème

Copiez [Lagune](../themes/lagune.json) ou [Papier](../themes/papier.json) sous `${XDG_CONFIG_HOME:-$HOME/.config}/Sillage/Sillage/theme.json`. Lagune place la barre latérale à droite et le lecteur en haut, densifie la grille et raccourcit les transitions. Papier propose une palette claire, une police à empattements, une grille plus large, une barre latérale repliée par défaut et des transitions instantanées.

Sillage recharge le fichier quand il est créé, modifié, remplacé ou supprimé. Vous pouvez aussi utiliser **Ctrl+Maj+R** ou **Réglages → Apparence → Recharger le thème**. Le rechargement met à jour les composants en place et conserve la page, la recherche en cours et la lecture. Si les dimensions changent, l’élément visible sert de repère de défilement dans les listes verticales et les grilles. Le défilement se recale sur les limites du contenu quand la nouvelle disposition affiche davantage d’éléments.

La priorité va des valeurs intégrées aux valeurs valides du fichier, puis aux préférences locales. **Vue compacte** sélectionne les jetons compacts. **Animations** peut désactiver toutes les transitions. L’accent et la visibilité de la barre latérale explicitement choisis sont conservés. **Accent du thème** et **Visibilité selon le thème** rendent la main au fichier pour chacun de ces réglages.

Une clé inconnue ou une valeur invalide est signalée dans **Réglages → Apparence** et sur la sortie d’erreur. Les autres clés valides restent actives. Un document illisible, mal formé, d’une version incompatible ou de plus de 64 Kio déclenche le retour aux valeurs intégrées. Les anciens fichiers sans `version` sont interprétés selon la version 1.

## Référence JSON

Le fichier est un objet JSON à clés plates et sensibles à la casse. Les clés sont facultatives. Les noms et formats ne dépendent pas de la langue de l’interface. Les mesures sont en pixels logiques et les durées en millisecondes.

| Clé | Par défaut | Valeur |
|---|---|---|
| `version` | `1` | Entier `1` |
| `background`, `sidebar`, `surface` | `#000000`, `#030303`, `#fa161b22` | Fond de page, barre latérale et panneaux, surfaces flottantes |
| `hover`, `border` | `#161b22`, `#29251f` | Survol et bordures |
| `text`, `secondary` | `#f9f8f6`, `#bcbfc3` | Texte principal et secondaire |
| `accent`, `onAccent`, `focus` | `#fea82f`, `#000000`, `#2f85fe` | Accent, texte sur l’accent et focus clavier |
| `shade`, `topShade`, `artShade` | `#55000000`, `#88000000`, `#20000000` | Fonds des boutons, voile supérieur et modal, voile de pochette |
| `showBackdrop` | `true` | Booléen, affiche la pochette en arrière-plan |
| `artOpacity`, `artFade` | `0.78`, `0.59` | Nombres, 0–1 et 0,05–1. Opacité de la pochette et position de la fin de son dégradé |
| `font` | `"Noto Sans"` | Nom de famille de 1 à 80 caractères. Qt choisit une police de secours si elle est absente |
| `size` | `14` | Entier 11–18, taille du texte courant |
| `smallOffset`, `headingOffset`, `titleOffset` | `2`, `8`, `24` | Entiers 1–3, 4–12 et 12–32. Écarts à `size`, soustraits pour les petits textes et ajoutés pour les titres |
| `spacing`, `compactSpacing` | `9`, `6` | Entiers 5–12 et 4–8. L’espacement intérieur vaut le double et la marge de page le quadruple |
| `radius`, `borderWidth` | `10`, `1` | Entiers 0–24 et 1–3, rayon et contour des composants |
| `rowHeight`, `compactRowHeight`, `trackExtraHeight` | `39`, `33`, `16` | Entiers 36–46, 30–38 et 10–22. Une ligne de piste ajoute `trackExtraHeight` à la hauteur de ligne active |
| `iconSize`, `sliderThickness` | `18`, `4` | Entiers 14–22 et 2–8, icônes et pistes des curseurs |
| `sidebarWidth`, `sidebarPosition`, `showSidebar` | `214`, `"left"`, `true` | Entier 185–260, `"left"` ou `"right"`, booléen |
| `playerHeight`, `playerPosition`, `showPlayer` | `94`, `"bottom"`, `true` | Entier 86–126, `"bottom"` ou `"top"`, booléen. La hauteur effective tient aussi compte de la taille des commandes |
| `showVolume` | `true` | Booléen, affiche le volume dans le lecteur |
| `panelWidth`, `panelBreakpoint` | `310`, `1120` | Entiers 260–340 et 1100–1500. Largeur maximale du panneau file/sorties et largeur de fenêtre au-delà de laquelle il réserve de la place |
| `gridCellWidth`, `railCellWidth`, `featureCoverSize` | `174`, `154`, `265` | Entiers 135–250, 120–230 et 160–320. Largeurs cibles des cartes et largeur maximale de la pochette principale |
| `duration`, `slowFactor` | `155`, `1.6` | Entier 0–500 et nombre 1–2. Les transitions longues utilisent le produit arrondi. Zéro les désactive |
| `easing`, `pageSlide` | `"outCubic"`, `true` | `"outCubic"`, `"inOutQuad"` ou `"linear"`, puis booléen pour le déplacement à l’entrée d’une page |
| `pressScale`, `coverScale`, `disabledOpacity` | `0.94`, `0.98`, `0.45` | Nombres 0,85–1, 0,85–1 et 0,3–0,8. Échelle des boutons pressés et des pochettes survolées, opacité des commandes désactivées |
| `tooltipDelay` | `550` | Entier 0–1500, délai d’apparition des infobulles |

Les couleurs acceptent les formats de QColor, par exemple un nom SVG, `#RRGGBB` ou `#AARRGGBB` avec l’alpha en premier. Les limites typographiques et géométriques gardent les commandes utilisables dans la fenêtre minimale de 900 × 580. La grille conserve au moins trois colonnes et le panneau reste limité à 31 % de la largeur de la fenêtre. La durée maximale d’une transition longue est d’une seconde. Les tailles de décodage des pochettes, les raccourcis, la temporisation de recherche, les ratios d’adaptation et les seuils de visibilité des commandes restent des décisions de l’application.

## Extension et modèle de sécurité

`src/theme.cpp` possède les valeurs par défaut et la validation. Le singleton `ui/T.qml` fournit aux composants les valeurs résolues et les métriques dérivées. `Main.qml` assemble les vues intégrées avec leurs propriétés et signaux. Sa propriété QML `playbackControls` reçoit le composant de commandes du lecteur, `Dock.qml` par défaut. Le code de confiance peut y fournir un autre composant. Le conteneur applique la position, la taille et la visibilité définies par le thème. La navigation et la lecture restent portées par l’application.

La version 1 lit uniquement des données JSON bornées. Elle n’évalue aucun script, n’importe aucun QML et n’accepte aucun chemin de composant ni URL de ressource dans un thème. Les pages QML propres aux fournisseurs proviennent des adaptateurs livrés avec Sillage. Elles accèdent aux objets du contexte Qt de l’application et font donc partie du code de confiance. Tout futur remplacement exécutable devra être approuvé et bénéficier d’un contrat explicite avant d’accéder à ce contexte.
