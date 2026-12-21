#pragma once
#include <cstdint>
namespace lg_runtime {
enum class Visibility { ready, suspended, invalid };
class RevealGate {
    uint64_t since_{};
    bool tracking_{};
public:
    void reset() { tracking_=false; }
    Visibility update(Visibility observed,uint64_t now,uint64_t settle_ms=250) {
        if(observed!=Visibility::ready) { reset(); return observed; }
        // Auto-hide glass stays attached through the whole slide (settle_ms=0):
        // the native geometry callback decides readiness for every frame and
        // there is no 250 ms stability wait before a reveal is shown.
        if(settle_ms==0) { reset(); return Visibility::ready; }
        if(!tracking_ || now<since_) { since_=now; tracking_=true; }
        return now-since_>=settle_ms ? Visibility::ready : Visibility::suspended;
    }
};
}
