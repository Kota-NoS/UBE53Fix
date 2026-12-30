#pragma once
// Historical predicates used only by MeshTest. Not included by the plugin.
namespace slots {
inline U candidates(U arma, U peers, U zero, U one) {
    if (!(zero & body) || !(one & body) || !(arma & body))
        return 0;
    return arma & peers & (pelvis | leg) & ~(zero | one);
}
inline bool strictPair(U topItem, U topAddon, U low, U high, U accessory, U accessoryAddon, U legLow,
                       U legHigh, bool sameSet) {
    constexpr U armsAndCalves = (1u << (34 - 30)) | (1u << (38 - 30));
    return sameSet && topItem == body && topAddon == (body | armsAndCalves | leg) &&
           (low == body || low == (body | armsAndCalves)) && low == high && accessory == leg &&
           accessoryAddon == leg && legLow == leg && legHigh == leg;
}
// A torso-bearing lower part can justify freeing the upper slot, but never restoring bare skin.
inline U setEvidence(U item, U addon, U low, U high, U part, U partAddon, U lo, U hi) {
    if (item != body || low != high || lo != hi)
        return 0;
    if (addon == (body | leg | pelvis) && low == body) {
        if (part == (pelvis | leg) && partAddon == pelvis && lo == pelvis)
            return pelvis;
        if (part == leg && partAddon == leg && lo == (body | leg))
            return leg;
    }
    if (addon == (body | leg | (1u << 4) | (1u << 8)) && low == body && part == leg && partAddon == leg &&
        lo == (body | leg))
        return leg;
    return 0;
}

constexpr U pairedTop = body | pelvis | leg;
inline bool releasePair(U bits, U evidence) { return bits == pairedTop && evidence == (pelvis | leg); }

inline bool unusedTop53(U top, U aa, U low, U high, U item, U accessory, U lo, U hi, bool sameSet) {
    return sameSet && aa == (extendedBody | leg) &&
           (strictPair(top, aa, low, high, item, accessory, lo, hi, true) ||
            setEvidence(top, aa, low, high, item, accessory, lo, hi) == leg);
}
inline bool skinOnlyPair(U item, U addon, U low, U high, U part, U partAddon, U lo, U hi) {
    return item == extendedBody && (addon == extendedBody || addon == (extendedBody | leg)) && low == body &&
           high == body && part == leg && partAddon == leg && lo == leg && hi == leg;
}
inline bool releaseExtended(bool enabled, U item, U addon, U low, U high, U part, U partAddon, U lo, U hi) {
    return enabled && addon == (extendedBody | leg) &&
           skinOnlyPair(item, addon, low, high, part, partAddon, lo, hi);
}
inline bool combinedPair(U item, U addon, U low, U high, U part, U partAddon, U lo, U hi) {
    return item == extendedBody && addon == (extendedBody | leg) && low == (body | leg) && high == low &&
           part == leg && partAddon == leg && lo == leg && hi == leg;
}
inline bool dualLeg(U item, U addon, U original, U low, U high, bool corresponding) {
    return corresponding && item == (leg | otherLeg) && addon == otherLeg && original == leg && low == leg &&
           high == leg;
}
} // namespace slots

