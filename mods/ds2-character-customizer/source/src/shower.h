#pragma once
#include <windows.h>
#include <atomic>

namespace wardrobe {
// Timings in group 2816 are sequence frames, independent of presentation FPS.
// Only 789 starts with hands against the wall. The two 85-frame faucet
// clips precede the random branch and must never start the blackout.
struct ShowerFade {
    static constexpr DWORD hands=0x36963cda;
    static constexpr unsigned cut=331;
    static constexpr ULONGLONG timeout=35000;
    static constexpr bool mainShot(DWORD key,int length) noexcept {
        switch (key) {
        case hands:case 0x2071d933:return length==765;
        case 0x0e4512ae:case 0x18a2f747:case 0x7c184e09:return length==631;
        case 0x6affabe0:return length==573;
        case 0x44cb607d:return length==585;
        default:return false;
        }
    }
    // Only scalars leave the game's callbacks. No sequence or actor retained.
    std::atomic<ULONGLONG> start{},progress{};
    std::atomic<DWORD> shot{};
    std::atomic<unsigned> frame{},opacity{};
    // The game thread may shorten only the take that the window thread
    // has already covered. A hidden, stale or not yet opaque window never qualifies.
    std::atomic<ULONGLONG> coveredVisit{},coveredSince{},lastVisible{},shortened{};
    void presented(ULONGLONG visit,ULONGLONG now,bool black) noexcept {
        if (!black || !visit || start.load()!=visit) {
            coveredVisit=0;
            return;
        }
        if (coveredVisit.load()!=visit || now>lastVisible.load()+250) {
            coveredSince=now;
            lastVisible=now;
            coveredVisit=visit;
        } else lastVisible=now;
    }
    bool shorten(DWORD key,int length,int current,ULONGLONG now) noexcept {
        const auto visit=start.load();
        if (!visit || coveredVisit.load()!=visit || shortened.load()==visit ||
            key!=shot.load() || !mainShot(key,length) || opacity.load()!=255 ||
            current<(key==hands?int(cut):12) || current>length-60 ||
            now<visit || now-visit>=timeout || now<coveredSince.load()+150 ||
            now>lastVisible.load()+250 || coveredVisit.load()!=visit) return false;
        ULONGLONG empty=0;
        return shortened.compare_exchange_strong(empty,visit);
    }
    void reset() noexcept {
        coveredVisit=0;coveredSince=0;lastVisible=0;shortened=0;
        start=0;shot=0;frame=0;progress=0;opacity=0;
    }
    void observe(DWORD key,int length,int current,ULONGLONG now,bool wetActor) noexcept {
        if (mainShot(key,length)) {
            shot=key;
            if (current>=0 && current<=length) {
                unsigned prev=frame.load();
                if (unsigned(current)>prev && frame.compare_exchange_strong(prev,unsigned(current))) progress=now;
            }
        } else if (!wetActor) return;
        ULONGLONG zero=0;
        start.compare_exchange_strong(zero,now);
    }
    unsigned alpha(ULONGLONG now) noexcept {
        const auto t=start.load();
        if (!t || now<t || now-t>=timeout) return 0;
        const DWORD key=shot.load();
        const auto elapsed=now-t;
        unsigned value=255;
        if (key==hands) {
            // Finish eight frames before the cut to cover compositor latency.
            unsigned f=frame.load();
            const auto last=progress.load();
            if ((!last || now>last+300) && elapsed>=5000)
                f=cut;
            value=f>=cut-8?255u:f<=cut-20?0u:(f-(cut-20))*255/12;
        } else if (!key && elapsed<48) {
            // A late player update can still identify the take on the first tick.
            value=0;
        }
        // Late frames, repeated bindings and skip transitions cannot reopen a shot.
        unsigned previous=opacity.load();
        if (value>previous) opacity.store(value);
        return value>previous?value:previous;
    }
};
} // namespace wardrobe
