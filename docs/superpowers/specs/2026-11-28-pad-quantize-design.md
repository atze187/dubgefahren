# Pad-Quantisierung – Design

Stand: 2026-11-28 · Größe: kleine Änderung (kurzes Design)

## Absicht
Gedrückte Pads starten nicht sofort, sondern an der nächsten Rasterstelle (1/4, 1/2 oder ganzer Takt). Ziel: live auf dem BU16 im Raster bleiben, auch wenn der Druck leicht neben dem Beat liegt.

## Verhalten (so vom Nutzer beschrieben)
- Ein Pad-Druck wird als Ganzes verschoben: Note-On kommt zur nächsten Rasterstelle, Note-Off um dieselbe Verzögerung später. Gespielte Länge = Haltedauer.
- Wird kurz vor dem Raster gedrückt und gehalten, startet der Sound am Raster und klingt so lange, wie gehalten wurde (Note-Off kann nach der Rasterstelle liegen).

## Ziele / Nicht-Ziele
- Ziel: sample-genaue Verschiebung, keine Latenz-Kompensation nötig, Engine unverändert.
- Nicht-Ziel: Quantisierung von UI-Mausklicks (Vorhören bleibt sofort), Quantisierung der Release-Zeit unabhängig vom Druck, Swing/Triolen-Raster.
- Anti-Ziel: stumme Pads, wenn der Host keine Taktposition liefert.

## Ansätze
- **A (gewählt): Verzögerungs-Warteschlange im Processor.** Verzögerung beim Note-On aus Taktposition und BPM berechnen, pro Note merken, beim Note-Off wiederverwenden; beide Events zeitversetzt sample-genau an die Engine geben.
- B: Scheduler in der Engine – mehr Umbau, schlechter testbar.
- C: Nur Note-On verschieben, Haltedauer separat messen – anfälliger bei Latch/Retrigger, kein Vorteil.

## Design (Annahmen vom Nutzer bestätigt)
- **Parameter:** APVTS-Choice `Pad-Quantisierung`: Aus / 1/4 / 1/2 / 1 Takt, Standard Aus. Bedienelement im Performance-Bereich. Bruchteile beziehen sich auf den Takt (Taktart des Hosts; bei 4/4 ist 1/4 ein Schlag).
- **TransportInfo** (oder separat im Processor) um Taktposition (PPQ) und Taktart erweitern, aus `getPosition()`.
- **Berechnung** pro Note-On im Block: `ppqEvent = ppqBlockStart + offset/sr * bpm/60`; `grid = taktlänge * bruchteil`; `ziel = ceil(ppqEvent/grid)*grid`; liegt `ppqEvent` genau auf dem Raster, Verzögerung 0. `delaySamples = (ziel - ppqEvent) * 60/bpm * sr`.
- **Pro Note gemerkt:** `pressDelay_[note]` beim Note-On; Note-Off nutzt genau diesen Wert, auch wenn der Parameter inzwischen geändert wurde.
- **Warteschlange:** feste Kapazität (kein Alloc im Audio-Thread), nach Zielzeit stabil sortiert (Einfüge-Reihenfolge bei Gleichstand). Pro Block werden fällige Events mit korrektem Sample-Offset zu den Engine-Events gemischt. Mehrere Drücke vor derselben Rasterstelle starten dort in gespielter Reihenfolge; Note-Off eines früheren Drucks liegt vor dem Note-On des nächsten.
- **Sofort spielen** (Verzögerung 0), wenn Quantisierung Aus, Transport steht oder keine Taktposition/BPM vorhanden ist.
- **Unverändert:** UI-Preview (`previewPress`/`previewRelease`), MIDI-Learn, Panic (Panic leert zusätzlich die Warteschlange).
- **Transport-Sprünge/Loop:** bereits eingereihte Events behalten ihre berechnete Sample-Zeit; kein Neuberechnen.
- **Transport-Stopp:** wartende Note-Ons verfallen (sonst starten oder latchen sie nach dem Stopp); wartende Note-Offs bleiben. (Änderung nach dem Review; ursprünglich blieben alle Events bestehen.)
- **Gleiche Note zweimal vor Fälligkeit:** ein späteres Note-On derselben Note wird mindestens auf die Fälligkeit des früheren gelegt, damit das Pad nicht hängt.

## Dem Builder überlassen
- Exakte Platzierung/Beschriftung des Bedienelements, Warteschlangen-Kapazität (Vorschlag 64), Verhalten bei voller Warteschlange (Event verwerfen, nie Note-Off verlieren: dann sofort ausgeben).
- Tests: Verzögerungsberechnung (Raster, exakt auf Raster, Taktarten), Warteschlange (Blockgrenzen, Reihenfolge, Panic), Processor-Verhalten bei Stop/ohne PPQ.
- Wiki/Doku und Release-Notiz.
