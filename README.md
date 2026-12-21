# Undertow Bass

![Interface](docs/undertow-ui.png)

Plugin VST3 pour basse : préampli saturé façon « bass DI à lampe » (design original), compresseur, boost et chargeur d'IR de baffle. Fait pour Reaper sous Windows (fonctionne dans tout hôte VST3).

## Chaîne du signal

```
Input → Compresseur → Boost → Drive (+ Blend propre) → EQ → Cab / IR → Level
```

| Section | Réglages | Notes |
|---|---|---|
| **Compressor** | Thresh, Ratio, Attack, Release, Makeup, Mix, ON/OFF | Feed-forward, genou doux, stéréo lié. Mix = compression parallèle. Vu-mètre GR. |
| **Boost** | Boost (0 à 20 dB), voix Flat / Mid / Bright, ON/OFF | Placé avant le drive pour le pousser plus fort. |
| **Drive** | Drive (0 à 10), Blend (propre ↔ saturé), ON/OFF | Deux étages asymétriques, suréchantillonnage 4x. Le signal propre est recalé sur la latence pour que le Blend ne crée pas de filtrage en peigne. |
| **EQ** | Bass (90 Hz), Mid (+ Mid Freq 200 à 3000 Hz), Treble (2,5 kHz), Presence (5,5 kHz) | Après le drive. |
| **Cab / IR** | Load IR..., Built-in, Mix, Low Cut, High Cut, ON/OFF | Charge un `.wav` / `.aif` / `.flac` (mono ou stéréo, normalisé). Glisser-déposer un fichier sur le plugin marche aussi. Sans IR, un baffle 4x10 synthétique est utilisé. Le chemin de l'IR est sauvé avec le projet Reaper. |
| **I/O** | Input, Level, vu-mètre de sortie | |

Latence rapportée à l'hôte : environ 61 échantillons (filtres de suréchantillonnage). Reaper la compense automatiquement.

## Récupérer le VST3 Windows sans rien installer

Chaque push sur GitHub lance le workflow **Build** (onglet *Actions*). À la fin, télécharge l'artefact **UndertowBass-VST3-Windows**, dézippe-le et copie le dossier `Undertow Bass.vst3` dans :

```
C:\Program Files\Common Files\VST3\
```

Puis dans Reaper : *Options → Preferences → Plug-ins → VST → Re-scan*. Le plugin apparaît comme **VST3: Undertow Bass (Undertow Audio)**.

## Compiler soi-même sous Windows

Prérequis :
- [Visual Studio](https://visualstudio.microsoft.com/fr/vs/community/) 2022 ou plus récent (Community suffit) avec la charge de travail **Développement Desktop en C++**
- [CMake](https://cmake.org/download/) 3.22 ou plus récent
- Git

Dans un terminal (« Developer PowerShell for VS ») :

```powershell
git clone https://github.com/nbecavin/nico-bass-plugin.git
cd nico-bass-plugin
cmake -B build -A x64
cmake --build build --config Release
```

JUCE 8.0.10 est téléchargé automatiquement à la configuration. Pour utiliser une copie locale : `-DJUCE_DIR=C:\chemin\vers\JUCE`.

Le résultat est dans `build\UndertowBass_artefacts\Release\VST3\Undertow Bass.vst3`. Copie-le dans `C:\Program Files\Common Files\VST3\` (droits administrateur), puis re-scan dans Reaper.

Une version **Standalone** (`.exe`) est aussi produite, pratique pour tester sans DAW.

## Point de départ conseillé

Le preset par défaut est déjà un son « DI saturé » : compresseur à -22 dB / 4:1, Drive 5, Blend 70 %, un peu de Bass, Treble et Presence, baffle intégré. Pour un son plus agressif : active le Boost en voix Mid et monte le Drive vers 7. Pour garder plus de fondamentale : baisse le Blend vers 40 à 50 %.

## Structure du code

```
Source/
  PluginProcessor.*     paramètres, chaîne audio, sauvegarde d'état
  PluginEditor.*        interface (knobs, vu-mètres, chargement d'IR)
  DSP/BassCompressor.h  compresseur
  DSP/DriveStage.h      saturation suréchantillonnée + blend
  DSP/EqStages.h        boost et EQ
  DSP/CabStage.h        convolution d'IR et baffle intégré
```

Construit avec [JUCE](https://juce.com) (licence AGPLv3 / commerciale : voir les conditions de JUCE avant toute distribution).
