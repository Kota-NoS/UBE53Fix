#include "Structure.h"
#include <iostream>
#include <unordered_map>
using namespace structure;
int main(int argc, char **argv) {
    constexpr U mix = body | leg;
    static_assert(independent54(otherLeg,otherLeg,otherLeg,otherLeg));
    static_assert(!independent54(otherLeg|leg,otherLeg,otherLeg,otherLeg));
    static_assert(!independent54(otherLeg,leg,otherLeg,otherLeg));
    static_assert(!independent54(otherLeg,otherLeg,leg,otherLeg));
    static_assert(!independent54(otherLeg,otherLeg,otherLeg,0));
    static_assert(!independent54(otherLeg,otherLeg,leg,leg));
    static_assert(soloMesh(body,extendedBody,mix,mix,true));
    static_assert(!soloMesh(body,extendedBody,mix,body,true));
    static_assert(!soloMesh(body,extendedBody,mix,mix,false));
    static_assert(!soloMesh(body,extendedBody|leg,mix,mix,true));
    static_assert(clothing52(clothingSlot,clothingSlot,clothingSlot,clothingSlot,clothingSlot));
    static_assert(!clothing52(clothingSlot,leg,clothingSlot,clothingSlot,clothingSlot));
    static_assert(!clothing52(clothingSlot,clothingSlot,clothingSlot,0,clothingSlot));
    static_assert(!clothing52(clothingSlot,clothingSlot,clothingSlot,clothingSlot,body|clothingSlot));
    static_assert(!clothing52(leg,leg,leg,leg,leg));
    constexpr U aux = 1u << 19, topBits = mix | aux;
    static_assert(unusedTop(body,topBits,body,body));
    static_assert(!unusedTop(body,topBits,body,mix));
    static_assert(!unusedTop(body,topBits,body|aux,body|aux));
    static_assert(!unusedTop(body,topBits|(1u<<22),body,body));
    static_assert(reservedDisplay(topBits,aux|leg,aux)==aux);
    static_assert(!reservedDisplay(topBits,leg,aux));
    static_assert(!reservedDisplay(topBits,aux|leg,aux|leg));
    static_assert(!reservedDisplay(mix,aux|leg,aux));
    static_assert(undoUnused(topBits,mix,aux));
    static_assert(reservedDisplay(topBits,leg,leg)==leg);
    static_assert(reservedDisplay(mix,leg,leg)==leg);
    static_assert(!reservedDisplay(body|aux,leg,leg));
    static_assert(!reservedDisplay(topBits,aux|leg,leg));
    static_assert(undoUnused(topBits,body|aux,leg));
    static_assert(!undoUnused(topBits,body,leg));
    static_assert(!undoUnused(topBits,mix,leg));
    static_assert(!undoUnused(topBits,body|aux,aux));
    static_assert(!undoUnused(topBits,body,aux));
    static_assert(topBlocks53(leg, false, true, true, true));
    static_assert(!topBlocks53(leg, false, true, true, false));
    static_assert(topBlocks53(leg, false, true, false, false));
    static_assert(!topBlocks53(leg, true, true, true, true));
    static_assert(!topBlocks53(leg, false, false, true, true));
    static_assert(!topBlocks53(0, false, true, true, true));
    static_assert(attachedPart(leg, leg, mix, mix, 7, 7));
    static_assert(!attachedPart(leg, leg, mix, mix, 0, 0));
    static_assert(!attachedPart(leg, leg, mix, mix, 7, 6));
    static_assert(!attachedPart(leg, leg, mix, leg, 1, 1));
    static_assert(!attachedPart(mix, leg, mix, mix, 1, 1));
    static_assert(!attachedPart(leg, mix, mix, mix, 1, 1));
    static_assert(!attachedPart(leg | (1u<<22), leg, mix, mix, 1, 1));
    constexpr U extended = extendedBody | leg;
    // Test the exact temporary mask, already-restored and externally changed states.
    for (auto original : {mix,extended,topBits}) {
        for (auto bit : {leg,aux}) {
            if (!(original & bit)) continue;
            const auto changed = original & ~bit;
            if (!ownsChange(original,changed,bit) || ownsChange(original,original,bit)) return 93;
            for (unsigned i=0; i<32; ++i)
                if (ownsChange(original,changed ^ (1u<<i),bit)) return 94;
        }
    }
    static_assert(unusedTop(body, extended, body, body));
    static_assert(unusedTop(body, mix | (1u<<4), body, body));
    static_assert(unusedTop(body, mix | (1u<<8), body, body));
    static_assert(!unusedTop(body, extended, body, mix));
    static_assert(!unusedTop(body, extended, 0, body));
    static_assert(!unusedTop(body, extended | clothingSlot, body, body));
    static_assert(!unusedTop(body, extended | aux, body, body));
    static_assert(!unusedTop(body, extendedBody, body, body));
    static_assert(!unusedTop(body | leg, extended, body, body));
    static_assert(undoUnused(extended, extendedBody, leg));
    static_assert(!undoUnused(extended, body, leg));
    static_assert(!undoUnused(extended, extended & ~(1u<<4), 1u<<4));
    static_assert(!undoUnused(extended, extended & ~(1u<<8), 1u<<8));
    if (argc == 6 && std::string_view(argv[1]) == "--merged32") {
        const U lo = slots::read(argv[2]), hi = slots::read(argv[3]);
        const U a = slots::read(argv[4]), b = slots::read(argv[5]);
        if (!unusedTop(body,extended,lo,hi) || !crossPart(leg,leg,a,b)) return 90;
        const U bit = reservedDisplay(extended,leg,leg);
        if (bit != leg || reservedDisplay(extended,0,0) ||
            !topBlocks53(bit,false,true,false,false) || topBlocks53(bit,true,true,false,false) ||
            crossAction(false,false,true,true,true) != CrossAction::acquire) return 91;
        const U current = extended & ~bit;
        if (current != extendedBody || !undoUnused(extended,current,bit) ||
            crossAction(true,false,false,false,false) != CrossAction::release ||
            (current | bit) != extended) return 92;
        std::cout << "merged32 verified: " << std::hex << lo << "/" << hi << " + " << a << "/" << b
                  << " masks " << extended << " -> " << current << " -> " << (current|bit) << "\n";
    }
    // Disabling startup yield must not route a mixed body into unused-slot release.
    if (candidatesFor(body, extended, mix, mix) != 0 || !crossTop(body, extended, mix, mix, true) ||
        crossAction(false, false, true, true, true) != CrossAction::acquire)
        return 75;
    if (!crossTop(extendedBody, extended, mix, mix, true) || crossTop(extendedBody, mix, mix, mix, true) ||
        crossTop(extendedBody, extended, mix, mix, false) ||
        crossTop(extendedBody, extended, mix, body, true) ||
        crossTop(extendedBody | leg, extended, mix, mix, true) ||
        crossTop(extendedBody, extended | (1u << 22), mix, mix, true) ||
        !restoreCrossMask(extended, extendedBody) || restoreCrossMask(extended, body))
        return 74;
    using std::string_view;
    if (string_view(crossStatus(mix, mix, true, true, false)) != "mask-changed" ||
        string_view(crossStatus(mix, body, false, true, false)) != "wrong-owner" ||
        string_view(crossStatus(mix, body, true, false, false)) != "missing-model" ||
        string_view(crossStatus(mix, body, true, true, true)) != "culled" ||
        string_view(crossStatus(mix, body, true, true, false)) != "attached")
        return 18;
    if (!restoreCrossMask(mix, body) || !restoreCrossMask(extendedBody | leg, extendedBody) ||
        restoreCrossMask(mix, body | pelvis) || restoreCrossMask(mix, mix) || restoreCrossMask(body, body))
        return 16;
    if (crossAction(false, false, true, true, true) != CrossAction::acquire ||
        crossAction(true, true, true, false, false) != CrossAction::keep ||
        crossAction(true, true, false, false, false) != CrossAction::release ||
        crossAction(false, false, false, true, true) != CrossAction::skip)
        return 17;
    if (!crossTop(body, mix, mix, mix, true) || !crossTop(body, extendedBody | leg, mix, mix, true) ||
        crossTop(body, mix, mix, mix, false) || crossTop(mix, mix, mix, mix, true) ||
        crossTop(body, mix | pelvis, mix, mix, true) || crossTop(body, mix, mix, 0, true) ||
        crossTop(body, mix, body, mix, true) || !crossPart(leg, leg, leg, leg) ||
        crossPart(leg, leg, mix, mix) || crossPart(leg, leg, leg, 0) ||
        !crossPart(leg | pelvis, leg, leg, leg))
        return 14;
    if (usage(0) != Use53::none || usage(leg) != Use53::single || !needs53(leg, false) || needs53(leg, true))
        return 70;
    for (unsigned i = 0; i < 32; i++)
        for (unsigned j = 0; j < 32; j++) {
            U extra = (1u << i) | (1u << j);
            if (extra & leg)
                continue;
            U owner = extra | leg;
            bool ok = !(extra & protectedSlots);
            if (usage(extra) != Use53::none || usage(owner) != Use53::multiple ||
                crossPart(extra, extra, extra, extra) || needs53(extra, false) || !needs53(owner, false) ||
                needs53(owner, true))
                return 71;
            for (U bits : {leg, extra, owner})
                if (crossPart(owner, bits, bits, bits) != ok || crossPart(owner, bits, 0, bits) ||
                    crossPart(owner, bits, bits, 0) || crossPart(owner, bits, bits, bits ^ leg) ||
                    crossPart(owner, body, body, body))
                    return 72;
        }
    for (unsigned flags = 0; flags < 32; flags++) {
        auto result = crossAction(flags & 1, flags & 2, flags & 4, flags & 8, flags & 16);
        if ((result == CrossAction::acquire) != ((flags & 29) == 28) ||
            (result == CrossAction::keep) != ((flags & 7) == 7) ||
            (result == CrossAction::release) != ((flags & 1) && ((flags & 6) != 6)))
            return 15;
    }
    if (allowTop(true, body | leg | (1u << 14), body | leg) ||
        !allowTop(true, extendedBody | leg, extendedBody) || allowTop(false, body | leg | (1u << 22), body))
        return 10;
    if (argc == 2) {
        std::ifstream file(argv[1]);
        std::unordered_map<std::string, std::pair<U, U>> rows;
        U aa, l, h, item, part, x, y;
        std::string id;
        while (file >> id >> aa >> l >> h >> item >> part >> x >> y) {
            auto &row = rows[id];
            row.first = candidatesFor(body, aa, l, h);
            row.second |= proof(row.first, item, part, x, y);
        }
        if (!file.eof() || rows.empty())
            return 9;
        for (auto &[key, r] : rows)
            if (auto bits = confirmed(r.first, r.second))
                std::cout << key << " " << bits << "\n";
        return 0;
    }
    for (unsigned i = 0; i < 32; i++) {
        U bit = 1u << i;
        auto goal = candidatesFor(body, body | bit, body, body);
        bool allow = i >= 14 && i <= 29 && i != 22;
        if (goal != (allow ? bit : 0u))
            return 1;
        if (confirmed(goal, proof(goal, bit, bit, bit, bit)) != goal)
            return 2;
        if (candidatesFor(body, body | bit, body | bit, body | bit) ||
            candidatesFor(body, body | bit, body, 0))
            return 3;
    }
    for (U i = 14; i < 30; i++)
        for (U j = 14; j < 30; j++) {
            if (i == j || i == 22 || j == 22)
                continue;
            U a = 1u << i, b = 1u << j, w = a | b;
            auto g = candidatesFor(body, body | w, body, body);
            auto first = proof(g, w, a, a, a), second = proof(g, b, b, b | body, b | body);
            if (confirmed(g, first) || confirmed(g, second) || confirmed(g, first | second) != w ||
                proof(g, w, w, w, w) != w)
                return 4;
            if (proof(g, w, a, a, 0) || proof(g, b, a, a, a) || proof(g, w, a, w, w) ||
                proof(g, body | a, a, a, a))
                return 5;
            if (candidatesFor(body, body | w, body | b, body | b) != a)
                return 6;
        }
    if (candidatesFor(body | leg, body | leg, body, body) ||
        candidatesFor(body, body | leg, body, body | leg))
        return 7;
    return 0;
}
