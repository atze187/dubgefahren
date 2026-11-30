#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include "engine/Engine.h"

namespace dg {

// Hält Engine-Events bis zu einem absoluten Sample-Zeitpunkt zurück. Feste Größe, kein Heap:
// im Audio-Thread nutzbar.
class DelayedEventQueue
{
public:
    static constexpr int kCapacity = 64;

    // Fügt hinter allen Einträgen mit gleichem oder früherem Zeitpunkt ein. False, wenn voll.
    bool push(std::int64_t dueSample, const EngineEvent& ev)
    {
        if (size_ >= kCapacity)
            return false;
        int pos = size_;
        while (pos > 0 && items_[static_cast<std::size_t>(pos - 1)].due > dueSample)
        {
            items_[static_cast<std::size_t>(pos)] = items_[static_cast<std::size_t>(pos - 1)];
            --pos;
        }
        items_[static_cast<std::size_t>(pos)] = Item { dueSample, ev };
        ++size_;
        return true;
    }

    // Gibt alle Events mit due < blockStart + numSamples der Reihe nach an out(EngineEvent) und entfernt sie.
    template <class F>
    void popDue(std::int64_t blockStart, int numSamples, F&& out)
    {
        const std::int64_t end = blockStart + numSamples;
        int n = 0;
        while (n < size_ && items_[static_cast<std::size_t>(n)].due < end)
        {
            EngineEvent e = items_[static_cast<std::size_t>(n)].ev;
            e.sampleOffset = static_cast<int>(std::max<std::int64_t>(0, items_[static_cast<std::size_t>(n)].due - blockStart));
            out(e);
            ++n;
        }
        for (int i = n; i < size_; ++i)
            items_[static_cast<std::size_t>(i - n)] = items_[static_cast<std::size_t>(i)];
        size_ -= n;
    }

    // Entfernt alle Events, auf die pred(EngineEvent) zutrifft; die Reihenfolge der übrigen bleibt.
    template <class Pred>
    void removeIf(Pred&& pred)
    {
        int kept = 0;
        for (int i = 0; i < size_; ++i)
            if (!pred(items_[static_cast<std::size_t>(i)].ev))
                items_[static_cast<std::size_t>(kept++)] = items_[static_cast<std::size_t>(i)];
        size_ = kept;
    }

    void clear() { size_ = 0; }
    int size() const { return size_; }

private:
    struct Item
    {
        std::int64_t due = 0;
        EngineEvent ev {};
    };
    std::array<Item, kCapacity> items_ {};
    int size_ = 0;
};

} // namespace dg
