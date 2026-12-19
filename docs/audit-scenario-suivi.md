# Suivi de l’audit Scenario du 17 décembre 2026

Le périmètre corrigé est le chemin d’exécution de Qlock sous Linux. Pour une régie, conserver une sauvegarde au format d’origine et vérifier les routages en simulation avant d’autoriser les sorties. Les anciens lecteurs qui utilisent la position des presets ne doivent pas rouvrir les documents de version 2.

## Révisions vérifiées avant les modifications

| Dépôt | Révision | Constat |
| --- | --- | --- |
| pxs-core | 4be6487 | CI de branche réussie. Le graphe et les helpers de séquence audités sont inchangés depuis c9e7fcf. |
| pxs-qt main | 9292087 | Référence 4be6487. CI globale en échec, cinq tâches réussies et macOS annulé dans la [tentative consultée](https://github.com/PixelStereo/pxs-qt/actions/runs/50266984662). |
| Qlock (anciennement OSCQlock) | 90d5ec7 | CI de branche réussie. Le projet utilise pxs-qt 5a3e5e9, avec variables et presets à plusieurs valeurs. Les corrections locales partent de d75e9b8, qui corrige les avertissements de compilation sur cette branche. |
| NyxMap | 3de66899d | Utilise pxs::sequence et son moteur existant. Aucun remplacement du moteur. |
| AtemRemoteOSC, DMXPulse, ISFLab, MpOsc, Krumb | fb1903374, 1b87ce5c4, f83b21e0a, e7a7fd901, 9fd35de70 | Comme NyxMap, utilisent pxs-qt 5edb22fb1 et indirectement pxs-core 6efb4a4. |
| pxs-flutter | 5ad08e9ba | Utilise désormais 4be6487. |
| OSCQontrol (anciennement Kadran) | 2bf3473 | Le manifeste Flutter référence pxs-flutter 31a8b1b et pxs-core 383d7f8. Les tests de Qlock ne couvrent pas cette application. |
| OSC---MIDI | 25fc0a159 | Utilise toujours pxs-qt f6928bbf6. |

Les références de Max4Live, OMTCam, LiveOSCQuery, pxs-faust, pxs-av et pxs-texshare concordent avec l’annexe initiale. Synop, cité dans l’audit initial, n’existe plus et sort du périmètre de validation.

## Ce qui change

| Points | Comportement et limites |
| --- | --- |
| C01 | Si un callback remplace les règles, réinitialise le graphe ou annule les demandes, le traitement courant s’arrête. Le signal suivant emploie les nouvelles règles. |
| C02–C06 | La condition de lecture est vérifiée à l’admission et au départ différé. Une seule attente par règle conserve la cause la plus récente. Une cible en pause est occupée. Le délai anti-rebond commence à l’admission, y compris si la cible est occupée ou absente. Un relais continu respecte sa condition sans filtrage des fronts. Les règles identiques au même emplacement gardent leur état. Un déplacement peut le réinitialiser. |
| C07, Q05 | L’éditeur et le chargement refusent les cycles automatiques explicites de relais et de fins de lecture. Les entrées reçues pendant une écriture ou un cycle sont horodatées et mises en attente, avec une limite de 4 096 et un message de saturation. Les boucles passant par des appareils externes demandent encore une vérification du routage. |
| C08–C12 | Les attentes des groupes imbriqués survivent au regroupement. Une cue temporisée après la première empêche le regroupement. Une destination supprimée annule le déplacement. Le premier échantillon de l’horloge reste silencieux par défaut. Le moteur permet de demander un rattrapage initial, un déplacement continu ou un saut explicite. La vue de session est empruntée. Un fondu personnalisé empêche la simplification statique. |
| Q01, Q07, Q10 | Identifiants persistants de presets et compteur sauvegardé sous forme de chaînes. Les anciens indices commencent à 1. Les presets scalaires et multivaleurs non versionnés sont migrés. Les doublons et les données de session ou positions invalides sont refusés avant le remplacement. Le chargement revient en simulation. La validation des appareils externes dépend de l’hôte. |
| Q02–Q04, Q06 | La relecture découpe le temps aux instants enregistrés. La minuterie interactive reste à 20 ms. La relecture ne restaure pas l’intégralité des états internes. Les fondus des snapshots, les sorties multicomposantes atomiques et la parité entre cadences restent à valider ou à développer. |
| Q08–Q09, Q11–Q12 | Si le modèle change durant un glisser-déposer, le geste est annulé et la vue reconstruite. Les commandes protégées vérifient la durée de vie du modèle et la révision du document. La vue refuse un collage venant d’un autre document. La fermeture de tous les éditeurs en cours d’interaction reste à tester. |
| Q13–Q15 | Les historiques de lecture et conflits sont bornés. L’installateur vérifie les écritures et attend la fermeture des fenêtres. La validation sur macOS et Windows, les essais de mise à l’échelle et les mesures de charge restent ouverts. |

## Vérifications reproductibles

Depuis la racine de Qlock, après avoir récupéré les deux sous-modules aux révisions indiquées par Git, avec CMake, un compilateur C++20 et Qt 6.8.3 disponibles.

```sh
cmake -S third_party/pxs-qt/third_party/pxs-core -B build-core -DPXS_CORE_BUILD_TESTS=ON
cmake --build build-core --parallel 2
ctest --test-dir build-core --output-on-failure
cmake -S . -B build -DPXS_CORE_BUILD_RTMIDI=OFF
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure --timeout 90
```

La configuration sans RtMidi permet les essais logiciels. Pour la validation matérielle, utiliser le backend MIDI de production et le matériel cible. En cas de publication, rendre les commits de pxs-core accessibles avant ceux de pxs-qt, puis publier Qlock.

## Résultats locaux

Les 53 tests de pxs-core et les 5 tests de Qlock ont réussi sous Linux avec GCC 14 et Qt 6.8.3. Les tests ciblés de graphe et de bibliothèque de séquences ont également été exécutés avec ASan et UBSan. La matrice de lancement exerce 576 combinaisons. Les cinq tests applicatifs couvrent la charge OSCQuery, le démarrage hors écran, les documents et annulations, la session et la boucle OSC locale. Ces résultats ne couvrent ni les appareils de spectacle ni les installateurs Windows et macOS.
