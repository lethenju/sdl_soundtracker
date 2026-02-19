# Document de Conception — Soundtracker

> **Version :** 1.0
> **Langage :** C++20
> **Build system :** CMake 3.20+
> **Dépendance principale :** SDL2

---

## Table des matières

1. [Généralités](#1-généralités)
2. [Fonctions prises en charge](#2-fonctions-prises-en-charge)
3. [Use Cases](#3-use-cases)
   - 3.1 [Use Cases nominaux](#31-use-cases-nominaux)
   - 3.2 [Use Cases d'erreur](#32-use-cases-derreur)
4. [Architecture](#4-architecture)
   - 4.1 [Diagramme de classes](#41-diagramme-de-classes)
   - 4.2 [Description des classes](#42-description-des-classes)
5. [Évolutions futures et pistes de refactoring](#5-évolutions-futures-et-pistes-de-refactoring)

---

## 1. Généralités

### Présentation

**Soundtracker** est un tracker musical style *ProTracker* (Amiga, années 90) implémenté en C++20 avec SDL2. Il permet de composer de la musique par séquençage de patterns, chaque pattern contenant une grille 64 lignes × 4 canaux de cellules musicales (note, instrument, volume, effet).

### Contexte historique

ProTracker (1990) est un logiciel emblématique de l'Amiga qui a defini le format `.MOD`. La philosophie tracker repose sur :

- Des **patterns** : blocs de données musicales de 64 lignes
- Une **liste d'ordre** (*song order*) qui séquence les patterns
- Des **instruments** définis par une forme d'onde et une enveloppe ADSR
- Des **effets** (portamento, vibrato, arpège, …) codés sur 3 chiffres hexadécimaux par cellule

### Périmètre du projet

Le projet est organisé en deux cibles CMake :

| Cible | Type | Rôle |
|---|---|---|
| `engine` | Bibliothèque statique | Couche plateforme SDL2 (fenêtre, rendu, audio, input) |
| `tracker` | Exécutable | Application tracker (UI + logique musicale) |
| `tracker_tests` | Exécutable | Suite de tests CppUnit |

### Modèle de threading

L'application s'articule sur **deux threads** :

- **Thread UI** : boucle principale à ~60 FPS — gestion input, mise à jour des éditeurs, rendu
- **Thread audio SDL** : callback à 44 100 Hz — séquençage et synthèse temps-réel

La synchronisation utilise `SDL_LockAudioDevice` / `SDL_UnlockAudioDevice`, exposés via `TrackerAudio::lock()` / `unlock()`, que le thread UI appelle avant toute mutation des données `Song`.

---

## 2. Fonctions prises en charge

### Composition

- Édition du pattern actif via la **vue Pattern Editor** (F1), affichant une grille 64×4 ProTracker-style
- Saisie de notes par mapping clavier piano (rangées Q–U et Z–M), avec octave configurable (0–7)
- Déplacement du curseur sur toutes les sous-colonnes d'une cellule : note, instrument, volume, effet
- Mode édition activable par `Espace` — le curseur avance automatiquement après chaque note saisie
- Pas d'avancement configurable (*edit step*)

### Instruments

- Édition des instruments via la **vue Instrument Editor** (F2)
- 31 instruments disponibles (convention ProTracker 1-indexé)
- Chaque instrument expose 7 paramètres éditables : forme d'onde, attack, decay, sustain, release, volume, fine tune
- 5 formes d'onde disponibles : Sine, Square, Sawtooth, Triangle, Noise (LFSR)
- Prévisualisation en temps-réel de la forme d'onde et de l'enveloppe ADSR (rendu vectoriel)
- Canal de preview dédié : joue la note sous le curseur lors de la saisie sans interférer avec la lecture

### Song / Arrangement

- Édition de la liste d'ordre via la **vue Song Editor** (F3)
- Jusqu'à 128 patterns et 128 positions d'ordre
- Configuration du tempo global : speed (ticks/ligne, paramètre Fxx<0x20) et BPM (paramètre Fxx≥0x20)

### Transport

- Lecture depuis la position curseur : `RCtrl` ou `F5`
- Lecture depuis le début : `F6`
- Arrêt : `F8` ou `RCtrl` (toggle)
- Indication visuelle de la ligne en cours de lecture (surlignage dans le Pattern Editor)

### Effets ProTracker supportés

| Code | Nom | Description |
|---|---|---|
| `0xy` | Arpeggio | Cycle entre la note, note+x, note+y (en demi-tons) |
| `1xx` | Slide Up | Glissement de hauteur vers le haut |
| `2xx` | Slide Down | Glissement de hauteur vers le bas |
| `3xx` | Tone Portamento | Glissement vers la note cible |
| `4xy` | Vibrato | Vibrato : vitesse x, profondeur y |
| `Cxx` | Set Volume | Fixe le volume du canal (0–64) |
| `Fxx` | Set Speed/BPM | Si xx<0x20 : speed, sinon : BPM |

### Moteur audio

- Synthèse additive procédurale — aucun fichier audio requis
- Fréquence d'échantillonnage : 44 100 Hz, float32 mono
- Timing ProTracker (CIA timer) : `samplesPerTick = 44100 × 2.5 / BPM`
- Enveloppe ADSR traitée sample par sample

---

## 3. Use Cases

### 3.1 Use Cases nominaux

---

#### UC-01 : Démarrage de l'application

```plantuml
@startuml UC01_Startup
title UC-01 : Démarrage de l'application

actor Utilisateur
participant "main()" as Main
participant TrackerApp
participant Engine
participant Renderer
participant TrackerAudio
participant "PatternEditor\nInstrumentEditor\nSongEditor" as Editors

Utilisateur -> Main : lance l'exécutable
Main -> TrackerApp : init()

TrackerApp -> Engine : init("ProTracker", 960, 640)
Engine -> Engine : SDL_Init(VIDEO|AUDIO)
Engine -> Engine : SDL_CreateWindow()
Engine -> Engine : SDL_CreateRenderer()
Engine --> TrackerApp : true

TrackerApp -> Renderer : init(sdlRenderer)

TrackerApp -> TrackerAudio : init()
TrackerAudio -> TrackerAudio : SDL_OpenAudioDevice(44100Hz, float32)
TrackerAudio --> TrackerApp : true

TrackerApp -> TrackerApp : createDefaultSong()\n[5 instruments par défaut]

TrackerApp -> TrackerAudio : setSong(&m_song)
TrackerApp -> Editors : init(&m_song, &m_audio)

TrackerApp --> Main : true
Main -> TrackerApp : run()
TrackerApp -> TrackerApp : boucle principale ~60 FPS
@enduml
```

---

#### UC-02 : Saisie d'une note dans le Pattern Editor

```plantuml
@startuml UC02_NoteEntry
title UC-02 : Saisie d'une note (mode édition actif)

actor Utilisateur
participant Input
participant PatternEditor
participant TrackerAudio

Utilisateur -> Input : pression touche (ex. "A" → C-4)
Input -> Input : isKeyPressed(SDL_SCANCODE_A)

PatternEditor -> Input : handleInput(input)
PatternEditor -> PatternEditor : scancodeToNote(key, m_octave)\n→ Note{C, 4}

note over PatternEditor : Écrit Note + instrument courant\ndans la cellule [m_cursorRow][m_cursorChan]

PatternEditor -> PatternEditor : cell.note = Note{C,4}\ncell.instrument = m_currentInst

PatternEditor -> TrackerAudio : lock()
PatternEditor -> TrackerAudio : previewNote(note, instrumentIndex)
note over TrackerAudio : triggerNote() sur m_previewChannel\n→ synthèse immédiate

PatternEditor -> TrackerAudio : unlock()
PatternEditor -> PatternEditor : m_cursorRow += m_editStep

PatternEditor --> TrackerApp : modified = true
@enduml
```

---

#### UC-03 : Lecture du morceau depuis la position curseur

```plantuml
@startuml UC03_Play
title UC-03 : Lancement de la lecture (RCtrl / F5)

actor Utilisateur
participant Input
participant TrackerApp
participant TrackerAudio
participant Sequencer
participant ChannelState

Utilisateur -> Input : RCtrl pressé
TrackerApp -> TrackerApp : update(dt)
TrackerApp -> TrackerAudio : isPlaying() → false

TrackerApp -> TrackerAudio : lock()
TrackerApp -> TrackerAudio : setSong(&m_song)
TrackerApp -> TrackerAudio : unlock()

TrackerApp -> TrackerAudio : setPosition(orderPos, cursorRow)
note over TrackerAudio : m_sequencer.orderPos = orderPos\nm_sequencer.row = cursorRow

TrackerApp -> TrackerAudio : play()
note over TrackerAudio : m_sequencer.playing = true\nSDL_PauseAudioDevice(0)

loop Chaque buffer audio (~512 frames)
    TrackerAudio -> TrackerAudio : audioCallback() [thread audio]
    TrackerAudio -> TrackerAudio : renderAudio(output, frames)
    loop Chaque sample
        TrackerAudio -> Sequencer : advanceSample()
        alt nouveau tick
            Sequencer -> Sequencer : advanceTick()
            alt nouveau row
                TrackerAudio -> TrackerAudio : processRow()
                loop 4 canaux
                    TrackerAudio -> ChannelState : triggerNote(freq, instrument)
                    note over ChannelState : reset phase\ncopie enveloppe\nenvStage = Attack
                end
            end
            loop 4 canaux actifs
                TrackerAudio -> ChannelState : processEffect(fx, tick)
            end
        end
        TrackerAudio -> ChannelState : generateSample() × 4
        note over TrackerAudio : sum + clamp → output[i]
    end
end
@enduml
```

---

#### UC-04 : Édition d'un instrument

```plantuml
@startuml UC04_InstrumentEdit
title UC-04 : Modification d'un paramètre d'instrument (F2)

actor Utilisateur
participant Input
participant TrackerApp
participant InstrumentEditor
participant TrackerAudio

Utilisateur -> Input : F2 pressé
TrackerApp -> TrackerApp : m_currentView = Instrument

Utilisateur -> Input : flèches haut/bas (sélection paramètre)
InstrumentEditor -> InstrumentEditor : m_selectedParam ±= 1

Utilisateur -> Input : flèches gauche/droite (modif valeur)
InstrumentEditor -> InstrumentEditor : modifie instrument[m_currentInst]\n(attack, decay, sustain, release,\n volume, waveform ou fineTune)

InstrumentEditor -> TrackerAudio : lock()
note over InstrumentEditor : Données Song protégées\npendant la modification
InstrumentEditor -> TrackerAudio : unlock()

InstrumentEditor --> TrackerApp : modified = true

note over InstrumentEditor : drawEnvelopeGraph() et\ndrawWaveformPreview()\nmis à jour au prochain render()
@enduml
```

---

#### UC-05 : Édition de l'ordre de la song

```plantuml
@startuml UC05_SongOrder
title UC-05 : Modification de l'ordre du morceau (F3)

actor Utilisateur
participant Input
participant TrackerApp
participant SongEditor

Utilisateur -> Input : F3 pressé
TrackerApp -> TrackerApp : m_currentView = Song

Utilisateur -> Input : flèches haut/bas
SongEditor -> SongEditor : m_cursorPos ±= 1\nclamp([0, orderLength-1])

Utilisateur -> Input : '+' / '-' (change le pattern à la position)
SongEditor -> SongEditor : m_song->order[m_cursorPos] ±= 1\nclamp([0, patternCount-1])

Utilisateur -> Input : Ins (insère une position)
SongEditor -> SongEditor : décale order[cursor..end] vers la droite\nm_song->orderLength++

Utilisateur -> Input : Del (supprime la position courante)
SongEditor -> SongEditor : décale order[cursor..end] vers la gauche\nm_song->orderLength--

SongEditor --> TrackerApp : modified = true
@enduml
```

---

### 3.2 Use Cases d'erreur

---

#### UC-ERR-01 : Échec d'initialisation SDL (Engine)

```plantuml
@startuml UCErr01_EngineInit
title UC-ERR-01 : Échec init Engine (SDL non disponible)

actor Utilisateur
participant "main()" as Main
participant TrackerApp
participant Engine

Utilisateur -> Main : lance l'exécutable
Main -> TrackerApp : init()
TrackerApp -> Engine : init("ProTracker", 960, 640)
Engine -> Engine : SDL_Init() → échec
Engine --> TrackerApp : false

TrackerApp --> Main : false
Main -> Main : fprintf(stderr, "Engine init failed")\nreturn 1

note over Utilisateur : L'application se ferme\nimmédiatement avec code d'erreur 1.\nAucune fenêtre n'est créée.
@enduml
```

---

#### UC-ERR-02 : Échec d'initialisation audio

```plantuml
@startuml UCErr02_AudioInit
title UC-ERR-02 : Échec ouverture du périphérique audio

actor Utilisateur
participant "main()" as Main
participant TrackerApp
participant Engine
participant TrackerAudio

Main -> TrackerApp : init()
TrackerApp -> Engine : init() → true
TrackerApp -> TrackerAudio : init()
TrackerAudio -> TrackerAudio : SDL_OpenAudioDevice() → 0 (erreur)
TrackerAudio --> TrackerApp : false

TrackerApp --> Main : false
Main -> Main : fprintf(stderr, "Audio init failed")\nreturn 1

note over Utilisateur : La fenêtre SDL n'est jamais affichée.\nL'engine est arrêté proprement via shutdown().
@enduml
```

---

#### UC-ERR-03 : Saisie d'une touche sans mapping note

```plantuml
@startuml UCErr03_NoNote
title UC-ERR-03 : Touche pressée sans correspondance musicale (mode édition)

actor Utilisateur
participant Input
participant PatternEditor

note over Utilisateur : Mode édition actif (Espace)\nL'utilisateur presse une touche\nnon mappée (ex. F4, Tab, Ctrl…)

Utilisateur -> Input : touche non-note pressée
PatternEditor -> PatternEditor : scancodeToNote(key, octave)\n→ Note{Empty, 4}

PatternEditor -> PatternEditor : note.isNote() → false\n→ pas d'écriture en cellule\npas de preview audio\npas d'avancement du curseur

note over PatternEditor : Comportement silencieux.\nLa touche est ignorée pour la saisie\nmais peut déclencher une autre\naction (ex. Tab = navigation canal).
@enduml
```

---

#### UC-ERR-04 : Modification de la song pendant la lecture (race condition évitée)

```plantuml
@startuml UCErr04_ThreadSafety
title UC-ERR-04 : Protection contre les data races UI ↔ Audio

participant "Thread UI\n(PatternEditor)" as UI
participant TrackerAudio
participant "Thread Audio\n(SDL callback)" as Audio

note over Audio : En cours de lecture —\nlit Song en continu

UI -> TrackerAudio : lock()\nnote: SDL_LockAudioDevice()
note over Audio : Le callback audio est suspendu\njusqu'à unlock()

UI -> UI : modifie m_song\n(note, instrument, effet…)
UI -> TrackerAudio : unlock()
note: SDL_UnlockAudioDevice()

note over Audio : Reprend la lecture\navec les données mises à jour

note over UI,Audio : Sans lock/unlock, le thread audio pourrait\nlire une cellule partiellement écrite\n→ crackle, crash ou son parasite.
@enduml
```

---

#### UC-ERR-05 : Fin de song — retour au début (wrap automatique)

```plantuml
@startuml UCErr05_SongWrap
title UC-ERR-05 : Fin de la liste d'ordre → bouclage automatique

participant Sequencer
participant TrackerAudio

note over Sequencer : orderPos = orderLength - 1\nrow = 63 (dernière ligne\ndu dernier pattern)

Sequencer -> Sequencer : advanceTick()\n→ row++  (row = 64)

Sequencer -> Sequencer : row >= Pattern::kRows (64)\n→ row = 0\n→ orderPos++

Sequencer -> Sequencer : orderPos >= song->orderLength\n→ orderPos = 0

note over Sequencer : Le morceau recommence\ndepuis le début automatiquement.\nComportement identique à ProTracker.
@enduml
```

---

## 4. Architecture

### 4.1 Diagramme de classes

```plantuml
@startuml ClassDiagram
title Diagramme de classes — Soundtracker

skinparam classAttributeIconSize 0
skinparam classFontSize 12

' ─── Couche Engine ───────────────────────────────────────────────
package "engine (static lib)" {

    class Engine {
        - m_window : SDL_Window*
        - m_renderer : SDL_Renderer*
        - m_width : int
        - m_height : int
        + init(title, w, h) : bool
        + shutdown() : void
        + window() : SDL_Window*
        + renderer() : SDL_Renderer*
        + screenWidth() : int
        + screenHeight() : int
    }

    class Renderer {
        - m_renderer : SDL_Renderer*
        + init(sdlRenderer) : void
        + clear(c) : void
        + present() : void
        + drawRect(rect, c, filled) : void
        + drawLine(a, b, c) : void
        + drawCircle(center, r, c, filled) : void
        + drawPixel(x, y, c) : void
        + drawText(x, y, text, c, scale) : void
        + drawTextf(x, y, c, scale, fmt, ...) : void
        + sdlRenderer() : SDL_Renderer*
    }

    class Input {
        - m_currentKeys : const Uint8*
        - m_prevKeys[SDL_NUM_SCANCODES] : Uint8
        - m_quit : bool
        + beginFrame() : void
        + processEvent(e) : void
        + isKeyDown(key) : bool
        + isKeyPressed(key) : bool
        + isKeyReleased(key) : bool
        + quitRequested() : bool
    }

    class TrackerAudio {
        - m_channels[4] : ChannelState
        - m_previewChannel : ChannelState
        - m_sequencer : Sequencer
        - m_device : SDL_AudioDeviceID
        + init() : bool
        + shutdown() : void
        + setSong(song*) : void
        + play() : void
        + stop() : void
        + setPosition(orderPos, row) : void
        + previewNote(note, instIdx) : void
        + stopPreview() : void
        + lock() : void
        + unlock() : void
        + isPlaying() : bool
        + currentOrderPos() : int
        + currentRow() : int
        - renderAudio(output*, frames) : void
        - processRow() : void
        - audioCallback(userdata, stream, len) : void {static}
    }

    class "TrackerAudio::ChannelState" as ChannelState {
        + active : bool
        + frequency : float
        + phase : float
        + volume : float
        + waveform : Waveform
        + envStage : EnvStage
        + envLevel : float
        + envTime : float
        + envelope : Envelope
        + targetFreq : float
        + portaSpeed : float
        + vibratoPhase : float
        + baseFreq : float
        + arpParam : uint8_t
        + noiseLfsr : uint32_t
        + generateSample() : float
        + triggerNote(freq, inst) : void
        + releaseNote() : void
        + processEffect(fx, tick) : void
        - advanceEnvelope() : void
    }

    class "TrackerAudio::Sequencer" as Sequencer {
        + song : const Song*
        + playing : bool
        + orderPos : int
        + row : int
        + tick : int
        + speed : int
        + bpm : int
        + tickAccum : float
        + samplesPerTick() : float
        + advanceSample() : bool
        + advanceTick() : bool
    }

    class BitmapFont <<namespace>> {
        + glyphs[95] : Glyph {constexpr}
        + getGlyph(ch) : const Glyph& {constexpr}
    }

    TrackerAudio *-- ChannelState : owns [5]
    TrackerAudio *-- Sequencer : owns
    Renderer ..> BitmapFont : uses
}

' ─── Données musicales (Types.h) ────────────────────────────────
package "tracker::Types" {

    class Song {
        + patterns[128] : Pattern
        + order[128] : uint8_t
        + orderLength : int
        + patternCount : int
        + instruments[32] : Instrument
        + title[21] : char
        + speed : int
        + bpm : int
        + {static} kMaxPatterns = 128
        + {static} kMaxOrderLength = 128
    }

    class Pattern {
        + cells[64][4] : Cell
        + at(row, chan) : Cell&
        + {static} kRows = 64
        + {static} kChannels = 4
    }

    class Cell {
        + note : Note
        + instrument : uint8_t
        + volume : uint8_t
        + effect : Effect
    }

    class Note {
        + name : NoteName
        + octave : uint8_t
        + isEmpty() : bool
        + isNoteOff() : bool
        + isNote() : bool
        + toMidi() : int
    }

    class Effect {
        + type : EffectType
        + param : uint8_t
    }

    class Instrument {
        + waveform : Waveform
        + envelope : Envelope
        + volume : float
        + fineTune : int8_t
        + name[23] : char
        + {static} kMaxInstruments = 31
    }

    class Envelope {
        + attack : float
        + decay : float
        + sustain : float
        + release : float
    }

    enum Waveform {
        Sine
        Square
        Sawtooth
        Triangle
        Noise
    }

    enum NoteName {
        C .. B
        NoteOff
        Empty
    }

    enum EffectType {
        None / Arpeggio
        SlideUp
        SlideDown
        TonePorta
        Vibrato
        SetVolume
        SetSpeed
    }

    Song *-- "128" Pattern
    Song *-- "32" Instrument
    Pattern *-- "256" Cell
    Cell *-- Note
    Cell *-- Effect
    Instrument *-- Envelope
    Instrument --> Waveform
    Note --> NoteName
    Effect --> EffectType
}

' ─── Couche Application ─────────────────────────────────────────
package "tracker (executable)" {

    class TrackerApp {
        - m_engine : Engine
        - m_input : Input
        - m_renderer : Renderer
        - m_audio : TrackerAudio
        - m_song : Song
        - m_patternEditor : PatternEditor
        - m_instrumentEditor : InstrumentEditor
        - m_songEditor : SongEditor
        - m_currentView : TrackerView
        - {static} kScreenW = 960
        - {static} kScreenH = 640
        + init() : bool
        + run() : void
        + shutdown() : void
        - update(dt) : void
        - render() : void
        - drawTopBar() : void
        - drawStatusBar() : void
        - createDefaultSong() : void
    }

    class PatternEditor {
        - m_song : Song*
        - m_audio : TrackerAudio*
        - m_orderPos : int
        - m_cursorRow : int
        - m_cursorChan : int
        - m_cursorCol : int
        - m_octave : int
        - m_currentInst : int
        - m_editStep : int
        - m_editMode : bool
        - m_scrollY : int
        + init(song*, audio*) : void
        + handleInput(input) : bool
        + render(renderer, w, h, playRow) : void
        + cursorRow() : int
        + cursorChannel() : int
        + currentOrderPos() : int
        + currentOctave() : int
        + isEditMode() : bool
        - scancodeToNote(key, octave) : Note {static}
        - drawRowNumber(...) : void
        - drawCell(...) : void
    }

    class InstrumentEditor {
        - m_song : Song*
        - m_audio : TrackerAudio*
        - m_currentInst : int
        - m_selectedParam : int
        + init(song*, audio*) : void
        + handleInput(input) : bool
        + render(renderer, w, h) : void
        + currentInstrument() : int
        + setInstrument(index) : void
        - drawEnvelopeGraph(...) : void
        - drawWaveformPreview(...) : void
    }

    class SongEditor {
        - m_song : Song*
        - m_cursorPos : int
        - m_scrollY : int
        + init(song*) : void
        + handleInput(input) : bool
        + render(renderer, w, h) : void
        + cursorPos() : int
    }

    enum TrackerView {
        Pattern
        Instrument
        Song
    }

    TrackerApp *-- Engine
    TrackerApp *-- Input
    TrackerApp *-- Renderer
    TrackerApp *-- TrackerAudio
    TrackerApp *-- Song
    TrackerApp *-- PatternEditor
    TrackerApp *-- InstrumentEditor
    TrackerApp *-- SongEditor
    TrackerApp --> TrackerView

    PatternEditor --> Song
    PatternEditor --> TrackerAudio
    InstrumentEditor --> Song
    InstrumentEditor --> TrackerAudio
    SongEditor --> Song
}

' ─── Dépendances cross-package ───────────────────────────────────
Sequencer --> Song : reads (ptr)
ChannelState --> Instrument : reads (value copy)
ChannelState --> Waveform

@enduml
```

---

### 4.2 Description des classes

---

#### `Engine`

**Rôle :** Couche d'abstraction minimale au-dessus de SDL2. Crée et possède la fenêtre (`SDL_Window`) et le contexte de rendu matériel (`SDL_Renderer`). Gère le cycle de vie SDL (init / shutdown).

**Interfaces exposées :**

- `init(title, w, h) → bool` : initialise SDL avec les sous-systèmes VIDEO et AUDIO, crée la fenêtre et le renderer avec vsync
- `shutdown()` : détruit les ressources SDL
- `window()`, `renderer()` : accesseurs bruts pour les autres systèmes

**Dépendances :** SDL2 uniquement.

---

#### `Renderer`

**Rôle :** Surcouche de rendu 2D proposant des primitives de dessin (rectangles, lignes, cercles, pixels) et un rendu de texte via une police bitmap 8×8 constexpr (style Amiga Topaz). Pas de caméra — tout est en coordonnées écran absolues, cohérent avec une UI tracker.

**Interfaces exposées :**

- `drawRect`, `drawLine`, `drawCircle`, `drawPixel` : primitives SDL2 wrappées
- `drawText(x, y, text, color, scale)` : rendu caractère par caractère via `BitmapFont::getGlyph()`
- `drawTextf(...)` : variante printf-style avec buffer interne de 256 octets
- `clear()` / `present()` : gestion du double-buffering SDL

**Dépendances :** SDL2, `BitmapFont`, `Color`, `Rect`, `Vec2`.

---

#### `Input`

**Rôle :** Capture l'état clavier SDL2 frame par frame, en distinguant les états "maintenu", "pressé ce frame" et "relâché ce frame". Détecte aussi la fermeture de fenêtre.

**Interfaces exposées :**

- `beginFrame()` : snapshote l'état précédent de toutes les touches
- `processEvent(SDL_Event)` : traite les events SDL (QUIT, KEYDOWN, KEYUP)
- `isKeyDown`, `isKeyPressed`, `isKeyReleased` : requêtes d'état par scancode SDL
- `quitRequested()` : flag de fermeture

**Dépendances :** SDL2.

---

#### `BitmapFont` (namespace)

**Rôle :** Police bitmap 8×8 pixels, entièrement `constexpr` (stockée en `.rodata`). Couvre les 95 caractères ASCII imprimables (32–126), inspirée de la police Amiga Topaz. Chaque glyphe est un tableau de 8 octets (un bit = un pixel, MSB = pixel gauche).

**Interface principale :**

- `getGlyph(char) → const Glyph&` : retourne la référence `constexpr` au glyphe correspondant, avec fallback sur l'espace pour les caractères hors plage.

---

#### `TrackerAudio`

**Rôle :** Moteur audio temps-réel. Possède le périphérique SDL audio et pilote la chaîne **Séquenceur → ChannelState × 4 → Mixeur**. Tourne sur le thread audio SDL (callback à 44 100 Hz). Expose une API de transport au thread UI.

**Architecture interne :**

La classe contient deux structures imbriquées privées :

- **`Sequencer`** : horloge de timing ProTracker. Maintient `orderPos`, `row`, `tick`, BPM et speed. Calcule `samplesPerTick = 44100 × 2.5 / BPM` (formule CIA Amiga). `advanceSample()` accumule les échantillons et renvoie `true` à chaque nouveau tick ; `advanceTick()` avance la ligne et renvoie `true` à chaque nouvelle ligne.

- **`ChannelState`** : synthétiseur mono par canal. Génère des échantillons waveform (sine, square, saw, triangle, noise LFSR), applique l'enveloppe ADSR sample par sample, et traite les effets (portamento, vibrato, arpège) tick par tick.

**Interfaces exposées (thread UI) :**

- `play()`, `stop()`, `setPosition()` : transport
- `previewNote()`, `stopPreview()` : preview temps-réel pendant l'édition
- `lock()` / `unlock()` : **critique** — à appeler autour de toute mutation de `Song` depuis le thread UI
- `isPlaying()`, `currentRow()`, `currentOrderPos()` : état de lecture (lecture-seule, safe depuis UI)

**Dépendances :** SDL2, `tracker::Types`.

---

#### `Song` (struct de données)

**Rôle :** Structure de données racine du morceau. Type valeur (copiable, movable). Possédé par `TrackerApp` par valeur (`m_song`). Partagé en lecture avec `TrackerAudio` via un pointeur brut protégé par `SDL_LockAudioDevice`.

**Contenu :**

- `patterns[128]` : bank de 128 `Pattern` (dont seuls `patternCount` sont actifs)
- `order[128]` : liste d'ordre (indices vers `patterns`)
- `instruments[32]` : bank d'instruments (index 0 inutilisé, convention ProTracker 1-indexé)
- `title`, `speed`, `bpm` : métadonnées globales

---

#### `Pattern` / `Cell` / `Note` / `Effect` / `Envelope` / `Instrument`

**Rôle :** Types de données immuables (plain value types, `default`-copyable). Forment le modèle de données musical de ProTracker.

| Type | Rôle |
|---|---|
| `Pattern` | Grille 64×4 de `Cell` |
| `Cell` | Événement : note + instrument + volume + effet |
| `Note` | NoteName + octave, conversion MIDI (`toMidi()`) |
| `Effect` | Type d'effet + octet paramètre |
| `Instrument` | Forme d'onde + enveloppe ADSR + volume + fine tune + nom |
| `Envelope` | Paramètres ADSR en secondes / niveaux |

**Philosophie :** Tous les types sont des types valeur (`= default` pour copie/déplacement). Pas de polymorphisme, pas d'allocation dynamique. La table de fréquences `kNoteFrequencies[128]` est calculée une seule fois au démarrage (440 × 2^((midi−69)/12)).

---

#### `TrackerApp`

**Rôle :** Point d'entrée applicatif et orchestrateur général. Possède tous les systèmes par valeur (`Engine`, `Input`, `Renderer`, `TrackerAudio`, `Song`) et les trois vues éditeurs. Implémente la boucle principale (~60 FPS) avec delta-time cappé à 50 ms.

**Responsabilités :**

- Initialisation séquentielle des systèmes (avec early-exit si échec)
- Création d'une `Song` par défaut avec 5 instruments prédéfinis
- Dispatch input → éditeur actif (pattern du switch sur `m_currentView`)
- Transport global (F5/F6/F8/RCtrl) avec synchronisation audio
- Rendu de la top bar (titre + onglets + état transport) et de la status bar
- Bascule de vue (F1/F2/F3)
- Propagation des modifications vers l'audio (`setSong` sous lock si `isPlaying()`)

---

#### `PatternEditor`

**Rôle :** Vue principale de composition (F1). Affiche la grille pattern ProTracker-style. Gère le mapping clavier → note (deux rangées piano : Q–U pour l'octave courant+1, Z–M pour l'octave courant). Déclenche la preview audio immédiate à chaque note saisie.

**État interne :** Position curseur multidimensionnelle (row, channel, sub-colonne), octave de base, instrument courant, mode édition, scroll vertical, edit step.

---

#### `InstrumentEditor`

**Rôle :** Vue d'édition d'instruments (F2). Affiche et permet la modification des 7 paramètres d'un instrument sélectionné. Génère en temps-réel deux visualisations : le graphe de l'enveloppe ADSR (lignes SDL2) et l'aperçu d'une période de la forme d'onde (pixels SDL2).

---

#### `SongEditor`

**Rôle :** Vue d'édition de la liste d'ordre (F3). Permet de naviguer, modifier, insérer et supprimer des entrées dans `Song::order`. Affiche également les paramètres globaux (titre, speed, BPM) en mode lecture.

---

## 5. Évolutions futures et pistes de refactoring

### Fonctionnalités manquantes prioritaires

**Sauvegarde / chargement** — Le projet ne dispose d'aucune persistance. La song est perdue à la fermeture. Il faudrait implémenter un format de fichier (`.mod` natif ProTracker pour l'interopérabilité, ou un format JSON/binaire maison plus riche en fonctionnalités). C'est vraisemblablement le manque le plus bloquant pour un usage réel.

**Édition complète de la cellule** — La saisie de l'instrument, du volume et de l'effet via clavier (colonnes 1, 2, 3) n'est pas encore décrite dans le code exploré. Seule la note est confirmée. Compléter ces sous-colonnes est essentiel.

**Copier / coller et sélection** — Absent du code actuel. Indispensable pour une ergonomie de composition réelle (copier un pattern, dupliquer des lignes, etc.).

**Undo / Redo** — Aucun historique de commandes. Un pattern Command (GoF) permettrait de l'implémenter proprement.

---

### Problèmes d'architecture identifiés

#### 1. `Audio.cpp` — classe orpheline

`Audio` (avec ses méthodes `playJump()`, `playDoubleJump()`, `playCoin()`, etc.) est une relique d'un moteur de jeu vidéo. Elle n'est utilisée nulle part dans le tracker. Elle pollue le module `engine` et crée de la confusion. Elle devrait être supprimée ou déplacée dans un sous-dossier `legacy/`.

#### 2. `Sequencer` et `ChannelState` en structs privées de `TrackerAudio`

Ces deux structs ont une logique riche (timing, ADSR, effets) mais sont enfouies dans les `private` de `TrackerAudio`, ce qui rend les tests unitaires difficiles — le fichier `test_sequencer.cpp` réplique entièrement la formule de timing plutôt que tester la vraie implémentation. Un refactoring vers des classes indépendantes dans le namespace `tracker` (ou `engine`) améliorerait la testabilité et la lisibilité.

#### 3. `TrackerApp` fait trop de choses

`TrackerApp` est à la fois orchestrateur de systèmes, gestionnaire de transport, et responsable du rendu de l'UI chrome (top bar, status bar). Un refactoring en sous-classes (ex. `TransportController`, `UIChrome`) allégerait cette classe.

#### 4. Absence de pattern Command / Event Bus

Toute la communication entre éditeurs et moteur audio passe par des pointeurs bruts et des appels directs. L'introduction d'un bus d'événements ou d'un pattern Command découplerait les vues du moteur audio et faciliterait l'undo/redo.

#### 5. Résolution d'écran fixe

`kScreenW = 960`, `kScreenH = 640` sont des constantes statiques. Une UI responsive ou configurable rendrait le tracker utilisable sur des écrans haute résolution ou en plein-écran.

---

### Évolutions souhaitables à moyen terme

**Stéréo et panning** — ProTracker utilisait un panning hard-left/right par canal (LRRL). Implémenter un output stéréo avec panning configurable par canal enrichirait le rendu audio.

**Plus de canaux** — ProTracker 4 canaux est une contrainte historique. Un tracker moderne pourrait supporter 8, 16 ou N canaux configurable.

**Plus d'effets** — La liste actuelle est un sous-ensemble. Les effets manquants (ex. `Exx` volume slide, `9xx` sample offset, `Dxx` pattern break) sont attendus par les utilisateurs habitués au format MOD.

**Support du format MOD** — Exporter/importer le format Amiga `.MOD` permettrait l'interopérabilité avec l'écosystème tracker existant (OpenMPT, MilkyTracker, etc.).

**Interface MIDI** — Permettre la saisie de notes via un clavier MIDI externe (SDL_midi ou RtMidi) pour les musiciens équipés.

**Plugins / instruments sampleurs** — Étendre le système d'instruments pour supporter des échantillons WAV en plus de la synthèse procédurale, comme dans les trackers modernes (XM, IT).

---

*Document généré le 2026-02-19 par analyse statique du code source du projet Soundtracker.*
