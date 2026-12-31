#pragma once
#include "Partitions.h"
namespace structure {
using namespace slots;
constexpr bool independent54(U owner,U addon,U low,U high) {
    return owner==otherLeg && addon==otherLeg && low==otherLeg && high==otherLeg;
}
constexpr bool soloMesh(U owner,U display,U low,U high,bool base) {
    return owner==body && (display==body || display==extendedBody) &&
           base && low==(body|leg) && high==low;
}
constexpr bool crossOwner(U owner, U addon) {
    return (owner == body || owner == extendedBody) && (owner & ~addon) == 0 &&
           (addon == (body | leg) || addon == (extendedBody | leg));
}
inline bool crossTop(U owner, U addon, U low, U high, bool singleBase) {
    return singleBase && crossOwner(owner, addon) && low == (body | leg) && high == low;
}
enum class Use53 { none, single, multiple };
constexpr Use53 usage(U owner) {
    return !(owner & leg) ? Use53::none : owner == leg ? Use53::single : Use53::multiple;
}
constexpr U clothingSlot = 1u << (52 - 30);
constexpr bool clothing52(U owner, U source, U addon, U low, U high) {
    return owner == clothingSlot && source == owner && addon == owner && low == owner && high == owner;
}
constexpr U protectedSlots = body | (1u << (52 - 30));
constexpr bool crossPart(U owner, U addon, U low, U high) {
    return usage(owner) != Use53::none && !(owner & protectedSlots) && addon && !(addon & ~owner) &&
           low == addon && high == addon;
}
constexpr bool attachedPart(U owner, U addon, U low, U high, U lowCount, U highCount) {
    return owner == leg && addon == leg && low == (body | leg) && high == low &&
           lowCount > 0 && lowCount == highCount;
}
constexpr bool needs53(U verifiedDisplay, bool alreadyVisible) {
    return (verifiedDisplay & leg) && !alreadyVisible;
}
enum class CrossAction { skip, acquire, keep, release };
// OG can give a secondary torso marker its own clone when it restores the worn item identity.
// Only the same verified top on 32 and 53 may yield. Keep the vanilla no-clone gate otherwise.
constexpr bool topBlocks53(U display, bool visible, bool torsoOwnsBoth, bool clone53, bool ogStaged) {
    return needs53(display, visible) && torsoOwnsBoth && (!clone53 || ogStaged);
}
inline bool restoreCrossMask(U original, U current) {
    return (original == (body | leg) || original == (extendedBody | leg)) && current == (original & ~leg);
}
constexpr bool undoUnused(U original, U current, U bit);
inline const char *crossStatus(U original, U current, bool peer, bool clone, bool culled, U bit=leg) {
    if (!((bit == leg && restoreCrossMask(original, current)) || undoUnused(original,current,bit)))
        return "mask-changed";
    if (!peer)
        return "wrong-owner";
    if (!clone)
        return "missing-model";
    return culled ? "culled" : "attached";
}
inline CrossAction crossAction(bool active, bool samePair, bool valid, bool reservedByTop, bool safe) {
    if (active)
        return samePair && valid ? CrossAction::keep : CrossAction::release;
    return valid && reservedByTop && safe ? CrossAction::acquire : CrossAction::skip;
}
// Expansion slots 44..59 only. Keep pelvis 52 reserved for UBE/TNG.
constexpr U extras = 0x3fffc000u & ~(1u << (52 - 30));
constexpr bool unusedTop(U owner, U addon, U lo, U hi) {
    // Forearm and calf reservations are allowed on a merged torso, never yielded.
    // Admit only slot 53 alongside these standard slots, leaving other layouts unchanged.
    if (addon & (extendedBody & ~body))
        return owner == body && (addon & (body | leg)) == (body | leg) &&
               !(addon & ~(extendedBody | leg)) && lo == body && hi == body;
    return owner == body && (addon & (body | leg)) == (body | leg) &&
           !(addon & ~(body | extras)) && lo == body && hi == body;
}
// A verified 32-only top may reserve the single display slot of a separate 53 item.
constexpr U reservedDisplay(U topMask, U owner, U display) {
    return display && !(display & (display-1)) && (display & extras) &&
           owner == (display | leg) && (topMask & display) ? display : 0;
}
constexpr bool undoUnused(U original, U current, U bit) {
    return unusedTop(body, original, body, body) && reservedDisplay(original, bit|leg, bit) &&
           current == (original & ~bit);
}
// Only the exact delta made on entry belongs to this plugin.
inline bool ownsChange(U original, U current, U bit) {
    return undoUnused(original,current,bit) || (bit==leg && restoreCrossMask(original,current));
}
inline bool allowTop(bool shared, U addon, U mesh) {
    return !(addon & (1u << (52 - 30))) && !(shared && (mesh & extras));
}
inline U candidatesFor(U item, U addon, U low, U high) {
    if (item != body || !(addon & body) || !(low & body) || low != high || (low & ~addon))
        return 0;
    return extras & addon & ~low;
}
inline U proof(U wanted, U item, U addon, U low, U high) {
    // No evidence from an unbuilt weight, a standalone body, or unrelated reservations.
    if (!addon || low != high || (item & ~wanted) || (addon & ~item) || (low & ~body) != addon)
        return 0;
    return addon;
}
inline U confirmed(U wanted, U seen) { return wanted && wanted == seen ? wanted : 0; }
} // namespace structure
