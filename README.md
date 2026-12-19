<p align="center"><img src="resources/qlock.svg" alt="" width="200"></p>

<h1 align="center">Qlock</h1>
<p align="center"><strong>Séquencer des éléments sur une base temporelle.</strong><br>
Compose et joue des scénarios audiovisuels avec timelines, cues, presets, capteurs et branches simultanées.</p>

Le dépôt assemble les composants partagés de PXS-Qt.

## Marque

Le logo ([resources/qlock.svg](resources/qlock.svg)) montre une séquence de blocs sur trois pistes, le long d’une règle temporelle et sous une tête de lecture : les blocs passés sont pleins, ceux à venir sont atténués. Il partage la palette de Krumb sur un fond sombre.

L’icône de l’application est peinte depuis le logo par `src/logo.cpp`. Pour régénérer les fichiers de `packaging/` :

```sh
cmake --build build/qlock --target make_icons
./build/qlock/make_icons packaging/
iconutil -c icns packaging/qlock.iconset -o packaging/qlock.icns
rm -rf packaging/qlock.iconset
```

## Compiler

Qt 6.5+, CMake 3.21+ et un compilateur C++20. Initialiser les dépendances avec `git submodule update --init --recursive`. Qlock utilise `pxs::scenario` pour les vues et l’adaptation Qt, et `pxs-core::scenario` pour le graphe et le flux horodaté.

```sh
./build.sh
open build/qlock/Qlock.app
ctest --test-dir build/qlock --output-on-failure
```

Le script accepte `-DPXS_QT_DIR=/chemin/vers/pxs-qt` et `-DPXS_CORE_DIR=/chemin/vers/pxs-core`.

## Composer et jouer

- **Édition** ouvre l’éditeur de timelines partagé. Ajoutez une timeline et ses pistes, sélectionnez les cibles dans les menus du Device Manager, puis placez des clés ou des événements. Le transport propose une lecture, une boucle, ou un aller-retour, avec un nombre de passages ou ∞.
- **Scénario** ouvre le graphe éditable, les règles, la trace et les timelines actives. Créez une règle ou une timeline, déplacez les nœuds, puis tirez un port de sortie vers un autre nœud. Un lien de timeline vers règle déclenche à la fin naturelle de cette timeline. Une fin peut revenir vers une timeline précédente. Une interaction route une valeur ou lance une timeline au franchissement d’un seuil à la hausse ou à la baisse. La règle peut être limitée à la durée d’une autre timeline. Elle peut jouer en parallèle, remplacer une timeline ou attendre sa fin. Un nouveau signal peut être ignoré, relancer la branche ou mettre un lancement en attente.
- **Régie** utilise le même projet. Le menu Edit cues propose le presse-papiers, les groupes simultanés et les groupes à un GO par cue. Une source d’horloge et le timecode de chaque cue se règlent depuis la table et l’inspecteur. Les cues peuvent piloter une timeline, rappeler une valeur de preset ou lancer plusieurs timelines ensemble. Le séquenceur partagé gère GO, les attentes et l’enchaînement automatique.
- **Panneaux** ouvre d’autres instances du Device Manager, de la bibliothèque, de la répétition ou des éditeurs. Déplacez un panneau par sa barre de titre pour l’ancrer ou le détacher. Chaque espace retient sa disposition.
- **File** crée, ouvre et enregistre des fichiers `.qlock`. Le projet courant et les espaces sont également mémorisés à la fermeture. Un projet s’ouvre en simulation.

### Démonstration

Ouvrir **File → Open demo**. En Régie, le premier GO lance Ambiance en boucle et Projection en parallèle. Dans Scénario, ouvrez l’onglet Rules, sélectionnez « Présence détectée », puis **Simulate input** avec une valeur de 1. Accueil se lance pour trois passages pendant que les autres timelines continuent. L’événement ambré de la trace ouvre son explication. La fin d’Accueil déclenche Retour au calme. Dans Répétition, **Record session** enregistre les entrées numériques de tous les capteurs, même avec les sorties simulées, **Stop capture** termine l’enregistrement et **Replay session** réinjecte les valeurs avec leur espacement d’origine. Le rejeu force les sorties en simulation et fonctionne avec les règles actuellement éditées. La dernière capture fait partie du fichier projet.

Pour essayer sur le réseau, désactivez la simulation. La démo reçoit `/presence` sur UDP 9000 et vise `127.0.0.1:9001`. Les cibles sont visibles dans le Device Manager. Pour deux pistes actives qui écrivent en continu sur la même cible, la timeline créée en dernier a la priorité et la trace signale le partage de cible. Les événements ponctuels sont envoyés à leur échéance.

## Design et mutualisation

- Captures Qt [Édition](docs/qlock-edit.png), [Scénario](docs/qlock-scenario.png), [Régie](docs/qlock-live.png).
- [Maquettes et choix UX](docs/scenario-ux.md).
- [Audit du séquenceur de NyxMap et limites actuelles](docs/mutualisation.md).

## Repères

**Timelines**, **Scenario** et **Cue list** sont accessibles avec ⌘1, ⌘2 et ⌘3 (Ctrl sous Windows et Linux). Pour connecter une piste, cliquer sur sa cible. Pour connecter un capteur, ouvrir **Scenario → Rules** et choisir sa source. La barre du haut permet d’afficher les appareils, la bibliothèque et la répétition à la demande.

**Settings** permet de désactiver la découverte OSCQuery ou la restauration de session au démarrage. Les mises à jour sont vérifiées auprès des versions publiées sur GitHub.
