# NOIRNUIT CHOIR 1.0

Effet vocal VST3 x64 pour Windows, construit avec JUCE 8.0.6 et CMake. Aucun fichier audio externe requis.

## Compiler sur GitHub
1. Créer un dépôt vide (privé de préférence). Extraire le ZIP.
2. Importer **le contenu** du dossier : CMakeLists.txt, Source et .github (dossier caché). Le fichier .github/workflows/build.yml doit être à la racine du dépôt sous ce chemin exact. Avec GitHub Desktop, copier les fichiers dans le dépôt local, commit puis push.
3. Dans Actions > Build Windows VST3 > Run workflow, choisir main. Le push sur main/master déclenche aussi la compilation.
4. Après succès, ouvrir le run et télécharger l'artifact NOIRNUIT-CHOIR-Windows-x64. Extraire le ZIP et copier le bundle complet NOIRNUIT CHOIR.vst3 dans C:\Program Files\Common Files\VST3.
5. Dans FL Studio : Options > Manage plugins > Find installed plugins. Insérer CHOIR sur une piste mixer.

## Réglages de départ (Voices / Humanize / Width / Detune / Timing / Tone / Follow / Space / Mix)
- Natural doubles: 6 / 35 / 70 / 7 / 14 / -10 / 75 / 12 / 25
- Ethereal: 20 / 55 / 100 / 14 / 35 / 10 / 60 / 45 / 50
- Dark ensemble: 16 / 50 / 85 / 10 / 27 / -55 / 70 / 28 / 40
- Bus parallèle : Mix 100%, régler le niveau du bus dans FL Studio.

Modes : Unison conserve la mélodie; Octaves ajoute +/-12 demi-tons; Fifths ajoute +7/-5; Open choir combine octaves et quinte. Les intervalles sont fixes, pas de détection de gamme. Utiliser de préférence Unison pour suivre une lead dans n'importe quelle tonalité.

## DSP / limites
32 voix indépendantes, pitch shifting par doubles têtes de lecture à fenêtres croisées, modulation lente, dispersion temporelle, couleur par filtrage (pas de véritable correction de formants), panoramique, enveloppes de suivi des attaques et réverbération stéréo. La branche wet est mono vers stéréo ; le signal dry conserve sa stéréo. L'effet wet possède des délais intentionnels, la branche dry reste immédiate. Les contrôles sont automatisables et l'état est sauvegardé par le DAW. Pas de modèle IA ni d'identification du chanteur, pas de génération de nouvelles paroles. Des artefacts de pitch sont possibles, particulièrement avec les octaves et les consonnes. Les paramètres de presets ci-dessus sont manuels.

## Validation
Le projet source et le workflow sont fournis, mais la compilation Windows et les tests audio en DAW n'ont pas été exécutés dans l'environnement de création (réseau GitHub indisponible). Vérifier dans Actions, puis tester le plugin avec une voix sèche, en bypass, en mono et à plusieurs fréquences d'échantillonnage. JUCE est récupéré lors de la configuration ; respecter sa licence si vous redistribuez le plugin.
