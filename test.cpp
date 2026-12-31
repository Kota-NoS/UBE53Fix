#include "Policy.h"
struct Part {
    int slot;
    bool visible;
};
int main() {
    constexpr auto full=0xffffffffu;
    constexpr auto soloLook=policy::soloOverlay52(full,4,true,false,true,false);
    static_assert(soloLook && policy::overlayBlank52(1,soloLook,false,true,true,false,false,false)
        && policy::visualSolo(1,true,false,true,false,true));
    static_assert(!policy::soloOverlay52(full,4,true,false,false,false));
    static_assert(!policy::soloOverlay52(full,4,true,false,true,true));
    static_assert(!policy::soloOverlay52(full,4,false,false,true,false));
    static_assert(!policy::soloOverlay52(full,4,true,true,true,false));
    for(unsigned bit=22;bit<=23;++bit) {
        if(policy::soloOverlay52(full^(1u<<bit),4,true,false,true,false) ||
           policy::soloOverlay52(full,4|(1u<<bit),true,false,true,false)) return 99;
    }
    static_assert(policy::visualSolo(1,true,false,true,false,true));
    static_assert(policy::visualSolo(1,true,true,false,true,true));
    static_assert(!policy::visualSolo(1,false,false,true,false,true));
    static_assert(!policy::visualSolo(1,true,true,false,false,true));
    static_assert(!policy::visualSolo(1,true,false,false,false,true));
    static_assert(!policy::visualSolo(1,true,false,true,false,false));
    static_assert(!policy::visualSolo(2,true,false,true,false,true));
    for(unsigned i=0;i<64;++i)
        if(policy::soloSafe(i&1,i&2,i&4,i&8,i&16,i&32)!=(i==9)) return 98;
    for (unsigned status=0;status<4;++status)
        for (unsigned m=0;m<128;++m)
            if (policy::overlayBlank52(status,m&1,m&2,m&4,m&8,m&16,m&32,m&64)
                != (status==1 && m==13)) return 97;
    for(unsigned m=0;m<64;++m)
        if(policy::soloCandidate(m&1,(m>>1)&3,m&8,m&16,m&32)!=(m==49)) return 90;
    // Empty 53 after removing Legs, including follow-ups after the pair was released.
    constexpr auto solo=policy::soloCandidate(true,0,false,true,true);
    static_assert(solo && policy::blank52(false,true,true,true,false,true,false,true,solo));
    static_assert(!policy::blank52(false,true,true,true,true,true,false,true,solo));
    static_assert(!policy::blank52(false,true,false,true,false,true,false,true,solo));
    for (unsigned m=0; m<32; ++m)
        if (policy::idle(m&1,(m>>1)&3,m&8,m&16) != (m==0)) return 88;
    for(unsigned m=0; m<128; ++m)
        if (policy::blank52(m&1,m&2,m&4,m&8,m&16,m&32,m&64) != (m==15)) return 87;
    for(unsigned m=0; m<512; ++m) {
        const bool expected=(m&127)==15 || m==(2+4+8+32+128+256);
        if (policy::blank52(m&1,m&2,m&4,m&8,m&16,m&32,m&64,m&128,m&256)!=expected) return 89;
    }
    for(unsigned f=0; f<64; ++f)
        if(policy::normal52(f&1,f&2,f&4,f&8,f&16,f&32) !=
           (f==7 || f==11 || f==15)) return 85;
    static_assert(!policy::unsafeLook(1,1u<<22,true));
    static_assert(policy::unsafeLook(2,1u<<22,true));
    // Only the official 52 addon with a clone and no 53 cover. No worn item is also valid.
    for(unsigned f=0; f<64; ++f)
        if(policy::officialClothes(f&1,f&2,f&4,f&8,f&16,f&32) !=
           (f==3 || f==11 || f==15)) return 84;
    static_assert(!policy::officialClothes(true,true,true,false,false,false));
    static_assert(!policy::officialClothes(true,true,true,true,true,false));
    static_assert(!policy::supported(false,true,false));
    static_assert(policy::supported(false,true,true));
    static_assert(!policy::supported(false,false,true));
    for (unsigned f=0; f<16; ++f)
        if (policy::malePair(f&1,f&2,f&4,f&8) != ((f&3)!=1 && (f&12)!=4)) return 86;
    static_assert(policy::malePair(false,false,true,true));
    for(unsigned f=0; f<32; ++f)
        if (policy::clothingOnly(f&1,f&2,f&4,f&8,f&16) != (f==3)) return 83;
    static_assert(policy::firstDelay(false)==16 && policy::firstDelay(true)==55);
    static_assert(!policy::mayStart(true,false,15));
    static_assert(policy::mayStart(true,false,16));
    static_assert(!policy::mayStart(true,true,55));
    static_assert(policy::mayStart(false,true,250));
    static_assert(policy::visual(5, 9, 4, ~0u) == 5);
    static_assert(policy::visual(0, 9, 4, ~0u) == 0);
    static_assert(policy::visual(0, 9, 4, 1u<<23) == 9);
    static_assert(policy::visual(0, 9, 4|(1u<<23), 1u<<23) == 0);
    static_assert(policy::unsafeLook(2,0) && policy::unsafeLook(1,1u<<22));
    static_assert(!policy::unsafeLook(1,4|(1u<<23)) && !policy::unsafeLook(0,0));
    for (unsigned flags = 0; flags < 32; ++flags) {
        if (policy::protectedActor(flags & 1, flags & 2, flags & 4, flags & 8, flags & 16) != (flags != 0))
            return 80;
        if (policy::supported(flags & 1, flags & 2, flags & 4) != ((flags & 2) && (flags & 5)))
            return 81;
    }
    if (!policy::dependencies(false, false, false, false) ||
        !policy::dependencies(true, true, false, false) || !policy::dependencies(true, true, true, true) ||
        policy::dependencies(true, false, false, false) || policy::dependencies(true, true, true, false) ||
        policy::dependencies(false, false, true, true))
        return 82;
    using policy::nextLoadDelay;
    if (nextLoadDelay(0) != 1250 || nextLoadDelay(1) != 150 || nextLoadDelay(39) != 150 ||
        nextLoadDelay(40) != 1000 || nextLoadDelay(43) != 1000 || nextLoadDelay(44))
        return 31;
    unsigned attempts = 0, elapsed = 0;
    while (auto delay = nextLoadDelay(attempts)) {
        elapsed += delay;
        if (++attempts == 1)
            elapsed = 4944;
        if (attempts == 2 && elapsed != 5094)
            return 32;
        if (attempts > 44)
            return 33;
    }
    if (attempts != 44 || elapsed != 14794)
        return 34;
    constexpr unsigned left = 1u << 24, right = 1u << 23, both = left | right;
    using policy::slot54Candidate;
    if (!slot54Candidate(both, true, false, true, true) || !slot54Candidate(left, false, false, true, true) ||
        slot54Candidate(both, false, false, true, true) || slot54Candidate(both, true, true, true, true) ||
        slot54Candidate(both, true, false, false, true) || slot54Candidate(both, true, false, true, false) ||
        slot54Candidate(right, true, false, true, true) || slot54Candidate(both | 4, true, false, true, true))
        return 20;
    using policy::Decision;
    for (unsigned k = 0; k < 16; k++) {
        auto d = policy::conflict(k & 1, k & 2, k & 4, k & 8);
        if ((d == Decision::Ready) != (k == 13) || (!(k & 1) && d != Decision::Idle) ||
            ((k & 3) == 3 && d != Decision::Protected))
            return 19;
    }
    // The same partition number appears on two independent clones.
    Part top[] = {{32, true}, {53, true}};
    Part cloth[] = {{53, false}};
    if (policy::accessory53(top, 2, true, true) || !policy::accessory53(cloth, 1, true, true) ||
        policy::restore(top, 2, true, true, true))
        return 9;
    top[1].visible = false;
    if (policy::accessory53(top, 2, true, true) || !policy::restore(top, 2, true, true, true))
        return 10;
    Part belt[] = {{53, false}, {53, true}};
    if (!policy::accessory53(belt, 2, true, true) || policy::accessory53(belt, 2, false, true) ||
        policy::accessory53(belt, 2, true, false) || policy::accessory53(belt + 1, 1, true, true))
        return 7;
    belt[1].slot = 32;
    if (policy::accessory53(belt, 2, true, true))
        return 8;
    using policy::restore;
    Part p[] = {{32, true}, {53, false}};
    if (!policy::owned(true, true, 8, 1) || !policy::owned(true, false, 8, 8) ||
        policy::owned(false, true, 8, 1) || policy::owned(true, false, 8, 1) ||
        policy::owned(true, true, 8, 0))
        return 5;
    if (!restore(p, 2, true, true, policy::owned(true, true, 8, 1)) || restore(p, 2, true, false, 1) ||
        restore(p, 2, true, true, false) || restore(p, 1, true, true, 1) || restore(p, 2, false, true, 1))
        return 1;
    if (!restore(p + 1, 1, false, true, 1) || restore(p + 1, 1, true, true, 1))
        return 2;
    p[1].visible = true;
    if (restore(p, 2, true, true, 1) || restore(p + 1, 1, false, true, 1))
        return 3;
    p[0].visible = false;
    p[1].visible = false;
    return restore(p, 2, true, true, 1) ? 4 : 0;
}
