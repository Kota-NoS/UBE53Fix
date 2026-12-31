#pragma once
namespace policy {
constexpr bool visualSolo(unsigned status,bool stagedBody,bool leg,bool empty53,bool verified53,bool safe52) {
    return safe52 && (status==0 || (status==1 && stagedBody)) &&
           (leg ? verified53 && !empty53 : empty53 && !verified53);
}
constexpr bool soloSafe(bool female,unsigned look,bool occupied53,bool safe52,bool unresolved,bool busy) {
    return female && !look && !occupied53 && safe52 && !unresolved && !busy;
}
// OG restores the real item identity after creating a blank visual on slot 52.
constexpr bool overlayBlank52(unsigned status, bool verifiedLook, bool staged52, bool femaleBlank,
                              bool ordinaryOwner, bool clone, bool cover53, bool unresolved) {
    return status==1 && verifiedLook && !staged52 && femaleBlank && ordinaryOwner &&
           !clone && !cover53 && !unresolved;
}
constexpr bool soloOverlay52(unsigned scope,unsigned staged,bool matchedTop,bool hasLeg,bool empty53,bool special) {
    constexpr unsigned body=1u<<2, lower=(1u<<22)|(1u<<23);
    return matchedTop && !hasLeg && empty53 && !special &&
           (scope & lower)==lower && (staged & (body|lower))==body;
}
// Never skip an outstanding mask restoration or a possible OG appearance override.
constexpr bool idle(bool active, unsigned look, bool worn53, bool worn54) {
    return !active && look == 0 && !worn53 && !worn54;
}
constexpr unsigned firstDelay(bool loadingSave) { return loadingSave ? 55u : 16u; }
constexpr bool mayStart(bool first, bool loadPass, unsigned long long age) {
    return !first || (!loadPass && age >= firstDelay(false));
}
// Mirror OG RetainAppearanceArmor for partial looks.
constexpr unsigned visual(unsigned staged, unsigned wornID, unsigned wornMask, unsigned scope) {
    return staged ? staged : ((wornMask & scope) ? 0u : wornID);
}
constexpr bool normal52(bool indexed, bool attached, bool ownerMatches, bool staged, bool cover, bool unresolved) {
    return indexed && attached && (ownerMatches || staged) && !cover && !unresolved;
}
constexpr bool unsafeLook(unsigned status, unsigned mask, bool ordinary=false) {
    return status > 1 || (status == 1 && (mask & (1u << 22)) && !ordinary);
}
constexpr bool supported(bool female, bool ube, bool maleEnabled) {
    return ube && (female || maleEnabled);
}
constexpr bool malePair(bool body, bool sameTop, bool leg, bool sameLeg) {
    return (!body || sameTop) && (!leg || sameLeg);
}
constexpr bool dependencies(bool tng, bool keyword, bool bridge, bool validCover) {
    return (!tng || keyword) && (!bridge || (tng && validCover));
}
constexpr bool clothingOnly(bool known52, bool model52, bool worn52, bool cover, bool unresolved) {
    return known52 && model52 && !worn52 && !cover && !unresolved;
}
// A TNG cover on 52 can carry the official female addon. Never override the separate 53 cover.
constexpr bool officialClothes(bool recognizedAA, bool model, bool worn, bool allowedOwner,
                               bool cover53, bool unresolved) {
    return recognizedAA && model && (!worn || allowedOwner) && !cover53 && !unresolved;
}
constexpr bool soloCandidate(bool femaleBlankAA, unsigned look, bool worn53, bool vacantOrTorso, bool indexedTop) {
    return femaleBlankAA && !look && !worn53 && vacantOrTorso && indexedTop;
}
constexpr bool blank52(bool male, bool verified, bool owner, bool clone, bool cover53, bool special, bool unresolved,
                       bool femaleBlank=false, bool normalOutfit=false) {
    const bool supportedCover = male ? !special : special && femaleBlank && normalOutfit;
    return supportedCover && verified && owner && clone && !cover53 && !unresolved;
}
constexpr bool protectedActor(bool unresolved, bool tgw, bool worn52, bool model52, bool cover) {
    return unresolved || tgw || worn52 || model52 || cover;
}
// Count executed main-thread passes, not wall time spent loading.
inline unsigned nextLoadDelay(unsigned completed) {
    if (!completed)
        return 1250;
    if (completed < 40)
        return 150;
    if (completed < 44)
        return 1000;
    return 0;
}
inline bool slot54Candidate(unsigned mask, bool same53, bool guarded, bool linked, bool clone) {
    constexpr unsigned left = 1u << 24, right = 1u << 23;
    return !guarded && linked && clone && (mask == left || (mask == (left | right) && same53));
}
enum class Decision { Idle, Protected, Blocked, Ready };
inline Decision conflict(bool legItem, bool tngOr52, bool legModel, bool targetBody) {
    if (!legItem)
        return Decision::Idle;
    if (tngOr52)
        return Decision::Protected;
    return legModel && targetBody ? Decision::Ready : Decision::Blocked;
}
inline bool owned(bool attached, bool bound, unsigned refs, unsigned local) {
    return attached && local > 0 && refs >= local && (bound || refs == local);
}
template <class T> bool restore(const T *parts, int n, bool torso, bool apply, bool allowed) {
    if (!apply || !allowed || !parts || n < 1 || n > 64)
        return false;
    bool visible32 = false, hidden53 = false;
    for (int i = 0; i < n; ++i) {
        if (parts[i].slot == 32 && parts[i].visible)
            visible32 = true;
        if (parts[i].slot == 53 && !parts[i].visible)
            hidden53 = true;
    }
    return hidden53 && (torso ? visible32 : n == 1);
}
template <class T> bool accessory53(const T *parts, int n, bool apply, bool allowed) {
    if (!apply || !allowed || !parts || n < 1 || n > 64)
        return false;
    bool hidden = false;
    for (int i = 0; i < n; ++i) {
        if (parts[i].slot != 53)
            return false;
        hidden |= !parts[i].visible;
    }
    return hidden;
}
} // namespace policy
