# Apparence et disposition de Sillage

[English](themes.md)

Ouvrez les réglages avec **Ctrl+,**. Les modifications sont immédiates. Dans l’onglet **Layout**, choisissez un lecteur flottant en bas de la page, ou fixe sur le cadre de la fenêtre, en haut ou en bas, à la lumière de la pochette en lecture. Réglez aussi la densité. **Compact** resserre l’espace entre les éléments sans changer leur taille. Faites glisser le bord intérieur de la navigation pour l’élargir, jusqu’à la largeur du panneau de droite. Sillage retient cette largeur. Un double-clic sur le bord ou **Restore defaults** rétablit la largeur par défaut. Le bouton de la barre latérale la replie pour la session. Si la recherche est disponible, **Ctrl+K** la rouvre.

Dans l’onglet **Appearance**, choisissez le thème sombre, clair ou personnalisé. Sélectionnez un accent, ou dépliez **Font and colors** pour remplacer la police ou une seule couleur. Saisissez une famille de police installée ou une couleur opaque comme `#72e0ce`, puis validez avec Entrée ou la coche. Dans un champ remplacé, la flèche rétablit la valeur du thème. **Reduced** conserve de courts fondus et supprime les déplacements et changements d’échelle animés. **Off** désactive les transitions. La vitesse s’applique aux transitions actives. Le fond illustré et le flou ont des commandes distinctes. Le flou concerne uniquement l’image dans Sillage. Sans Qt Quick Effects ou accélération graphique, l’image reste visible sans effet.

### Colonnes et verre central

**Columns** règle la navigation et le panneau latéral ouvert. Le verre satiné (**Satin glass**) ajoute un dégradé discret, qui s’estompe autour de la page. Les colonnes unies (**Solid**) reprennent la couleur **Columns** de **Font and colors**. Le style ambre et bleu (**Amber and blue**) fait davantage ressortir les deux couleurs. Par défaut, le verre associe l’ambre `#fea82f` au bleu `#2f85fe`. Modifiez **Accent** et **Reflection** dans **Font and colors** pour choisir votre palette. **Tint** dose la teinte des colonnes, de la page et de la lumière d’un lecteur fixe. **Reflection**, parmi les options du verre, règle la présence de la seconde couleur sur la page.

**Page background from the cover** donne à une page les couleurs de sa propre pochette. Une page qui n’en a pas, comme l’accueil, prend celles du morceau dans le lecteur, même en pause. Quand le lecteur est vide, elle a les couleurs du thème.

Lorsque ce réglage est activé, **Columns in the colors of what plays** teinte les dégradés avec les deux couleurs dominantes de la pochette du morceau en lecture. Elles prennent la place de l’accent et du reflet. En pause ou sans pochette, les colonnes retrouvent les couleurs du thème. Pour conserver ces couleurs pendant la lecture, désactivez cette option. Les pages suivent toujours les pochettes.

**Pattern** règle le motif du verre central indépendamment des colonnes.

- **Fixed** mémorise une position dans un cycle de deux minutes. Déplacez le curseur **Position** pour prévisualiser le motif.
- **Random** tire un motif immobile à l’ouverture de la fenêtre. Il reste en place quand vous changez de page ou de morceau. **New pattern** en tire un autre.
- **Animated** parcourt le cycle avec les animations sur **Full** et l’accélération graphique activée. **Reduced** et **Off** figent le motif. Le rendu logiciel utilise un dégradé statique.

En mode aléatoire ou animé, **Keep this pattern** enregistre la position actuelle et active le mode fixe.

## Fichier facultatif et restauration

Copiez [Lagune](../themes/lagune.json) ou [Papier](../themes/papier.json) dans `${XDG_CONFIG_HOME:-$HOME/.config}/Sillage/Sillage/theme.json`. Sans choix explicite, Sillage utilise **Custom** si le fichier existe, sinon **Dark**. Le mode personnalisé applique le fichier à la palette de base. Les modes sombre et clair ignorent le fichier. Les préférences individuelles enregistrées sont prioritaires dans les trois modes, sous réserve de validation.

- **Reload the theme file** ou **Ctrl+Maj+R** relit le fichier. La création, le remplacement, la modification et la suppression du fichier provoquent aussi un rechargement.
- **Use the file values** efface les préférences locales d’apparence et active le mode personnalisé.
- **Restore defaults** rétablit le thème sombre, le lecteur flottant et la largeur de la navigation. Le fichier, le compte et la lecture sont préservés.

## Schéma de la version 2

Le fichier contient un objet JSON plat de 64 Kio maximum. Les clés facultatives respectent la casse. La première valeur indiquée est la valeur par défaut.

| Clé | Valeurs acceptées |
|---|---|
| `version` | `2` |
| `base` | `dark`, `light` |
| `playerStyle` | `floating`, `fixed` |
| `playerPosition` | `bottom`, `top`. Seul un lecteur fixe peut être en haut. Un lecteur flottant reste en bas |
| `columnStyle` | `satin`, `solid`, `duo` |
| `columnTint` | `playback`, `theme` |
| `glassMode` | `fixed`, `random`, `animated` |
| `glassSeed` | `0` par défaut, nombre entier de 0 à 119999 en millisecondes |
| `tintStrength`, `reflectionStrength` | `65` et `8` par défaut, pourcentages entiers de 0 à 100 |
| `reflection` | `#2f85fe` par défaut, couleur Qt opaque. `secondary` règle la couleur du texte secondaire |
| `density` | `standard`, `compact` |
| `motion` | `full`, `reduced`, `off` |
| `speed` | `normal`, `fast`, `slow` |
| `progressStyle` | `bar`, `waveform`. La forme d’onde exige une enveloppe fournie par la source et revient sinon à la barre |
| `blur`, `showBackdrop` | Booléens JSON, activés par défaut |
| `font` | Famille installée aux dimensions adaptées, 80 caractères maximum. Noto Sans ou police du système par défaut |
| `background`, `sidebar`, `surface`, `hover`, `border`, `text`, `secondary`, `accent`, `onAccent`, `focus` | Couleurs Qt opaques héritées de la palette de base. `hover` remplit les pochettes sans image et, dans un thème clair, les colonnes |

Sillage vérifie le contraste du texte et de l’accent sur les surfaces et le fond illustré (4,5:1), du focus (3:1) et du texte sur l’accent (4,5:1). Il corrige les couleurs incompatibles et signale les valeurs refusées dans les réglages et sur la sortie d’erreur. Un fichier invalide ou incompatible rétablit les valeurs intégrées. Aucun thème ne peut charger de code, de QML, de fichier de police ou de ressource distante.

Les fichiers de version 1 ou sans version conservent les couleurs, polices et choix de fond compatibles. Un ancien fond clair sélectionne la base claire. Les dimensions, opacités, durées, courbes et clés `showSidebar`, `showPlayer` et `showVolume` sont ignorées et signalées. `sidebarPosition` plaçait la navigation à droite dans une version précédente et n’a plus d’effet. La première écriture des préférences reprend le mode compact, la désactivation des animations et l’accent enregistrés. Les anciens réglages de visibilité sont abandonnés. Le fichier de thème original reste intact.
