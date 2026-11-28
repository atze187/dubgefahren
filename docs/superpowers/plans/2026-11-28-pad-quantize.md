# Pad-Quantisierung Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Pad-Drücke (MIDI) starten erst an der nächsten Rasterstelle (1/4, 1/2 oder 1 Takt); Note-On und Note-Off werden um dieselbe Verzögerung verschoben.

**Architecture:** Zwei kleine, JUCE-freie Bausteine in `engine/` (Rasterberechnung, Verzögerungs-Warteschlange) plus Integration in `DubgefahrenProcessor::processBlock`. Die Engine bleibt unverändert. Neuer APVTS-Choice-Parameter und ein Bedienelement im Performance-Bereich.

**Tech Stack:** C++20, JUCE, Catch2, CMake (`.\build.ps1 build|test|validate`).

**Spec:** `docs/superpowers/specs/2026-11-28-pad-quantize-design.md`

## Global Constraints

- Auswahl: `Off / 1/4 / 1/2 / 1 Bar`, Standard `Off`; Bruchteile eines Taktes mit der Host-Taktart (4/4: 1/4 = ein Schlag).
- Kein Heap-Zugriff im Audio-Thread; Warteschlange fest 64 Einträge.
- Sofort spielen (Verzögerung 0), wenn Quantisierung Off, Transport steht, oder PPQ/BPM fehlt oder ≤ 0.
- Liegt der Druck auf dem Raster (Toleranz 1e-6 PPQ), Verzögerung 0.
- Note-Off nutzt die beim Note-On gemerkte Verzögerung, auch wenn der Parameter inzwischen geändert wurde.
- Ein Note-Off geht nie verloren: ist die Warteschlange voll, wird er sofort ausgegeben; ein Note-On bei voller Warteschlange spielt sofort (und sein Note-Off dann ebenfalls).
- UI-Vorhören (`previewPress`/`previewRelease`) bleibt unquantisiert.
- Code-Kommentare und Tests im Stil des Projekts (Kommentare deutsch, Testnamen englisch). Branch `feature/pad-quantize`; Commit-Nachrichten enden mit der Co-Authored-By-Zeile.

## Review Focus

- Parameter wird gewechselt, während ein Pad gehalten wird → Note-Off nutzt die alte Verzögerung (Task 4).
- Druck exakt auf dem Raster und knapp davor (Rundung) → keine ganze Rasterlänge Verzögerung (Task 1).
- Taktarten 3/4 und 6/8 → Taktlänge und Bruchteile stimmen (Task 1).
- Warteschlange voll → Note-Off geht nie verloren (Task 2, Task 4).
- Panic und `prepareToPlay` leeren die Warteschlange, kein späterer Geisterton (Task 4).

---

### Task 1: Rasterberechnung

**Files:**
- Create: `engine/PadQuantize.h`, `engine/PadQuantize.cpp`, `tests/test_PadQuantize.cpp`
- Modify: `engine/CMakeLists.txt` (Dateien in `dg_engine`), `tests/CMakeLists.txt` (`test_PadQuantize.cpp` in `DubgefahrenTests`)

**Interfaces:**
- Produces:
  - `enum class PadQuantize { Off, Quarter, Half, Bar };`
  - `struct QuantizeContext { double ppq = 0.0; double barStartPpq = 0.0; double bpm = 0.0; double sampleRate = 0.0; int sigNum = 4; int sigDen = 4; };`
  - `int quantizeDelaySamples(PadQuantize q, const QuantizeContext& c);` (Namespace `dg`)

- [ ] **Step 1:** Branch `feature/pad-quantize` von `main` anlegen (`git switch -c feature/pad-quantize`).
- [ ] **Step 2: Failing tests** in `tests/test_PadQuantize.cpp` (Catch2, 48000 Hz, 120 BPM ⇒ 1 Schlag = 24000 Samples; 4/4 sofern nicht anders):
  - `Off` bei ppq 0.5 → 0.
  - `Quarter`, ppq 0.5 → 12000. `Half`, ppq 0.5 → 36000 (nächstes Raster bei 2 Schlägen). `Bar`, ppq 0.5 → 84000.
  - ppq exakt 1.0 (`Quarter`) → 0; ppq `1.0 - 1e-9` → 0; ppq 0.0 → 0.
  - 3/4 (`sigNum 3, sigDen 4`), `Quarter` (Raster 0.75 Schläge), ppq 0.1 → 15600; 6/8 hat dieselbe Taktlänge (3 Schläge): `Bar`, ppq 1.0 → 48000 in beiden.
  - `barStartPpq = 4.0`, `Bar`, ppq 5.0 → 72000 (Raster relativ zum Taktanfang).
  - bpm ≤ 0 oder sampleRate ≤ 0 → 0.
- [ ] **Step 3:** Run `.\build.ps1 test` → neue Tests schlagen fehl/kompilieren nicht.
- [ ] **Step 4: Implement** `quantizeDelaySamples`: Taktlänge in Schlägen = `sigNum * 4.0 / sigDen`; Raster = Taktlänge × (0.25 / 0.5 / 1); `rel = ppq - barStartPpq`; nächster Rasterpunkt `ceil(rel / grid - 1e-6) * grid`; Verzögerung = `(next - rel) * 60 / bpm * sampleRate`, auf ≥ 0 begrenzt und gerundet (`std::lround`). Ungültige Eingaben (Off, bpm/sampleRate ≤ 0, sigNum/sigDen ≤ 0) → 0.
- [ ] **Step 5:** `.\build.ps1 test` → PASS.
- [ ] **Step 6: Commit** `feat: add quantize delay computation`.

### Task 2: Verzögerungs-Warteschlange

**Files:**
- Create: `engine/DelayedEventQueue.h` (header-only), `tests/test_DelayedEventQueue.cpp`
- Modify: `engine/CMakeLists.txt` (Header listen), `tests/CMakeLists.txt`

**Interfaces:**
- Consumes: `EngineEvent` aus `engine/Engine.h`.
- Produces: `class DelayedEventQueue` (Namespace `dg`):
  - `static constexpr int kCapacity = 64;`
  - `bool push(std::int64_t dueSample, const EngineEvent& ev);` (false, wenn voll; Einfügen stabil nach `dueSample`, bei Gleichstand hinter bestehenden)
  - `template <class F> void popDue(std::int64_t blockStart, int numSamples, F&& out);` ruft in Reihenfolge `out(EngineEvent)` für alle Einträge mit `dueSample < blockStart + numSamples`; `sampleOffset` des Events ist dann `max(0, dueSample - blockStart)`; entfernt sie.
  - `void clear(); int size() const;`

- [ ] **Step 1: Failing tests** (Fixed-Array, kein Heap):
  - Ein Event mit `due = 700` kommt bei `popDue(0, 512, …)` nicht, bei `popDue(512, 512, …)` mit `sampleOffset == 188`.
  - Reihenfolge: Pushes mit due 900, 100, 900(b) → Ausgabe 100, 900, 900(b).
  - `push` liefert nach 64 Einträgen `false`; `size() == 64`.
  - `clear()` leert; ein Event mit `due` in der Vergangenheit bekommt `sampleOffset 0`.
- [ ] **Step 2:** `.\build.ps1 test` → FAIL. **Step 3:** Implementieren (sortiertes Array, Einfügen per Verschieben). **Step 4:** → PASS.
- [ ] **Step 5: Commit** `feat: add delayed event queue`.

### Task 3: Parameter `padQuant`

**Files:**
- Modify: `plugin/ParameterLayout.h` (`pid::padQuantize = "padQuant"`, `constexpr int kPadQuantizeParameterVersion = 6;`, `ParamCache::padQuantize() const` → `PadQuantize`, Zeiger `padQuantize_`), `plugin/ParameterLayout.cpp` (Choice `"Pad Quantize"`: `{ "Off", "1/4", "1/2", "1 Bar" }`, Default 0, Versionshinweis 6; Zeiger im Konstruktor; Lesen per `loadIndex(padQuantize_, 3)`), `tests/plugin/test_PluginProcessor.cpp`
- Includes `engine/PadQuantize.h` in `ParameterLayout.h`.

**Interfaces:**
- Consumes: `PadQuantize` (Task 1).
- Produces: `PadQuantize ParamCache::padQuantize() const;` und Parameter-ID `pid::padQuantize`.

- [ ] **Step 1:** Test `the plugin exposes 491 uniquely named parameters` anpassen: Titel, `16 * 29 + 27`, `ids.size() == 491`, dazu `p.state().getParameter(pid::padQuantize)` vorhanden mit Default-Index 0 und vier Choices.
- [ ] **Step 2:** `.\build.ps1 test` → FAIL. **Step 3:** Parameter wie oben anlegen, Cache-Getter liefert `PadQuantize`. **Step 4:** → PASS.
- [ ] **Step 5: Commit** `feat: add pad quantize parameter`.

### Task 4: Integration im Processor

**Files:**
- Modify: `plugin/PluginProcessor.h`, `plugin/PluginProcessor.cpp` (`processBlock`, `prepareToPlay`, `releaseResources`), `tests/plugin/test_PluginProcessor.cpp`

**Interfaces:**
- Consumes: `DelayedEventQueue` (Task 2), `quantizeDelaySamples`/`QuantizeContext` (Task 1), `ParamCache::padQuantize()` (Task 3).
- Neue Member: `DelayedEventQueue delayed_; std::int64_t sampleClock_ = 0; std::array<std::int32_t, 128> pressDelay_ {};` (Verzögerung je MIDI-Note in Samples).

- [ ] **Step 1: Failing tests** mit einem Test-`juce::AudioPlayHead` (Position: `isPlaying`, `ppqPosition`, `bpm` 120, `timeSignature` 4/4, `ppqPositionOfLastBarStart` 0; rückt pro Block um `512 / 48000 * 2` Schläge vor), `p.setPlayHead(&head)`, Prepare mit 48 kHz/512, Parameter per `setParam` (Index 1 = `1/4`):
  - `pad press is delayed to the next grid`: Start bei ppq 0.5, Note-On 36 in Block 0 (Offset 0) → fällig bei Sample 12000, d. h. Block 23. `activeMask() == 0` nach Block 22, `== 1` nach Block 23.
  - `note off keeps the press delay`: Note-On Block 0, Note-Off Block 2 (Offset 0), Quantisierung nach Block 1 auf Off gestellt → Stimme (Classic, Release 0,4 s) ist nach 50 Blöcken noch aktiv (ohne Verschiebung wäre sie nach ca. Block 40 aus) und nach 70 Blöcken aus.
  - Sofort-Fälle (`activeMask() == 1` nach Block 0): Quantisierung Off; `isPlaying == false`; ohne Playhead; auf dem Raster (ppq 1.0).
  - `panic clears pending presses`: Note-On, Panic-Parameter anheben, dann bis nach der Fälligkeit rendern → `activeMask() == 0`.
  - Ein Test, der 70 Note-Ons (verschiedene Noten/Drücke vor dem Raster) und passende Note-Offs sendet → am Ende nach genug Blöcken `activeMask() == 0` (kein hängendes Pad durch volle Warteschlange).
- [ ] **Step 2:** `.\build.ps1 test` → FAIL.
- [ ] **Step 3: Implement** in `processBlock`:
  - Vor der MIDI-Schleife: Position lesen (`getPosition()`: `getIsPlaying`, `getPpqPosition`, `getBpm`, `getTimeSignature`, `getPpqPositionOfLastBarStart`); Kontext `ctx` füllen, Verzögerung nur berechnen, wenn `isPlaying` und PPQ und BPM vorhanden sind.
  - Note-On: `delay = quantizeDelaySamples(q, ctx mit ppq + offset/sr*bpm/60)`; `pressDelay_[note] = delay`; bei `delay > 0` per `delayed_.push(sampleClock_ + offset + delay, event)`, bei voller Queue oder `delay == 0` sofort in `events_` (und `pressDelay_[note] = 0`).
  - Note-Off: `delay = pressDelay_[note]` (danach auf 0); bei `delay > 0` pushen, schlägt Push fehl oder ist `delay == 0` → sofort.
  - Nach der MIDI-Schleife: `delayed_.popDue(sampleClock_, numSamples, …)` in `events_` einfügen; danach `events_` stabil nach `sampleOffset` sortieren (Insertion Sort, kein Heap), weil die Engine sortierte Events verlangt. `sampleClock_ += numSamples`.
  - Panic (steigende Flanke), `prepareToPlay` und `releaseResources`: `delayed_.clear()`, `pressDelay_.fill(0)`; `prepareToPlay` setzt zusätzlich `sampleClock_ = 0`.
  - Transport-Stopp lässt wartende Events unangetastet (Entscheidung, höchstens ein Takt Wartezeit).
- [ ] **Step 4:** `.\build.ps1 test` → PASS (alle Tests).
- [ ] **Step 5: Commit** `feat: quantize pad presses to the host grid`.

### Task 5: Bedienelement

**Files:**
- Modify: `plugin/ui/PerformancePanel.h`, `plugin/ui/PerformancePanel.cpp`, `tests/plugin/test_Editor.cpp` und/oder `tests/plugin/test_Controls.cpp` (wo die Panel-Layouttests liegen)

**Interfaces:**
- Consumes: `pid::padQuantize` (Task 3).

- [ ] **Step 1: Failing test:** Das Panel enthält ein weiteres Bedienelement; im Edit-Layout (Breite ≥ 900) und im Compact-Layout liegen alle `controlBounds()` innerhalb des Panels und überlappen sich nicht; die Auswahl ist mit dem Parameter verbunden (Wert ändern → Parameter ändert sich).
- [ ] **Step 2:** FAIL. **Step 3:** `Choice quantize_ { u8("Pad Quantize") };` anhängen, mit `attach(s, pid::padQuantize)`, in Edit neben Latch on Stop, in Compact so anordnen (z. B. dritte Zeile oder vier Spalten), dass die Höhen/Panels des Editors weiter passen (`PluginEditor`-Layout prüfen).
- [ ] **Step 4:** `.\build.ps1 test` → PASS.
- [ ] **Step 5: Commit** `feat: add pad quantize control`.

### Task 6: Abschluss

- [ ] **Step 1:** `.\build.ps1 all` und `.\build.ps1 validate` (Steinberg-Validator + pluginval) grün.
- [ ] **Step 2:** VST3-Ordner als `dubgefahren.vst3.feature-pad-quantize.zip` in `C:\Users\atzet\OneDrive\Dokumente\musik\dubgefahren` ablegen (Nutzer-Test in Ableton: Pad vor dem Raster drücken und halten).
- [ ] **Step 3:** Wiki-Seite zu den Performance-Reglern um „Pad Quantize“ ergänzen; PR (Beschreibung auf Englisch, inkl. zurückgestellter Punkte: UI-Vorhören unquantisiert, wartende Events bei Transport-Stopp unverändert) erst nach Rückmeldung des Nutzers.

## Self-Review

- Spec: Parameter/UI (Task 3, 5), Berechnung (1), Warteschlange (2), Gemerkte Verzögerung/Sofort-Fälle/Panic/Voll (4), Preview unverändert (4: nicht angefasst), Tests/Wiki (6). Alle Punkte abgedeckt.
- Typen: `PadQuantize`, `QuantizeContext`, `quantizeDelaySamples`, `DelayedEventQueue::{push,popDue,clear,size}`, `pid::padQuantize`, `ParamCache::padQuantize()` durchgängig gleich benannt.
