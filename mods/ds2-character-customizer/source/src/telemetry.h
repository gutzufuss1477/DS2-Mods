#pragma once
#include <windows.h>
#include <atomic>
#include <cstdio>

// Optional local shower diagnostics. Only already-resolved scalars cross threads.
// No game references, lookups, handles, rendering, waits or IO in model callbacks.
namespace wardrobe::diag {
static_assert(std::atomic<ULONGLONG>::is_always_lock_free);
inline std::atomic<ULONGLONG> observation{};
struct Take { DWORD key; unsigned id, end; };
inline constexpr Take catalog[]={
#include "takes.inc"
};
inline unsigned identifyTake(DWORD key, int length) noexcept {
    for (const auto& v:catalog)
        if (key==v.key && length==int(v.end)) return v.id;
    return 0;
}
// [ticks mod 2^24 | visit mod 2^16 | actor | sequence id | native frame]
// Valid only within one short shower. The time field distinguishes stalled
// callbacks from repeated model evaluations at the same timeline position.
inline void publish(unsigned visit,DWORD key,int length,int frame,ULONGLONG now,bool actor) noexcept {
    const unsigned id=identifyTake(key,length);
    if (!visit || !id || frame<0 || frame>=length || frame>=1024) return;
    const auto word=((now&0xffffffull)<<40) | (ULONGLONG(visit&0xffff)<<24) |
                    (ULONGLONG(actor)<<23) | (ULONGLONG(id)<<10) | unsigned(frame);
    observation.store(word,std::memory_order_relaxed);
}
struct Reporter {
    ULONGLONG next{},last{};
    unsigned priorVisit{},priorId{};
    bool wasActive{};
    template<class Log>
    void report(ULONGLONG now, unsigned visit, bool active, unsigned seen, unsigned hair,
                unsigned guard, ULONGLONG word, Log log) noexcept {
        char line[220]{};
        if (wasActive && (!active || visit!=priorVisit)) {
            sprintf_s(line,"DS2TRACE | v=1 event=end visit=%u ms=%llu",priorVisit,now);
            log(line);wasActive=false;
        }
        if (!active || !visit) return;
        if (!wasActive) {
            next=0;last=0;priorId=0;priorVisit=visit;wasActive=true;
            sprintf_s(line,"DS2TRACE | v=1 event=start visit=%u ms=%llu guard=%u",visit,now,guard);
            log(line);
        }
        const auto age=(now-(word>>40))&0xffffffull;
        const auto id=unsigned((word>>10)&0x1fff);
        if (!id || ((word>>24)&0xffff)!=(visit&0xffff) || age>300 || last==word || !seen || guard) return;
        if (id==priorId && now<next) return;
        next=now+100;last=word;priorId=id;
        sprintf_s(line,"DS2TRACE | v=1 event=sample visit=%u ms=%llu seq=%u frame=%u via=%s confirmed=%u waterHair=%u",
                  visit,now-age,id,unsigned(word&1023),((word>>23)&1)?"actor":"model",seen,hair);
        log(line);
    }
};
}
