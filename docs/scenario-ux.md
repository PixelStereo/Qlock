# Scénario et répétition

La vue centrale associe les règles d’exécution à la chronologie de ce qui se passe. En sélectionnant un événement, on retrouve sa source dans le Device Manager, la règle appliquée et les branches concernées. L’inspecteur peut s’ancrer ou flotter comme les autres panneaux à rail.

## Composer

Un bloc contient une timeline, une séquence ou un preset. Sa répétition est visible sur le bloc et réglable dans l’inspecteur. Les modes proposés sont une fois, un nombre de tours ou en continu jusqu’à un arrêt explicite.

Une règle relie un événement à une action. Pour un capteur, le menu Source reprend les paramètres du Device Manager. Par exemple, « Seuil franchi à la hausse » devient vrai lors du passage sous le seuil vers au-dessus du seuil. Un anti-rebond peut traiter les oscillations autour du seuil. La règle précise quand elle s’applique et nomme l’action qu’elle effectue.

## Exécuter

- **Lancer en parallèle** ouvre une branche indépendante avec son propre compteur. Ambiance peut tourner à l’infini pendant qu’Accueil joue trois tours et que Projection poursuit sa lecture.
- **Remplacer** arrête la branche désignée et lance sa remplaçante.
- **Attendre la fin** déclenche la suite quand la branche désignée se termine. Si elle boucle indéfiniment, la règle affiche la condition d’arrêt nécessaire.
- **Si déjà en cours** propose d’ignorer le signal, de redémarrer la branche ou de garder un déclenchement en attente.

Si deux branches envoient des valeurs sur le même paramètre, la cible affiche les deux auteurs et demande une règle. Une priorité explicite se lit directement dans l’inspecteur.

## Répéter

Injecter une valeur de capteur en simulation crée un événement dans le journal. Ce point sélectionne le signal d’entrée, le test de la règle et le lancement ou le refus qui en résulte. On peut rejouer la même entrée après avoir modifié un seuil, avec les sorties simulées. La régie conserve une vue plus compacte de l’activité et de la prochaine action manuelle.

## Maquettes

- [Carte de scénario avec remplacement](maquette-scenario.png)
- [Chronologie de branches parallèles](maquette-parallele.png)
- [Scénario lié à sa répétition](maquette-repetition.png)

Concepts réalisés avec ImageGen.

## Briefs

### Carte

UI mockup, single full bleed widescreen 16:9 desktop screenshot of Qlock, French professional OSC audiovisual installation editor, original dark graphite crisp macOS Qt application. Show the real workflow of designing a sensor-triggered looping scenario, readable typography, calm density, mint for active, lavender for actions, amber for waiting. Compact titlebar Qlock with Édition / Régie, active tab Scénario. Left reusable narrow icon rail and Device Manager with OSC source « Capteur de présence » selected and address « /presence », plus a small simulation control labeled « Simuler présence ». Center wide structured vertical scenario flow with solid connectors and explicit arrow for loop return. Blocks in order: « Ambiance » with « Répéter à l’infini » then an outgoing transition clearly labeled « Présence détectée » from the loop to « Accueil » with « Répéter 3 fois » and small summary « Lance la timeline Accueil », then « Retour à Ambiance ». Show that the sensor exits the infinite ambience loop. Keep layout elegantly aligned, no spaghetti. On right reusable rail and « Déclencheur » inspector, real form with « Source   Capteur /presence », « Condition   Franchit 0,65 à la hausse », « Anti-rebond   300 ms », « Si déjà en cours   Ignorer », « Quand   Ambiance seulement ». Bottom narrow simulation log with « 12:04:08 · Capteur reçu » and « 12:04:08 · Accueil lancé ». No random badges, no graphic decorations, no marketing, no photographs. Generous legible space for the scenario, labels in correct French.

### Branches parallèles

High-fidelity UI mockup, single wide 16:9 screenshot, Qlock original French desktop application for audiovisual installation, dark graphite native macOS studio tool typography, clean grid. Tab « Scénario » active, clock 00:01:24.700. Primary view is an elegant execution timeline with 3 parallel horizontal swimlanes on one shared time ruler, readable at a glance. Lane 1 « Ambiance » status « En cours · boucle ∞ », repeating cyan clips, continuing across the other branches and beyond the current playhead. Lane 2 « Accueil » status « Tour 2 / 3 », exactly three equal violet adjacent clips « 1 », « 2 », « 3 », starts at a clearly labeled trigger marker « Présence /presence » while Ambiance continues uninterrupted; the current playhead cuts the second violet clip. Lane 3 « Vidéo » status « En cours », one purple spacious « Projection » clip that overlaps both lanes. Use a single strong vertical mint playhead line, literal textual labels, clear spacing. Left narrow repeatable icon rail and Device Manager with « Sources » and selected « Présence /presence ». Right narrow repeatable rail and a clean « Déclencheur » inspector with dropdowns « Action : Lancer Accueil », « Exécution : En parallèle », « Si déjà en cours : Ignorer », « Répéter : 3 fois ». Below inspector show one tiny useful target conflict status « Priorité vidéo : Accueil ». Small event log bottom with one sensor event and branch launched. Professional readable sober, high density but no visual noise, no gradients, no decorative filler, no marketing, no photographs, show ONE entire app screenshot straight on.

### Répétition

One high-fidelity screenshot of an original innovative audiovisual scenario design desktop product called Qlock, wide 16:9 edge-to-edge, French UI, immaculate typographic hierarchies. Show a single workspace with two synchronized views stacked and a shared selection. TOP 55% « Scénario » is a visual score of aligned clean logic blocks: a long mint Ambiance ∞ bar remains active, an amber event chip « Présence /presence » drops via a vertical arrow into a violet independent branch « Accueil ×3 » labeled « En parallèle ». Lower 40% « Répétition » is a time-aligned event trace, ruler, subtle signal curve crossing threshold 0,65 at a bright selected amber marker, then three violet repeat blocks on the Accueil row while Ambiance continues across the entire view. Selecting the marker highlights the connected amber trigger and matched violet branch in the upper view. This linkage is the central visual idea and must read immediately. Toolbar has modest useful controls « Simuler présence », « Rejouer », « OSC simulé ». Narrow far-left repeatable icon rail for modes, short device panel with only Capteur /presence and selected state. Far right compact floating panel « Pourquoi ? » displays a clearly readable causal chain: « 12,4 s · Seuil franchi », « Ambiance continue », « Accueil lancé · 1/3 ». Design language: near-black graphite, warm off-white, functional colors mint violet and amber, original precise typography, thin hairline separators, honest negative space, no decorative art, no redundant badges, no gradients, no photos, no external framing or explanatory poster. Render polished product mockup with coherent readable French.
