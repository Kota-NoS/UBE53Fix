#include "Partitions.h"
#include "LegacyMeshTests.h"
#include <iostream>
static std::unordered_map<std::string, std::string> paths;
static std::string resolve(const std::string &key) { return paths[key]; }
int main(int argc, char **argv) {
    using namespace slots;
    auto ground = smpx::parse(
        "<system><per-triangle-shape name=\"VirtualGround\"><tag>Ground</tag></per-triangle-shape></system>");
    if (!smpx::helper(ground, "VirtualGround", true, true) ||
        smpx::helper(ground, "VirtualGround", false, true) ||
        smpx::helper(ground, "VirtualGround", true, false) || smpx::helper(ground, "VirtualBody", true, true))
        return 37;
    constexpr U t = extendedBody | leg, mix = body | leg;
    auto p49 = setEvidence(body, pairedTop, body, body, pelvis | leg, pelvis, pelvis, pelvis);
    auto p53 = setEvidence(body, pairedTop, body, body, leg, leg, mix, mix);
    if (!releasePair(pairedTop, p49 | p53) || releasePair(pairedTop, p49) || releasePair(pairedTop, p53) ||
        releasePair(t, p49 | p53) || setEvidence(body, pairedTop, body, body, leg, leg, 0, mix) ||
        setEvidence(body, pairedTop, body, body, pelvis | leg, pelvis, pelvis, 0) ||
        setEvidence(body, pairedTop, mix, mix, leg, leg, mix, mix))
        return 36;
    if (!unusedTop53(body, t, body, body, leg, leg, mix, mix, true) ||
        !unusedTop53(body, t, extendedBody, extendedBody, leg, leg, leg, leg, true) ||
        unusedTop53(body, t, body, body, leg, leg, mix, mix, false) ||
        unusedTop53(body, t, mix, mix, leg, leg, leg, leg, true) ||
        unusedTop53(body, t, body, body, leg, leg, 0, mix, true) ||
        unusedTop53(body, t, body, 0, leg, leg, mix, mix, true) ||
        unusedTop53(mix, t, body, body, leg, leg, mix, mix, true))
        return 35;
    if (argc == 4 && std::string_view(argv[1]) == "--audit") {
        std::ifstream map(argv[2]), files(argv[3]);
        if (!map || !files)
            return 5;
        std::string line;
        while (std::getline(map, line)) {
            auto p = line.find('|');
            auto key = line.substr(0, p);
            if (p == std::string::npos || !smpx::safe(key))
                return 6;
            paths[key] = line.substr(p + 1);
        }
        while (std::getline(files, line)) {
            Report r;
            auto mask = slots::read(line, &r, resolve);
            std::cout << std::hex << mask << '|' << r.partial << '|' << r.reason << '|' << r.helpers << '|'
                      << r.pending << '|' << r.detail << "|baseOnly53=" << r.baseOnly53 << "\n";
        }
        return 0;
    }
    auto tags = smpx::parse(
        R"(<system><per-triangle-shape name="VirtualGround"><tag>ground</tag></per-triangle-shape><per-vertex-shape name="VB"><tag>body</tag></per-vertex-shape></system>)");
    if (!smpx::helper(tags, "VirtualGround", true) || smpx::helper(tags, "VirtualGround", false) ||
        smpx::helper(tags, "VB", true) || smpx::helper(tags, "VirtualBody", true) ||
        smpx::helper({{"VirtualGround", "cloth"}}, "VirtualGround", true))
        return 7;
    std::string bad = "meshes/../foo.xml";
    auto more = smpx::parse(
        R"(<system><per-vertex-shape name="VirtualBody"><tag>body</tag></per-vertex-shape><per-triangle-shape name="VB"><tag>body</tag><tag>cloth</tag></per-triangle-shape></system>)");
    if (more["VirtualBody"] != "vertex:body" || smpx::helper(more, "VirtualBody", true) ||
        smpx::helper(more, "VB", true))
        return 13;
    auto isolated = smpx::parse(
        R"(<system><per-triangle-shape name="VB"><tag>body</tag><tag>cloth</tag></per-triangle-shape><per-triangle-shape name="VirtualGround"><tag>ground</tag></per-triangle-shape></system>)");
    if (smpx::helper(isolated, "VB", true) || !smpx::helper(isolated, "VirtualGround", true))
        return 15;
    if (setEvidence(body, body | pelvis | leg, body, body, pelvis | leg, pelvis, pelvis, pelvis) != pelvis ||
        setEvidence(body, body | pelvis | leg, body, body, leg, leg, body | leg, body | leg) != leg ||
        setEvidence(body, 0x800114, body, body, leg, leg, body | leg, body | leg) != leg ||
        setEvidence(body, 0x800114, body, body | leg, leg, leg, body | leg, body | leg) ||
        !strictPair(body, 0x800114, 0x114, 0x114, leg, leg, leg, leg, true) ||
        strictPair(body, 0x800114, 0x114, body, leg, leg, leg, leg, true))
        return 14;
    if (smpx::safe(bad) || !smpx::parse("<system>").empty())
        return 8;
    auto duplicate = smpx::parse(
        R"(<system><per-triangle-shape name="VB"><tag>body</tag></per-triangle-shape><per-triangle-shape name="VB"><tag>body</tag></per-triangle-shape></system>)");
    if (smpx::helper(duplicate, "VB", true) ||
        !smpx::parse(
             R"(<!DOCTYPE system [<!ENTITY x "body">]><system><per-triangle-shape name="VB"><tag>&x;</tag></per-triangle-shape></system>)")
             .empty())
        return 9;
    if (candidates(body | leg, leg, 0x114, 0x114) != leg ||
        candidates(body | leg, leg, 4, 0x800004) != 0)
        return 10;
    constexpr U all = body | leg | pelvis;
    constexpr U both = leg | otherLeg;
    if (!dualLeg(both, otherLeg, leg, leg, leg, true) || dualLeg(otherLeg, otherLeg, leg, leg, leg, true) ||
        dualLeg(both, otherLeg, leg, leg, leg, false) || dualLeg(both, otherLeg, leg, 0, leg, true) ||
        dualLeg(both, otherLeg, leg, leg, otherLeg, true) ||
        dualLeg(both, otherLeg, otherLeg, leg, leg, true) || dualLeg(both, both, leg, leg, leg, true))
        return 12;
    constexpr U upper = 0x800114;
    if (!combinedPair(0x114, upper, body | leg, body | leg, leg, leg, leg, leg) ||
        combinedPair(0x114, upper, body, body | leg, leg, leg, leg, leg) ||
        combinedPair(0x114, upper, body | leg, body | leg, leg, leg, leg, 0) ||
        combinedPair(0x114, upper, body | leg, body | leg, leg, otherLeg, leg, leg) ||
        combinedPair(body, upper, body | leg, body | leg, leg, leg, leg, leg))
        return 18;
    if (!releaseExtended(true, 0x114, upper, body, body, leg, leg, leg, leg) ||
        releaseExtended(false, 0x114, upper, body, body, leg, leg, leg, leg) ||
        releaseExtended(true, 0x114, 0x114, body, body, leg, leg, leg, leg) ||
        releaseExtended(true, 0x114, upper, body | leg, body | leg, leg, leg, leg, leg) ||
        releaseExtended(true, 0x114, upper, body, body | leg, leg, leg, leg, leg) ||
        releaseExtended(true, 0x114, upper, body, body, leg, leg, 0, leg) ||
        releaseExtended(true, 0x114, upper, body, body, leg, otherLeg, leg, leg))
        return 17;
    if (!skinOnlyPair(0x114, upper, body, body, leg, leg, leg, leg) ||
        skinOnlyPair(body, upper, body, body, leg, leg, leg, leg) ||
        skinOnlyPair(0x114, upper, body, body | leg, leg, leg, leg, leg) ||
        skinOnlyPair(0x114, upper, body, body, leg, leg, 0, leg) ||
        skinOnlyPair(0x114, upper, body, body, leg, otherLeg, leg, leg) ||
        strictPair(0x114, upper, body, body, leg, leg, leg, leg, true))
        return 16;
    if (!strictPair(body, upper, body, body, leg, leg, leg, leg, true) ||
        strictPair(body, upper, body, body, leg, leg, leg, leg, false) ||
        strictPair(body, upper, body, body | leg, leg, leg, leg, leg, true) ||
        strictPair(body, upper, body, body, leg, leg, 0, leg, true) ||
        strictPair(body, upper, body, body, leg, leg | pelvis, leg, leg, true) ||
        strictPair(body | leg, upper, body, body, leg, leg, leg, leg, true))
        return 11;
    if (candidates(all, all, body, body) != (leg | pelvis) || candidates(all, leg, body, body | leg) ||
        candidates(all, all, 0, body) || candidates(all, leg, body, body) != leg ||
        candidates(all, all, all, body) || candidates(leg, leg, body, body) || slots::read("missing.nif"))
        return 1;
    for (int i = 1; i < argc; i++) {
        Report report;
        auto m = slots::read(argv[i], &report);
        std::cout << argv[i] << " " << std::hex << m << " combined=" << report.combinedBody << " attached=" << report.attachedParts << "\n";
        if (!m)
            return 2;
    }
}

