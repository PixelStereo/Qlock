# Mutualisation de Qlock et NyxMap

| Fonction | Couche |
| --- | --- |
| Déclencheurs, décisions de branchement, achèvement, concurrence et rejeu horodaté | PXS-Core `pxs-core::scenario` |
| Horloge de cues, groupes, références, arbre de bibliothèque, comparaison et précédent de simplification | PXS-Core `pxs-core::sequence` |
| Appareils, ports, découverte et menus de paramètres | PXS-Qt Device Manager et DeviceTargetMenu |
| Édition du graphe, chronologie, interactions, presets et transport de répétition | PXS-Qt `pxs::scenario` |
| Table de cues, presse-papiers, rail de bibliothèque, glisser-déposer, comparaison de snapshots et progression des rappels | PXS-Qt `pxs::sequenceview` |
| Fenêtre principale, dispositions, fichiers projet et démonstration | Qlock |

NyxMap fournit le catalogue, les valeurs stockées et les actions de rappel à partir de sa composition. Les vues partagées affichent sa bibliothèque, ses dossiers, ses comparaisons et la progression des rappels. Le cœur calcule les références, refuse les appels circulaires, reconstruit le précédent et identifie le contenu redondant. NyxMap fournit au cœur les règles d’invalidation propres à ses médias, effets, interactions et géométries.

La capture d’un snapshot et l’ajout de sa cue s’annulent ensemble. La simplification d’une cue produit un preset indépendant lorsque la source est un snapshot ou qu’un preset est référencé par plusieurs cues. Les commandes de transport conservées gardent leur effet au rappel.

## Périmètre du rejeu

Le rejeu charge la dernière capture entière avec les timestamps et l’ordre des entrées. Il remet les valeurs initiales connues et la position des timelines actives. Les règles du projet courant déterminent le résultat. Il ne restitue pas l’historique interne des filtres, les attentes déjà engagées dans le séquenceur ou les manipulations manuelles faites pendant la prise. La capture conserve jusqu’à 200 000 événements numériques et signale l’arrêt à cette limite.
