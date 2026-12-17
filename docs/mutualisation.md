# Mutualisation de Qlock et NyxMap

| Fonction | Couche |
| --- | --- |
| Déclencheurs, décisions de branchement, achèvement, concurrence et rejeu horodaté | PXS-Core `pxs-core::scenario` |
| Horloge de cues, groupement, dossiers, dégroupement et duplication | PXS-Core `pxs-core::sequence` |
| Appareils, ports, découverte et menus de paramètres | PXS-Qt Device Manager et DeviceTargetMenu |
| Édition du graphe, chronologie, interactions, presets et transport de répétition | PXS-Qt `pxs::scenario` |
| Table de cues, presse-papiers, éditeur de groupes et annulation de séquence/profils | PXS-Qt `pxs::sequenceview` |
| Fenêtre principale, dispositions, fichiers projet et démonstration | Qlock |

NyxMap appelle désormais les fonctions communes pour le groupement et le dégroupement, les dossiers, le presse-papiers, l’annulation des définitions et profils, la saisie du timecode et le suivi de ses horloges. Son panneau reste en charge de ses snapshots et presets liés à la composition, de sa bibliothèque, de la simplification des cues et des commandes d’édition liées à ses lignes. Qlock utilise la table partagée et n’embarque pas le panneau NyxMap.

## Périmètre du rejeu

Le rejeu charge la dernière capture entière avec les timestamps et l’ordre des entrées. Il remet les valeurs initiales connues et la position des timelines actives. Les règles du projet courant déterminent le résultat. Il ne restitue pas l’historique interne des filtres, les attentes déjà engagées dans le séquenceur ou les manipulations manuelles faites pendant la prise. La capture conserve jusqu’à 200 000 événements numériques et signale l’arrêt à cette limite.
