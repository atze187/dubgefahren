#include <catch2/catch_test_macros.hpp>
#include "engine/PadQuantize.h"

using namespace dg;

namespace {
// 48 kHz, 120 BPM: ein Schlag = 24000 Samples.
QuantizeContext ctx(double ppq)
{
    QuantizeContext c;
    c.ppq = ppq;
    c.bpm = 120.0;
    c.sampleRate = 48000.0;
    return c;
}
} // namespace

TEST_CASE("quantize off never delays", "[padquantize]")
{
    CHECK(quantizeDelaySamples(PadQuantize::Off, ctx(0.5)) == 0);
}

TEST_CASE("quantize delays to the next grid point", "[padquantize]")
{
    CHECK(quantizeDelaySamples(PadQuantize::Quarter, ctx(0.5)) == 12000);
    CHECK(quantizeDelaySamples(PadQuantize::Half, ctx(0.5)) == 36000);
    CHECK(quantizeDelaySamples(PadQuantize::Bar, ctx(0.5)) == 84000);
}

TEST_CASE("a press on the grid is not delayed", "[padquantize]")
{
    CHECK(quantizeDelaySamples(PadQuantize::Quarter, ctx(1.0)) == 0);
    CHECK(quantizeDelaySamples(PadQuantize::Quarter, ctx(1.0 - 1e-9)) == 0);
    CHECK(quantizeDelaySamples(PadQuantize::Quarter, ctx(0.0)) == 0);
    CHECK(quantizeDelaySamples(PadQuantize::Bar, ctx(4.0)) == 0);
}

TEST_CASE("the grid follows the time signature", "[padquantize]")
{
    auto c = ctx(0.1);
    c.sigNum = 3;
    c.sigDen = 4; // Takt = 3 Schläge, Viertel-Takt = 0,75 Schläge
    CHECK(quantizeDelaySamples(PadQuantize::Quarter, c) == 15600);

    auto three4 = ctx(1.0);
    three4.sigNum = 3;
    three4.sigDen = 4;
    auto six8 = three4;
    six8.sigNum = 6;
    six8.sigDen = 8;
    CHECK(quantizeDelaySamples(PadQuantize::Bar, three4) == 48000);
    CHECK(quantizeDelaySamples(PadQuantize::Bar, six8) == 48000);
}

TEST_CASE("the grid is relative to the bar start", "[padquantize]")
{
    auto c = ctx(5.0);
    c.barStartPpq = 4.0;
    CHECK(quantizeDelaySamples(PadQuantize::Bar, c) == 72000);
}

TEST_CASE("invalid tempo or sample rate gives no delay", "[padquantize]")
{
    auto c = ctx(0.5);
    c.bpm = 0.0;
    CHECK(quantizeDelaySamples(PadQuantize::Quarter, c) == 0);
    c = ctx(0.5);
    c.sampleRate = 0.0;
    CHECK(quantizeDelaySamples(PadQuantize::Quarter, c) == 0);
}
