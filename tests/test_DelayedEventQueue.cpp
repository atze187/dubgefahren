#include <catch2/catch_test_macros.hpp>
#include <vector>
#include "engine/DelayedEventQueue.h"

using namespace dg;

namespace {
EngineEvent ev(int value) { return EngineEvent { EngineEvent::Type::NoteOn, 0, value }; }

std::vector<EngineEvent> pop(DelayedEventQueue& q, std::int64_t start, int n)
{
    std::vector<EngineEvent> out;
    q.popDue(start, n, [&](const EngineEvent& e) { out.push_back(e); });
    return out;
}
} // namespace

TEST_CASE("a delayed event arrives in the block that contains its due sample", "[delayedqueue]")
{
    DelayedEventQueue q;
    q.push(700, ev(1));
    CHECK(pop(q, 0, 512).empty());
    const auto out = pop(q, 512, 512);
    REQUIRE(out.size() == 1);
    CHECK(out[0].sampleOffset == 188);
    CHECK(q.size() == 0);
}

TEST_CASE("events come out ordered by due sample, ties in insertion order", "[delayedqueue]")
{
    DelayedEventQueue q;
    q.push(900, ev(1));
    q.push(100, ev(2));
    q.push(900, ev(3));
    const auto out = pop(q, 0, 1024);
    REQUIRE(out.size() == 3);
    CHECK(out[0].value == 2);
    CHECK(out[1].value == 1);
    CHECK(out[2].value == 3);
}

TEST_CASE("a full queue refuses further events", "[delayedqueue]")
{
    DelayedEventQueue q;
    for (int i = 0; i < DelayedEventQueue::kCapacity; ++i)
        CHECK(q.push(1000 + i, ev(i)));
    CHECK(q.size() == DelayedEventQueue::kCapacity);
    CHECK_FALSE(q.push(5, ev(99)));
    CHECK(q.size() == DelayedEventQueue::kCapacity);
}

TEST_CASE("clear empties the queue and overdue events get offset 0", "[delayedqueue]")
{
    DelayedEventQueue q;
    q.push(10, ev(1));
    const auto out = pop(q, 100, 512);
    REQUIRE(out.size() == 1);
    CHECK(out[0].sampleOffset == 0);
    q.push(10, ev(2));
    q.clear();
    CHECK(q.size() == 0);
    CHECK(pop(q, 0, 512).empty());
}
