#pragma once
#include <atomic>
#include <cstdint>

namespace wardrobe {
// Plain values only. Do not retain entity, controller or menu addresses.
struct RouteTrace {
    // Entries are 1..10, zero denotes the empty history. Each channel
    // records its own most recent 16 requests, not a global event order.
    std::atomic<std::uint64_t> history[2]{};
    std::atomic<unsigned> create{},facility{},unexpected{};
    void model(unsigned channel,unsigned type) noexcept {
        if (channel>1 || type>9) { ++unexpected; return; }
        auto& trace=history[channel];
        auto value=trace.load(std::memory_order_relaxed);
        while (!trace.compare_exchange_weak(value,(value<<4)|(type+1),
                                            std::memory_order_release,std::memory_order_relaxed)) {}
        if (value>>60) ++unexpected; // More than 16 binds before the editor drained this channel.
    }
    // A separate candidate only. Never hand this index to the engine.
    struct Mapping {unsigned size,expected;};
    static Mapping resolve(unsigned present,int index,unsigned first) noexcept {
        Mapping result{};
        for (unsigned i=0;i!=6;++i) if (present&(1u<<i)) {
            if (index==int(result.size)) result.expected=first+i;
            ++result.size;
        }
        return result;
    }
    void selection(const unsigned char* values,int index,unsigned first,unsigned last,unsigned native) noexcept {
        if (!values || !((first==0x21 && last==0x27) || (first==0x27 && last==0x2d))) return;
        unsigned mask=0;
        for (unsigned n=0;n!=6;++n)
            if (values[n]==0 || values[n]>4) mask|=1u<<n;
        auto prediction=resolve(mask,index,first);
        if (!prediction.expected && !native) return; // No row selected.
        if (index<0 || index>=6 || !prediction.expected || prediction.expected!=native) {
            ++unexpected;
            return;
        }
        // Preserve all visited entries even if multiple changes occur in one frame.
        auto& trace=first==0x21?create:facility;
        unsigned value=trace.load(std::memory_order_relaxed);
        do {
            const unsigned packed=mask|(unsigned(index)<<8)|(native<<16)|
                                  (value&0x3f000000u)|(1u<<(24+native-first));
            if (value==packed || trace.compare_exchange_weak(value,packed,
                 std::memory_order_release,std::memory_order_relaxed)) break;
        } while (true);
    }
};
}
