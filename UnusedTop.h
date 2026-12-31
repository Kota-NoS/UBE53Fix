#pragma once
#include "Audit.h"
#include "Structure.h"
#include "MeshIndex.h"
#include <unordered_map>
namespace unused {
using namespace slots;
using AA = RE::TESObjectARMA;
inline meshindex::Index meshes;
inline std::unordered_map<AA*,meshindex::Paths> paths;
struct LinkPair { AA *first, *second, *ube; };
inline std::unordered_map<RE::TESObjectARMO*,LinkPair> links;
inline std::set<AA *> crossTops;
inline std::unordered_map<RE::TESObjectARMO*,AA*> soloBodies;
inline std::set<AA*> soloAddons;
inline std::unordered_map<AA *, RE::TESObjectARMO *> clothingOwners;
inline std::unordered_map<AA *, U> unusedMasks;
struct Verified {
    AA *part;
    U owner, display;
};
inline std::unordered_map<RE::TESObjectARMO *, Verified> crossParts;
struct Entry {
    std::string file, dir;
    U bits, item{};
    RE::TESFile *origin{};
    bool shared{};
};
inline void release(RE::TESDataHandler *d, RE::TESRace *race, AA *skin, bool apply, bool compat) {
    std::unordered_map<AA *, Entry> entries;
    for (auto *a : d->GetFormArray<AA>()) {
        if (!a || a == skin || a->IsDeleted() || a->race != race || !a->GetFile(0))
            continue;
        U bits = a->GetSlotMask().underlying();
        if (bits & (body | structure::extras | structure::clothingSlot))
            paths.try_emplace(a,a->bipedModels[0].GetModel(),a->bipedModels[1].GetModel());
        if (!(bits & structure::extras) || (!(bits & body) && (bits & ~structure::extras)))
            continue;
        auto m = a->bipedModels[0].GetModel(), f = a->bipedModels[1].GetModel();
        const bool shared = m && *m;
        if (!f || !*f || (shared && audit::normalize(m) != audit::normalize(f)))
            continue;
        auto path = audit::normalize(f);
        if (!audit::safeFile(path) || !path.starts_with("!ube\\") || !path.ends_with("_1.nif") ||
            path.starts_with("!ube\\body\\") || path.starts_with("!ube\\tng\\") ||
            path.starts_with("!ube\\sos_addon\\"))
            continue;
        auto dir = path.substr(0, path.rfind('\\'));
        if (dir != "!ube")
            entries.emplace(a, Entry{path, dir, bits, 0, nullptr, shared});
    }
    // Reject the addon if even one owner differs.
    for (auto *item : d->GetFormArray<RE::TESObjectARMO>()) {
        if (!item || item->IsDeleted())
            continue;
        if (item->armorAddons.size()==2) {
            auto *x=item->armorAddons[0], *y=item->armorAddons[1];
            if (x && y && !x->IsDeleted() && !y->IsDeleted() && (x->race==race)!=(y->race==race)) {
                auto *chosen = x->race==race ? x : y;
                if (paths.contains(chosen)) links.emplace(item,LinkPair{x,y,chosen});
            }
        }
        for (auto *aa : item->armorAddons) {
            auto it = entries.find(aa);
            if (it == entries.end())
                continue;
            auto &e = it->second;
            auto plugin = item->GetFile(0);
            auto mask = item->GetSlotMask().underlying();
            if (!plugin || (e.origin && (e.origin != plugin || e.item != mask)) ||
                ((e.bits & body) ? (mask != body && !(mask == extendedBody && e.bits == (extendedBody | leg)))
                                 : ((mask & ~structure::extras) || (e.bits & ~mask)))) {
                entries.erase(it);
            } else {
                e.origin = plugin;
                e.item = mask;
            }
        }
    }
    std::set<std::string> baseFiles;
    std::unordered_map<std::string, std::pair<U,U>> attachedCounts;
    const bool trial = GetPrivateProfileIntW(L"Fix", L"AttachedBody53", 0, L".\\Data\\SKSE\\Plugins\\UBE53Fix.ini") == 1;
    spdlog::info("attached53 trial={}", trial);
    auto readPair = [&](const std::string &file) {
        const auto r=meshes.get(file,true);
        if (trial && r.lowAttached && r.highAttached)
            attachedCounts.try_emplace(file,r.lowAttached,r.highAttached);
        if (r.singleBase && r.complete()) baseFiles.insert(file);
        return std::pair{r.low,r.high};
    };
    unsigned changed = 0;
    if (compat) {
        std::unordered_multimap<std::string, AA *> parts;
        for (auto &[aa, e] : entries)
            if (e.origin && !(e.bits & body))
                parts.emplace(e.dir, aa);
        for (auto &[aa, a] : entries) {
            if (!a.origin || a.item != body || !(a.bits & body))
                continue;
            auto [first, last] = parts.equal_range(a.dir);
            if (first == last)
                continue;
            auto [low, high] = readPair(a.file);
            U wanted = structure::candidatesFor(a.item, a.bits, low, high);
            if (!wanted)
                continue;
            U seen = 0;
            for (auto it = first; it != last; ++it) {
                auto *part = it->second;
                auto &b = entries.at(part);
                if (a.shared != b.shared || b.origin != a.origin || aa->GetFile(0) != part->GetFile(0) ||
                    !(b.bits & wanted))
                    continue;
                auto [lo, hi] = readPair(b.file);
                auto match = structure::proof(wanted, b.item, b.bits, lo, hi);
                if (match & ~seen)
                    spdlog::debug("proof top={:08X} peer={:08X} slots=[{}] {}", aa->GetFormID(),
                                  part->GetFormID(), audit::numbers(match), b.file);
                seen |= match;
            }
            auto general = structure::confirmed(wanted, seen);
            if (general && !structure::allowTop(a.shared, a.bits, low)) {
                spdlog::debug("structure hold top={:08X} shared={} candidate=[{}] mesh=[{}] {}",
                             aa->GetFormID(), a.shared, audit::numbers(general), audit::numbers(low), a.file);
                continue;
            }
            auto chosen = general;
            if (apply && chosen) {
                using Slot = RE::BGSBipedObjectForm::BipedObjectSlot;
                for (U i = 0; i < 32; ++i)
                    if (chosen & (1u << i))
                        aa->RemoveSlotFromMask(static_cast<Slot>(1u << i));
                ++changed;
            }
        }
    }
    {
        for (auto &[aa, e] : entries) {
            if (!e.origin || e.bits != aa->GetSlotMask().underlying())
                continue;
            if (e.item == body && (e.bits & leg)) {
                auto [lo, hi] = readPair(e.file);
                if (structure::unusedTop(e.item, e.bits, lo, hi))
                    unusedMasks.emplace(aa, e.bits);
            }
            if (structure::crossOwner(e.item, e.bits)) {
                auto [lo, hi] = readPair(e.file);
                const bool eligible = structure::crossTop(e.item, e.bits, lo, hi, baseFiles.contains(e.file));
                if (eligible)
                    crossTops.insert(aa);
            }
        }
        const auto merged = std::count_if(unusedMasks.begin(), unusedMasks.end(),
            [](const auto &entry) { return (entry.second & (extendedBody & ~body)) != 0; });
        spdlog::info("merged32 indexed with forearms or calves={}", merged);
        unsigned multi = 0;
        const bool check52 = GetPrivateProfileIntW(L"Fix", L"Ordinary52", 0,
            L".\\Data\\SKSE\\Plugins\\UBE53Fix.ini") == 1;
        std::unordered_map<AA *,unsigned> uses52;
        if (check52) {
            // The OG V1 query exposes a mask, not a slot-52 form ID. Require unambiguous model ownership.
            for (auto *item : d->GetFormArray<RE::TESObjectARMO>()) {
                if (!item || item->IsDeleted()) continue;
                for (auto *aa : item->armorAddons)
                    if (aa && aa->race == race && aa->GetSlotMask().underlying() == structure::clothingSlot)
                        ++uses52[aa];
            }
        }
        // Inventory use is independent of the legacy startup scan's slot range.
        for (auto *item : d->GetFormArray<RE::TESObjectARMO>()) {
            if (!item || item->IsDeleted() || !item->GetFile(0))
                continue;
            const U owner = item->GetSlotMask().underlying();
            if (owner==body && links.contains(item)) {
                auto *aa=links.at(item).ube;
                const auto mask=aa->GetSlotMask().underlying();
                const auto &models=paths.at(aa);
                if ((mask==body || mask==extendedBody) && (models.male.empty() || models.shared)) {
                    const auto path=audit::normalize(models.female);
                    if (path.starts_with("!ube\\") && !path.starts_with("!ube\\body\\") &&
                        !path.starts_with("!ube\\tng\\") && !path.starts_with("!ube\\sos_addon\\")) {
                        auto pair=meshes.get(path,true);
                        if (structure::soloMesh(owner,mask,pair.low,pair.high,pair.singleBase)) {
                            soloBodies.emplace(item,aa);
                            soloAddons.insert(aa);
                            spdlog::debug("solo32 indexed item={:08X} aa={:08X} {}",item->GetFormID(),aa->GetFormID(),path);
                        }
                    }
                }
            }
            const bool ordinaryCandidate = check52 && owner == structure::clothingSlot;
            if (!ordinaryCandidate && (structure::usage(owner) == structure::Use53::none || (owner & structure::protectedSlots)))
                continue;
            AA *part = nullptr;
            for (auto *a : item->armorAddons) {
                if (!a || a->IsDeleted() || a->race != race)
                    continue;
                if (part && part != a) {
                    part = nullptr;
                    break;
                }
                part = a;
            }
            if (!part || part == skin || !part->GetFile(0))
                continue;
            const U display = part->GetSlotMask().underlying();
            const auto f = part->bipedModels[1].GetModel(), m = part->bipedModels[0].GetModel();
            if (!f || !*f)
                continue;
            auto path = audit::normalize(f);
            if (!audit::safeFile(path) || !path.starts_with("!ube\\") || !path.ends_with("_1.nif") ||
                path.starts_with("!ube\\body\\") || path.starts_with("!ube\\tng\\") ||
                path.starts_with("!ube\\sos_addon\\") || (m && *m && audit::normalize(m) != path))
                continue;
            if (ordinaryCandidate) {
                if (item->armorAddons.size()!=2 || uses52[part]!=1 || display!=owner) continue;
                auto *src = item->armorAddons[0] == part ? item->armorAddons[1] : item->armorAddons[0];
                if (!src || src->IsDeleted() || src->race==race || src->GetFile(0)!=item->GetFile(0)) continue;
                const auto *original = src->bipedModels[1].GetModel();
                if (!original || path != "!ube\\" + audit::normalize(original)) continue;
                const auto pair=meshes.get(path,true);
                const auto sourceMask=src->GetSlotMask().underlying();
                bool plain=false;
                if (sourceMask==owner && !pair.plainShape.empty())
                    plain=pair.matchesPlain(meshes.get(audit::normalize(original),true));
                if (!pair.complete())
                    spdlog::debug("ni52 item={:08X} aa={:08X} src=[{}] pair={} matched={} {}",
                        item->GetFormID(),part->GetFormID(),audit::numbers(sourceMask),!pair.plainShape.empty(),plain,path);
                if (plain || structure::clothing52(owner,sourceMask,display,pair.low,pair.high)) {
                    clothingOwners.emplace(part,item);
                    spdlog::debug("ordinary52 indexed item={:08X} aa={:08X} {}",item->GetFormID(),part->GetFormID(),path);
                }
                continue;
            }
            auto [lo, hi] = readPair(path);
            bool verified = structure::crossPart(owner, display, lo, hi);
            if (auto it = attachedCounts.find(path); it != attachedCounts.end() &&
                structure::attachedPart(owner, display, lo, hi, it->second.first, it->second.second)) {
                verified = true;
                spdlog::debug("attached53 indexed item={:08X} aa={:08X} shapes={} {}", item->GetFormID(),
                             part->GetFormID(), it->second.first, path);
            }
            if (structure::usage(owner) == structure::Use53::multiple) {
                multi += verified;
                spdlog::debug("usage53 multiple item={:08X} owner=[{}] display=[{}] verified={} {}",
                             item->GetFormID(), audit::numbers(owner), audit::numbers(display), verified,
                             path);
            }
            if (verified)
                crossParts.emplace(item, Verified{part, owner, display});
        }
        spdlog::info("ordinary52 enabled={} models={}",check52,clothingOwners.size());
        spdlog::info("usage53 single={} multiple={}", crossParts.size() - multi, multi);
        spdlog::info("cross53 indexed tops={} parts={} apply={}", crossTops.size(), crossParts.size(), apply);
    }
    spdlog::info("compatibility={} startup edits={} meshes={}", compat, changed, meshes.size());
    meshes.finishStartup();
    spdlog::info("cache53 pairs={} sharedPathsChecked={} armorLinks={}",meshes.size(),paths.size(),links.size());
}
} // namespace unused
