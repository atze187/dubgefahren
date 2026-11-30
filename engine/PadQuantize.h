#pragma once

namespace dg {

// Raster, auf das gedrückte Pads warten. Quarter/Half/Bar sind Bruchteile eines Taktes.
enum class PadQuantize { Off, Quarter, Half, Bar };

struct QuantizeContext
{
    double ppq = 0.0;         // Position in Vierteln (Schlägen) am Zeitpunkt des Drucks
    double barStartPpq = 0.0; // Position des letzten Taktanfangs
    double bpm = 0.0;
    double sampleRate = 0.0;
    int sigNum = 4;
    int sigDen = 4;
};

// Samples bis zur nächsten Rasterstelle; 0, wenn der Druck auf dem Raster liegt oder die Eingaben ungültig sind.
int quantizeDelaySamples(PadQuantize q, const QuantizeContext& c);

} // namespace dg
