#include "engine/PadQuantize.h"
#include <algorithm>
#include <cmath>

namespace dg {

int quantizeDelaySamples(PadQuantize q, const QuantizeContext& c)
{
    if (q == PadQuantize::Off || c.bpm <= 0.0 || c.sampleRate <= 0.0 || c.sigNum <= 0 || c.sigDen <= 0)
        return 0;
    const double barBeats = c.sigNum * 4.0 / c.sigDen;
    const double fraction = q == PadQuantize::Quarter ? 0.25 : q == PadQuantize::Half ? 0.5 : 1.0;
    const double grid = barBeats * fraction;
    const double rel = c.ppq - c.barStartPpq;
    // Toleranz: ein Druck, der (numerisch) auf dem Raster liegt, wartet nicht eine ganze Rasterlänge.
    const double next = std::ceil(rel / grid - 1.0e-6) * grid;
    const double beats = std::max(0.0, next - rel);
    return static_cast<int>(std::lround(beats * 60.0 / c.bpm * c.sampleRate));
}

} // namespace dg
