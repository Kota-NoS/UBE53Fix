#include <chrono>
#include "Policy.h"
#include "Audit.h"
#include "UnusedTop.h"
#include "Wearers.h"
#include <mutex>
namespace {
using Slot = RE::BGSBipedObjectForm::BipedObjectSlot;
std::atomic<bool> loading{false};
bool apply = false, diagnostics = false;
RE::TESRace *ubeRace{};
RE::TESObjectARMA *skinAA{};
std::atomic<unsigned> generation{};
SKSE::TaskInterface const *tasks{};
ULONGLONG timingNow() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
std::atomic<ULONGLONG> scheduledAt{}, changeAt{};
std::atomic<bool> loadPass{};
PTP_TIMER settle{}, fast{}, early{}, late{}, loadTimer{};
PTP_TIMER retryTimer{};
unsigned completed{};
std::atomic<unsigned> loadEpoch{};
std::atomic<ULONGLONG> loadStart{};
bool loadRecheck = false;

void inspect(RE::BIPOBJECT &obj, RE::TESObjectARMA *aa, bool torso, RE::NiAVObject *root,
             bool normalSkin = false, bool watch = false) {
    const bool belt54 = !torso;
    const char *tag = torso ? "body" : belt54 ? "visual54" : "thigh";
    if (!watch)
        spdlog::debug("{} addon={:08X} expected={:08X} clone={}", tag, obj.addon ? obj.addon->GetFormID() : 0,
                      aa->GetFormID(), bool(obj.partClone));
    if (obj.addon != aa || !obj.partClone)
        return;
    bool found = false;
    RE::BSVisit::TraverseScenegraphGeometries(obj.partClone.get(), [&](RE::BSGeometry *geo) {
        using Control = RE::BSVisit::BSVisitControl;
        if (!geo)
            return Control::kContinue;
        if (!torso && !watch)
            spdlog::debug("thigh geometry={}", geo->name.c_str() ? geo->name.c_str() : "<unnamed>");
        if (torso && !normalSkin && (!geo->name.c_str() || _stricmp(geo->name.c_str(), "BaseShape") != 0))
            return Control::kContinue;
        found = true;
        auto *base = geo->GetGeometryRuntimeData().skinInstance.get();
        auto *skin = base ? netimmerse_cast<RE::BSDismemberSkinInstance *>(base) : nullptr;
        if (!skin) {
            if (!watch)
                spdlog::debug("{} no dismember skin", tag);
            return Control::kContinue;
        }
        auto &data = skin->GetRuntimeData();
        auto *p = data.partitions;
        int n = data.numPartitions;
        if (!p || n < 1 || n > 64)
            return Control::kContinue;
        auto restore = [&](bool owned) {
            return belt54 ? policy::accessory53(p, n, apply, owned)
                          : policy::restore(p, n, torso, apply, owned);
        };
        if (watch && diagnostics)
            spdlog::debug(
                "recheck skin addon={:08X} culled={} hidden53={}", aa->GetFormID(), geo->GetAppCulled(),
                std::any_of(p, p + n, [](const auto &part) { return part.slot == 53 && !part.visible; }));
        // Only search the scene for ownership if a partition needs repair.
        if (!restore(true))
            return Control::kContinue;
        auto refs = skin->GetRefCount();
        auto dump = [&](const char *phase) {
            if (!diagnostics) return;
            std::string bits;
            for (int j = 0; j < n; ++j)
                bits += fmt::format(" {}={}", p[j].slot, int(p[j].visible));
            spdlog::debug("{} {} refs={} culled={}{}", tag, phase, refs, geo->GetAppCulled(), bits);
        };
        dump("before");
        // Overlays can reference the same skin. Verify the player binding instead of
        // assuming a non-unique reference count implies a shared actor.
        unsigned local = 0;
        bool attached = false, bound = skin->rootParent == root;
        RE::BSVisit::TraverseScenegraphObjects(root, [&](RE::NiAVObject *node) {
            bound |= node == skin->rootParent;
            attached |= node == geo;
            return Control::kContinue;
        });
        RE::BSVisit::TraverseScenegraphGeometries(root, [&](RE::BSGeometry *g) {
            attached |= g == geo;
            if (g && g->GetGeometryRuntimeData().skinInstance.get() == skin)
                ++local;
            return Control::kContinue;
        });
        auto allowed = policy::owned(attached, bound, refs, local);
        spdlog::debug("{} attached={} bound={} local={} allowed={}", tag, attached, bound, local, allowed);
        if (restore(allowed)) {
            if (watch)
                spdlog::debug("visual recheck restoring {} 53 addon={:08X}", tag, aa->GetFormID());
            skin->UpdateDismemberPartion(53, true);
            if (data.partitions == p &&
                data.numPartitions == n)
            {
                const bool ok = std::none_of(p, p + n, [](const auto &v) { return v.slot == 53 && !v.visible; });
                spdlog::log(ok ? spdlog::level::debug : spdlog::level::warn,
                    "{} restore addon={:08X} visible={}", belt54 ? "visual54" : "skin53", aa->GetFormID(), ok);
            }
            if (data.partitions == p && data.numPartitions == n)
                dump("after");
        }
        return Control::kContinue;
    });
    if (!watch && !found)
        spdlog::debug("{} shape missing", tag);
}

using AA = RE::TESObjectARMA;
using Armor = RE::TESObjectARMO;
RE::BGSKeyword *tgw{};
Armor *cover53{};
AA *coverAddon{};
AA *uber52{};
AA *official52{}, *officialMale52{};
Armor *male52{}, *blankOwner{}; AA *blankAA{};
bool maleEnabled{};
bool sharedClothing(AA *a) {
    if (!a || a->IsDeleted() || a->race != ubeRace) return false;
    auto m = a->bipedModels[0].GetModel(), f = a->bipedModels[1].GetModel();
    if (auto it=unused::paths.find(a); it!=unused::paths.end() && it->second.matches(m,f))
        return it->second.shared;
    return m && *m && f && *f && audit::normalize(m)==audit::normalize(f);
}
Armor *female52{}, *tngCover52{};
bool unresolved = false;
bool supportedRace(RE::TESRace *race) {
    return race && skinAA &&
           (race == skinAA->race || std::find(skinAA->additionalRaces.begin(), skinAA->additionalRaces.end(),
                                              race) != skinAA->additionalRaces.end());
}
struct ModelFacts { std::string raw; meshindex::Facts facts; };
std::unordered_map<AA *, ModelFacts> bySex[2];
// The slot mask may change during a live correction. Cache only mesh evidence.
unsigned classify(AA *aa, bool male) {
    auto &shapes = bySex[male ? 0 : 1];
    if (!aa || aa->race != ubeRace || !ubeRace)
        return 0;
    auto *model = aa->bipedModels[male ? 0 : 1].GetModel();
    if (!model || !*model)
        return 0;
    const auto mask=aa->GetSlotMask().underlying();
    if (auto it = shapes.find(aa); it != shapes.end() && it->second.raw==model)
        return it->second.facts.role(mask,unused::crossTops.contains(aa));
    auto f = audit::normalize(model);
    if (!audit::safeFile(f) || !f.starts_with("!ube\\") || !f.ends_with("_1.nif") ||
        f.starts_with("!ube\\sos_addon\\") || f.starts_with("!ube\\tng\\"))
        return 0;
    auto &index=unused::meshes;
    const auto facts=index.get(f,false);
    shapes.insert_or_assign(aa,ModelFacts{model,facts});
    const auto result=facts.role(mask,unused::crossTops.contains(aa));
    if (diagnostics)
        spdlog::debug("cache53 runtime reusedPairs={} fallbackPairs={}",index.reused,index.fallback);
    spdlog::debug("model aa={:08X} role={} low={:X} high={:X} {}", aa->GetFormID(), result, facts.low, facts.high, f);
    return result;
}
bool linked(Armor *a, AA *aa) {
    return a && aa && std::find(a->armorAddons.begin(), a->armorAddons.end(), aa) != a->armorAddons.end();
}
bool corresponding54(Armor *item, AA *aa, bool male) {
    if (!linked(item, aa) || item->armorAddons.size() != 2 || aa->race != ubeRace)
        return false;
    auto *base = item->armorAddons[0] == aa ? item->armorAddons[1] : item->armorAddons[0];
    if (!base || base->IsDeleted() || base->race == ubeRace || !item->GetFile(0) ||
        base->GetFile(0) != item->GetFile(0) || base->GetSlotMask().underlying() != slots::leg)
        return false;
    auto *original = base->bipedModels[male ? 0 : 1].GetModel();
    auto *model = aa->bipedModels[male ? 0 : 1].GetModel();
    return original && *original && model &&
           audit::normalize(model) == "!ube\\" + audit::normalize(original) && classify(aa,male) == 3;
}
void schedule(bool afterLoad = false, bool internal = false);
using LookQuery = unsigned(*)(unsigned*, void(*)() noexcept) noexcept;
LookQuery ogLook{};
using FollowerQuery = unsigned(*)(unsigned,unsigned*,void(*)(unsigned) noexcept) noexcept;
FollowerQuery followerLook{};
std::atomic<unsigned> ogRefresh{};
void visualChanged() noexcept {
    if (!loading) {
        ++ogRefresh;
        schedule();
    }
}
// Only static, indexed addon records are retained. Resolve the player's 3D on each pass.
wearers::Table<AA*> owners;
struct LivePair {
    AA *top{};
    AA *part{};
    unsigned original{};
    unsigned bit{slots::leg};
    void revert() {
        if (!top)
            return;
        if (!owners.last(top)) {
            spdlog::debug("shared53 retained top={:08X}",top->GetFormID());
            *this={};
            return;
        }
        const auto current = top->GetSlotMask().underlying();
        if (structure::ownsChange(original,current,bit))
            top->AddSlotToMask(static_cast<Slot>(bit));
        const bool ok = top->GetSlotMask().underlying() == original;
        spdlog::log(ok ? spdlog::level::debug : spdlog::level::warn,
                    "cross53 end top={:08X} restored={} original={:08X} observed={:08X} bit={:08X}",
                    top->GetFormID(), ok, original, current, bit);
        *this = {};
    }
} playerPair;
void queueFollower(RE::Actor* actor);
void again(RE::Actor* actor) {
    if (actor==RE::PlayerCharacter::GetSingleton()) schedule(false,true);
    else queueFollower(actor);
}
AA *onlyUBE(Armor *item) {
    if (item && item->armorAddons.size()==2) {
        if (auto it=unused::links.find(item); it!=unused::links.end()) {
            const auto &link=it->second;
            if (item->armorAddons[0]==link.first && item->armorAddons[1]==link.second &&
                !link.ube->IsDeleted() && link.ube->race==ubeRace &&
                (link.ube==link.first ? link.second : link.first)->race!=ubeRace)
                return link.ube;
        }
    }
    AA *result = nullptr;
    if (item)
        for (auto aa : item->armorAddons) {
            if (!aa || aa->IsDeleted() || aa->race != ubeRace)
                continue;
            if (result && result != aa)
                return nullptr;
            result = aa;
        }
    return result;
}
bool updateCross(RE::Actor *pc, LivePair &livePair, Armor *body, Armor *leg, RE::BIPOBJECT &chest, RE::BIPOBJECT &right,
                 bool protect, bool allowStart, unsigned display, bool visible, bool ogStaged, unsigned reservedBit) {
    using namespace structure;
    if (livePair.top && !ownsChange(livePair.original, livePair.top->GetSlotMask().underlying(), livePair.bit)) {
        // Another writer changed or restored the mask. Never assume we still own it.
        livePair.revert();
        return true;
    }
    AA *top = onlyUBE(body);
    AA *part = onlyUBE(leg);
    const unsigned bit = reservedBit ? reservedBit : slots::leg;
    const bool same = livePair.top == top && livePair.part == part && livePair.bit == bit;
    const bool aux = reservedBit != 0;
    const auto currentMask=top ? top->GetSlotMask().underlying() : 0u;
    const auto sharedMask=top ? owners.original(top,bit,currentMask) : 0u;
    const bool spare = aux && top && part && !protect && chest.addon == top &&
        body->GetSlotMask().underlying() == slots::body &&
        unused::unusedMasks.contains(top) &&
        (same ? undoUnused(unused::unusedMasks.at(top),top->GetSlotMask().underlying(),bit)
              : (sharedMask ? sharedMask : currentMask) == unused::unusedMasks.at(top));
    const bool valid = aux ? spare : !protect && top && part && chest.addon == top && unused::crossTops.contains(top) && (display & slots::leg) &&
                       crossOwner(body->GetSlotMask().underlying(),
                                  sharedMask ? sharedMask : currentMask);
    const bool blocked = valid && topBlocks53(aux ? slots::leg : display, visible, chest.addon == top && right.addon == top,
                                                bool(right.partClone), ogStaged) && chest.partClone &&
                         !chest.partClone->GetAppCulled() &&
                         top->GetSlotMask().any(static_cast<Slot>(bit));
    auto *process = pc->GetActorRuntimeData().currentProcess;
    const bool join = !livePair.top && sharedMask && valid && chest.partClone &&
        !chest.partClone->GetAppCulled() && (visible || right.addon==top);
    const bool safe = (blocked || join) && allowStart && process && process->middleHigh && !pc->IsOnMount() &&
                      !pc->IsInKillMove() && !pc->IsInRagdollState() && !pc->IsDead();
    if (diagnostics && ogStaged && blocked && allowStart)
        spdlog::debug("OG53 blocked top={:08X} wanted={:08X} clone={} safe={}",
                     top->GetFormID(), part->GetFormID(), bool(right.partClone), safe);
    if (join && (visible || safe)) {
        if (!owners.take(top,sharedMask,bit)) return true;
        livePair={top,part,sharedMask,bit};
        spdlog::debug("shared53 joined actor={:08X} top={:08X}",pc->GetFormID(),top->GetFormID());
        if (visible) return false;
        process->Set3DUpdateFlag(RE::RESET_3D_FLAGS::kModel);
        process->Set3DUpdateFlag(RE::RESET_3D_FLAGS::kSkin);
        pc->Update3DModel();
        again(pc);
        return true;
    }
    auto action = crossAction(livePair.top != nullptr, same, valid, blocked, safe);
    if (action == CrossAction::release) {
        livePair.revert();
        // Re-evaluate a direct transition from one cross-mod pair to another.
        if (valid || aux)
            again(pc);
        return false;
    }
    if (diagnostics && action == CrossAction::keep) {
        const auto current = top->GetSlotMask().underlying();
        spdlog::debug("cross53 state={} topMask=[{}] expected={:08X} owner={:08X}",
                      crossStatus(livePair.original, current, right.addon == part, bool(right.partClone),
                                  right.partClone && right.partClone->GetAppCulled(), bit),
                      audit::numbers(current), part->GetFormID(), right.addon ? right.addon->GetFormID() : 0);
    }
    if (action != CrossAction::acquire)
        return false;
    auto bits = top->GetSlotMask().underlying();
    if (!aux && bits != (slots::body | slots::leg) && bits != (slots::extendedBody | slots::leg))
        return false;
    spdlog::debug("cross53 begin apply={} top={:08X} part={:08X} body={:08X} leg={:08X}", apply,
                 top->GetFormID(), part->GetFormID(), body->GetFormID(), leg->GetFormID());
    if (!apply)
        return false;
    if (owners.busy(top) || !owners.take(top,bits,bit)) return false;
    livePair = {top, part, bits, bit};
    top->RemoveSlotFromMask(static_cast<Slot>(bit));
    const auto after = top->GetSlotMask().underlying();
    if (!(aux ? undoUnused(bits,after,bit) : restoreCrossMask(bits, after))) {
        spdlog::warn("cross53 skipped refresh: unexpected mask before=[{}] after=[{}]", audit::numbers(bits),
                     audit::numbers(after));
        livePair.revert();
        return true;
    }
    // Updating an ARMA mask alone doesn't flag the actor's cached model as dirty.
    process->Set3DUpdateFlag(RE::RESET_3D_FLAGS::kModel);
    process->Set3DUpdateFlag(RE::RESET_3D_FLAGS::kSkin);
    if (diagnostics) spdlog::debug("cross53 refresh model+skin before=[{}] after=[{}]", audit::numbers(bits),
                 audit::numbers(after));
    // One refresh on entry only. Do not touch the old model after this point.
    pc->Update3DModel();
    again(pc);
    return true;
}
void checkActor(RE::Actor *pc, LivePair &livePair, const char *phase, bool retry, bool allowStart);
void check(unsigned seq, const char *phase, bool loadCheck, bool retry = false) {
    if (loading || seq != (loadCheck ? loadEpoch.load() : generation.load()))
        return;
    auto *pc = RE::PlayerCharacter::GetSingleton();
    const auto now = timingNow();
    const auto start = scheduledAt.load();
    const auto age = now >= start ? now-start : 0;
    const bool first = std::string_view(phase) == "fast";
    const bool allowStart = policy::mayStart(first, loadPass.load(), age);
    if (!loadCheck && age < (loadPass.load() ? (first ? 50u : 240u) : 16u)) return;
    if (!retry && diagnostics) {
        const auto changed = changeAt.load();
        spdlog::debug("timing53 phase={} generation={} age={}ms sinceEvent={}ms startAllowed={}",
                      phase, seq, age, now>=changed ? now-changed : 0, allowStart);
    }
    checkActor(pc,playerPair,phase,retry,allowStart);
}
// A true slot-54 garment never needs the separate 53-on-54 accessory fix.
// Verify the live addon and both weights only for a potential solo torso.
bool independentLeft(Armor *item, const RE::BIPOBJECT &left) {
    auto *aa=left.addon;
    if (!item || item->IsDeleted() || !aa || aa!=onlyUBE(item) || !linked(item,aa) ||
        item->GetSlotMask().underlying()!=slots::otherLeg ||
        aa->GetSlotMask().underlying()!=slots::otherLeg || !left.partClone ||
        left.partClone->GetAppCulled()) return false;
    auto it=unused::paths.find(aa);
    if (it==unused::paths.end() || !it->second.matches(aa->bipedModels[0].GetModel(),
                                                       aa->bipedModels[1].GetModel())) return false;
    const auto path=audit::normalize(it->second.female);
    if (!path.starts_with("!ube\\") || path.starts_with("!ube\\body\\") ||
        path.starts_with("!ube\\tng\\") || path.starts_with("!ube\\sos_addon\\")) return false;
    const auto pair=unused::meshes.get(path,false);
    return structure::independent54(item->GetSlotMask().underlying(),aa->GetSlotMask().underlying(),
                                    pair.low,pair.high);
}
void checkActor(RE::Actor *pc, LivePair &livePair, const char *phase, bool retry, bool allowStart) {
    const bool player=pc==RE::PlayerCharacter::GetSingleton();
    if (!pc || !pc->GetActorBase()) { livePair.revert(); return; }
    const auto sex = pc->GetActorBase()->GetSex();
    const bool male = sex == RE::SEX::kMale;
    if (!policy::supported(sex == RE::SEX::kFemale, supportedRace(pc->GetRace()), male && maleEnabled)) {
        livePair.revert();
        return;
    }
    if (!pc->Get3D(false))
        return;
    auto b = pc->GetBiped(false);
    if (!b)
        return;
    auto &chest = b->objects[RE::BIPED_OBJECTS::kBody];
    const auto candidate=unused::soloBodies.find(chest.item ? chest.item->As<Armor>() : nullptr);
    const bool solo32=candidate!=unused::soloBodies.end() && candidate->second==chest.addon;
    if (retry && !unused::soloAddons.contains(chest.addon) && chest.addon != skinAA && !livePair.top && !unused::crossTops.contains(chest.addon) && !unused::unusedMasks.contains(chest.addon))
        return;
    auto &right = b->objects[RE::BIPED_OBJECTS::kModLegRight];
    auto *leg = pc->GetWornArmor(Slot::kModLegRight);
    unsigned look[4]{};
    const unsigned status = wearers::readLook(player,pc->GetFormID(),look,ogLook,followerLook);
    auto *worn54 = !status ? pc->GetWornArmor(Slot::kModLegLeft) : nullptr;
    auto &obj52 = b->objects[RE::BIPED_OBJECTS::kModPelvisSecondary];
    const bool femaleBlankAA = !male && blankAA && obj52.addon==blankAA;
    // After a release the next scheduled pass has no live pair, even if the skin is still hidden.
    const bool soloCandidate = femaleBlankAA && policy::soloCandidate(femaleBlankAA,status,leg!=nullptr,
        !right.addon || right.addon==chest.addon,unused::crossTops.contains(chest.addon));
    if (!diagnostics && !solo32 && !soloCandidate && policy::idle(livePair.top != nullptr, status, leg != nullptr, worn54 != nullptr))
        return;
    auto *body = pc->GetWornArmor(Slot::kBody);
    auto *pelvis = pc->GetWornArmor(Slot::kModPelvisSecondary);
    bool special = tgw && pc->HasKeyword(tgw);
    const bool official = (cover53 && leg == cover53) || (coverAddon && right.addon == coverAddon);
    const bool model52 = bool(obj52.partClone);
    auto &left = b->objects[RE::BIPED_OBJECTS::kModLegLeft];
    const bool safe54=!worn54 || (solo32 && !male && independentLeft(worn54,left));
    if (diagnostics && solo32 && worn54 && !retry)
        spdlog::debug("solo32 worn54={:08X} independent54={}",worn54->GetFormID(),safe54);
    if (solo32 && !leg && !status && !livePair.top && !male) {
        auto *aa=chest.addon;
        const auto mask=aa->GetSlotMask().underlying();
        const bool empty52=!pelvis && !obj52.addon && !model52 && !special;
        const bool verifiedBlank=(femaleBlankAA || (officialMale52 && obj52.addon==officialMale52)) &&
            (!pelvis || (blankOwner && pelvis==blankOwner && femaleBlankAA)) &&
            obj52.addon->GetSlotMask().underlying()==structure::clothingSlot &&
            audit::emptyFemaleOverlay(true,true,obj52.addon->bipedModels[1].GetModel());
        const bool ok=policy::soloSafe(sex==RE::SEX::kFemale,status,right.addon || right.partClone,
            empty52 || verifiedBlank,unresolved,official || !safe54) &&
            candidate->first==body && linked(body,aa) && body->GetSlotMask().underlying()==slots::body &&
            (mask==slots::body || mask==slots::extendedBody) &&
            unused::paths.at(aa).matches(aa->bipedModels[0].GetModel(),aa->bipedModels[1].GetModel()) &&
            chest.partClone && !chest.partClone->GetAppCulled();
        if (diagnostics) spdlog::debug("solo32 aa={:08X} empty52={} blank={} ok={} phase={}",aa->GetFormID(),empty52,verifiedBlank,ok,phase);
        if (ok) { inspect(chest,aa,true,pc->Get3D(false),false,retry); return; }
    }
    if (diagnostics && male && !retry)
        spdlog::debug("male53 {} chestAA={:08X} aa52={:08X} aa53={:08X} clone53={} cover={}",phase,
            chest.addon ? chest.addon->GetFormID():0,obj52.addon ? obj52.addon->GetFormID():0,
            right.addon ? right.addon->GetFormID():0,bool(right.partClone),official);
    auto *sexAA = male ? officialMale52 : official52;
    const bool known52 = !male && uber52 && obj52.addon == uber52 &&
        uber52->GetSlotMask().underlying() == (1u<<22);
    const bool officialModel = sexAA && obj52.addon == sexAA &&
        sexAA->GetSlotMask().underlying() == (1u<<22);
    const bool allowedOwner = pelvis && (pelvis == (male ? male52 : female52) || pelvis == tngCover52) &&
        pelvis->GetSlotMask().underlying() == (1u<<22);
    const bool officialOnly = policy::officialClothes(officialModel, model52, pelvis != nullptr,
                                                       allowedOwner, official, unresolved);
    const bool staged52 = status==1 && (look[3] & structure::clothingSlot);
    auto entry52 = unused::clothingOwners.find(obj52.addon);
    auto *garment = entry52==unused::clothingOwners.end() ? nullptr : entry52->second;
    const bool indexed = garment && (!male || sharedClothing(obj52.addon)) && !garment->IsDeleted() && !obj52.addon->IsDeleted() &&
        garment->GetSlotMask().underlying()==structure::clothingSlot &&
        obj52.addon->GetSlotMask().underlying()==structure::clothingSlot &&
        linked(garment,obj52.addon) && !known52 && !officialModel;
    const bool ordinary = policy::normal52(indexed,model52 && !obj52.partClone->GetAppCulled(),
        garment==pelvis, staged52, official, unresolved);
    // A visible garment may replace a real TNG part in OG. Do not force skin in that case.
    const bool layeredTng = ordinary && (special || allowedOwner || (pelvis && pelvis!=garment &&
        !unused::clothingOwners.contains(onlyUBE(pelvis))));
    if (diagnostics && !retry && (model52 || staged52 || pelvis))
        spdlog::debug("ordinary52 item={:08X} staged={} matched={} skipSkin={}",
                      garment ? garment->GetFormID():0,staged52,ordinary,layeredTng);
    const bool clothes = layeredTng || officialOnly ||
        policy::clothingOnly(known52, model52, pelvis != nullptr, official, unresolved);
    if (diagnostics && !retry && sexAA && (officialModel || special || official || pelvis))
        spdlog::debug("official52 match={} worn={:08X} allowed={} cover53={} clothesOnly={}",
                      officialModel, pelvis ? pelvis->GetFormID() : 0, allowedOwner, official, officialOnly);
    // The empty TNG cover hides the addon. Preserve it while restoring the torso's own skin.
    const bool blank = policy::blank52(male,blankAA && obj52.addon==blankAA &&
        blankAA->GetSlotMask().underlying()==structure::clothingSlot,
        blankOwner && pelvis==blankOwner && linked(pelvis,blankAA) &&
        pelvis->GetSlotMask().underlying()==structure::clothingSlot,model52,official,special,unresolved,
        !male && special && blankAA && obj52.addon==blankAA && official52 &&
        blankAA->bipedModels[1].GetModel() &&
        audit::normalize(blankAA->bipedModels[1].GetModel())==R"(actors\character\character assets\tng\f_blank.nif)",
        femaleBlankAA && special && status==0 && body && linked(body,chest.addon) &&
        (soloCandidate || (leg && body!=leg && unused::crossParts.contains(leg) && unused::crossTops.contains(chest.addon))));
    if (diagnostics && !retry && blankAA && obj52.addon==blankAA)
        spdlog::debug("blank52 active={} phase={} male={} body={:08X} leg={:08X} owner53={:08X} cover53={} OG={}",
            blank,phase,male,body ? body->GetFormID():0,leg ? leg->GetFormID():0,
            right.addon ? right.addon->GetFormID():0,official,status);
    bool overlayBlank = false;
    if (status == 1 && !male && pelvis && obj52.addon) {
        // UBE_TNG_Addon 901 uses a real male model but a blank female model.
        // Check the active sex's path only for the two verified records.
        const bool addonBlank = audit::emptyFemaleOverlay(!male,
            femaleBlankAA || obj52.addon == officialMale52, obj52.addon->bipedModels[1].GetModel());
        auto* realAA = onlyUBE(pelvis);
        const auto owner = unused::clothingOwners.find(realAA);
        const bool verified = realAA && owner != unused::clothingOwners.end() && owner->second == pelvis &&
            !pelvis->IsDeleted() && pelvis->GetSlotMask().underlying() == structure::clothingSlot &&
            realAA->GetSlotMask().underlying() == structure::clothingSlot &&
            obj52.addon->GetSlotMask().underlying() == structure::clothingSlot;
        // A full OG overlay can hide both real lower garments while retaining
        // their item IDs. Only accept a verified visual torso and vacant 53.
        bool soloLook=false;
        if (look[0] && !look[1] && verified && addonBlank && !model52) {
            auto *visual=RE::TESForm::LookupByID<Armor>(look[0]);
            auto it=unused::soloBodies.find(visual);
            const bool matched=visual && !visual->IsDeleted() && it!=unused::soloBodies.end() &&
                it->second==chest.addon && linked(visual,chest.addon) &&
                visual->GetSlotMask().underlying()==slots::body;
            soloLook=policy::soloOverlay52(look[2],look[3],matched,look[1]!=0,
                !right.addon && !right.partClone,special);
        }
        overlayBlank = policy::overlayBlank52(status, soloLook || (look[0] && look[1] && look[0]!=look[1]),
            staged52, addonBlank, verified, model52, official, unresolved);
        if (diagnostics && !retry)
            spdlog::debug("overlayBlank52 accepted={} worn={:08X} indexed={} clone={} mask={:08X} visual={:08X}/{:08X} aa={:08X} blank={}",
                overlayBlank, pelvis->GetFormID(), verified, model52, look[3], look[0], look[1],
                obj52.addon->GetFormID(), addonBlank);
    }
    const bool protect = !overlayBlank && !blank && !ordinary && !clothes && policy::protectedActor(unresolved, special, pelvis != nullptr,
                                                           model52 || known52 || officialModel, official);
    if (diagnostics && !retry && (model52 || known52 || pelvis || special))
        spdlog::debug("TNG52 aa={:08X} model={} worn={} clothingOnly={} protected={} TGW={}",
            obj52.addon ? obj52.addon->GetFormID() : 0,model52,pelvis!=nullptr,clothes,protect,special);
    if (protect) {
        livePair.revert();
        if (!retry)
            spdlog::debug("protected TGW={} slot52={} cover={}", special, pelvis != nullptr, official);
        return;
    }
    if (policy::unsafeLook(status, look[3],ordinary)) {
        livePair.revert();
        if (!retry) spdlog::debug("OG53 protected status={} mask={:08X}",status,look[3]);
        return;
    }
    auto *realBody = body;
    auto *realLeg = leg;
    if (status == 1) {
        bool invalid = false;
        auto resolve = [&](Armor *worn, unsigned staged, unsigned slot) -> Armor* {
            auto id = policy::visual(staged, worn ? worn->GetFormID() : 0,
                                      worn ? worn->GetSlotMask().underlying() : 0, look[2]);
            if (!id) return nullptr;
            auto *item = RE::TESForm::LookupByID<Armor>(id);
            if (!item || item->IsDeleted() || !(item->GetSlotMask().underlying() & slot))
                invalid = true;
            return item;
        };
        body = resolve(body,look[0],slots::body);
        leg = resolve(leg,look[1],slots::leg);
        if (invalid || (cover53 && leg == cover53)) {
            livePair.revert();
            return;
        }
    }
    if (diagnostics && player && ogLook && !retry) {
        auto form = [](Armor* a) { return a ? a->GetFormID() : 0u; };
        spdlog::debug("OG53 seq={} {} active={} real={:08X}/{:08X} visual={:08X}/{:08X} scope={:08X}",
                      ogRefresh.load(), phase, status, form(realBody), form(realLeg), form(body), form(leg), look[2]);
    }
    if (male) {
        auto *top = onlyUBE(body);
        auto *part = onlyUBE(leg);
        const bool sameTop = top && top == chest.addon && sharedClothing(top);
        const bool sameLeg = sharedClothing(part);
        if (!policy::malePair(body != nullptr,sameTop,leg != nullptr,sameLeg) ||
            (!body && chest.addon != skinAA)) {
            if (!retry) spdlog::debug("male53 skip body={:08X} sharedTop={} sharedLeg={} nakedSkin={}",
                body ? body->GetFormID():0,sameTop,sameLeg,chest.addon==skinAA);
            livePair.revert();
            return;
        }
    }
    const bool wasActive = livePair.top && livePair.top == chest.addon;
    const unsigned owner = leg && leg != body ? leg->GetSlotMask().underlying() : 0;
    const auto use = structure::usage(owner);
    unsigned display = 0;
    bool visible = false;
    if (!protect && use != structure::Use53::none) {
        auto it = unused::crossParts.find(leg);
        if (it != unused::crossParts.end()) {
            auto &v = it->second;
            if (v.owner == owner && v.part == onlyUBE(leg) &&
                v.display == v.part->GetSlotMask().underlying()) {
                display = v.display;
                for (unsigned i = 0; i < 32; ++i) {
                    if (!(display & (1u << i)))
                        continue;
                    auto &obj = b->objects[i];
                    if (obj.addon == v.part && obj.partClone && !obj.partClone->GetAppCulled()) {
                        visible = true;
                        break;
                    }
                }
            }
        }
        if (!retry && diagnostics)
            spdlog::debug("usage53 {} kind={} owner=[{}] verifiedDisplay=[{}] visible={}", phase,
                          use == structure::Use53::single ? "single" : "multiple", audit::numbers(owner),
                          audit::numbers(display), visible);
    }
    unsigned auxBit = 0;
    if (auto found = unused::unusedMasks.find(chest.addon); found != unused::unusedMasks.end())
        auxBit = structure::reservedDisplay(found->second,owner,display);
    auto *targetSlot = &right;
    if (auxBit) {
        unsigned index=0;
        while ((1u<<index) != auxBit) ++index;
        targetSlot = &b->objects[index];
        if (!retry) spdlog::debug("reserved display={} ownerAA={:08X} visible={}", index+30,
                                  targetSlot->addon ? targetSlot->addon->GetFormID() : 0, visible);
    }
    if ((livePair.top || auxBit || unused::crossTops.contains(chest.addon)) &&
        updateCross(pc, livePair, body, leg, chest, *targetSlot, protect, allowStart, display,
                    visible, status == 1 && look[0] && look[1], auxBit))
        return;
    // Leave skin partitions and any accessory repairs entirely to TNG.
    if (clothes) {
        if (!retry) spdlog::debug("TNG52 skip skin display={:08X} visible={} owner53={:08X}",
                                  display,visible,right.addon ? right.addon->GetFormID() : 0);
        return;
    }
    // OG restores the real item pointer after drawing. Match the resolved visual
    // armor to the attached addon, leaving the underlying outfit untouched.
    if (sex==RE::SEX::kFemale && body && (status==1 || leg || ordinary) &&
        !livePair.top && safe54 && !official && !unresolved && !special) {
        const auto it=unused::soloBodies.find(body);
        auto *aa=chest.addon;
        if (it!=unused::soloBodies.end() && it->second==aa && linked(body,aa) &&
            !body->IsDeleted() && !aa->IsDeleted() && body->GetSlotMask().underlying()==slots::body) {
            const auto mask=aa->GetSlotMask().underlying();
            const bool blankModel=(femaleBlankAA || (officialMale52 && obj52.addon==officialMale52)) &&
                obj52.addon->GetSlotMask().underlying()==structure::clothingSlot &&
                audit::emptyFemaleOverlay(true,true,obj52.addon->bipedModels[1].GetModel());
            const bool safe52=ordinary || overlayBlank || (!pelvis && !model52 && (!obj52.addon || blankModel));
            const bool verified53=leg && owner==slots::leg && display==slots::leg && visible &&
                right.addon && right.addon==onlyUBE(leg) && !leg->IsDeleted();
            const bool ok=policy::visualSolo(status,look[0]==body->GetFormID(),leg!=nullptr,
                !right.addon && !right.partClone,verified53,safe52) &&
                (mask==slots::body || mask==slots::extendedBody) &&
                unused::paths.at(aa).matches(aa->bipedModels[0].GetModel(),aa->bipedModels[1].GetModel()) &&
                chest.partClone && !chest.partClone->GetAppCulled();
            if (diagnostics) spdlog::debug("visual32 OG={} body={:08X} aa={:08X} safe52={} verified53={} ok={} phase={}",
                status,body->GetFormID(),aa->GetFormID(),safe52,verified53,ok,phase);
            if (ok) { inspect(chest,aa,true,pc->Get3D(false),false,retry); return; }
        }
    }
    const bool fix54 = !status && worn54 &&
                       policy::slot54Candidate(worn54->GetSlotMask().underlying(), worn54 == leg, protect,
                                               linked(worn54, left.addon), bool(left.partClone)) &&
                       (!male || sharedClothing(left.addon)) && corresponding54(worn54, left.addon,male);
    if (worn54 && !retry)
        spdlog::debug("{} worn54={:08X} eligible54={} guarded={}", phase, worn54->GetFormID(), fix54,
                      protect);
    if (fix54 && !retry)
        inspect(left, left.addon, false, pc->Get3D(false));
    bool distinct = use != structure::Use53::none;
    bool target = false, accessory = false;
    if (distinct && !protect) {
        accessory = visible || (fix54 && worn54 == leg) ||
                    (use == structure::Use53::single && linked(leg, right.addon) && right.partClone &&
                     !right.partClone->GetAppCulled() && classify(right.addon,male) == 1);
        target = accessory && chest.partClone && !chest.partClone->GetAppCulled() &&
                 (body ? linked(body, chest.addon) : chest.addon == skinAA) && classify(chest.addon,male) == 2;
    }
    auto decision = policy::conflict(distinct, protect, accessory, target);
    auto id = [](auto *p) { return p ? p->GetFormID() : 0u; };
    const char *state = decision == policy::Decision::Ready       ? "eligible"
                        : decision == policy::Decision::Idle      ? "idle"
                        : decision == policy::Decision::Protected ? "protected"
                                                                  : "review";
    spdlog::debug("{} {} body={:08X} torsoAA={:08X} worn53={:08X} legAA={:08X} clone={} slot52={:08X} TGW={} "
                  "guarded={}",
                  phase, state, id(body), id(chest.addon), id(leg), id(right.addon), bool(right.partClone),
                  id(pelvis), special, protect);
    const bool blankSolo = blank && soloCandidate;
    const bool yielded = wasActive || (livePair.top && livePair.top == chest.addon);
    // The released torso can lose its own skin even when the accessory is removed.
    const bool solo = (yielded || blankSolo) && !protect && !leg && linked(body, chest.addon) && chest.partClone &&
                      !chest.partClone->GetAppCulled() && classify(chest.addon,male) == 2;
    if (diagnostics && blankSolo)
        spdlog::debug("blank52 solo phase={} inspect={} released={} actor={:08X}",phase,solo,wasActive,pc->GetFormID());
    const bool refreshing = livePair.top && livePair.top == chest.addon && !protect &&
                            linked(body, chest.addon) && chest.partClone &&
                            !chest.partClone->GetAppCulled() && classify(chest.addon,male) == 2;
    if (decision == policy::Decision::Ready || solo || refreshing)
        inspect(chest, chest.addon, true, pc->Get3D(false),
                !yielded && !blankSolo && !(visible && use == structure::Use53::multiple), retry);
}
void armOnce(PTP_TIMER timer, unsigned ms) {
    LARGE_INTEGER t{};
    t.QuadPart = -10000LL * ms;
    FILETIME ft{t.LowPart, static_cast<DWORD>(t.HighPart)};
    SetThreadpoolTimer(timer, &ft, 0, 0);
}
// Bounded follow-ups, not a polling loop. State is owned by SKSE game-thread tasks.
PTP_TIMER followerTimer{};
struct FollowerState {
    RE::ActorHandle handle;
    LivePair pair;
    ULONGLONG due{};
    unsigned pass{};
};
std::map<RE::FormID,FollowerState> followers;
// Unload notifications may arrive after the actor reference stops resolving.
std::mutex trackedLock;
std::set<RE::FormID> tracked;
bool trackedActor(RE::FormID id) {
    std::lock_guard lock(trackedLock);
    return tracked.contains(id);
}
void forget(RE::FormID id) {
    std::lock_guard lock(trackedLock);
    tracked.erase(id);
}
void armFollower() {
    ULONGLONG earliest=0;
    for (const auto &[id,s]:followers)
        if (s.due && (!earliest || s.due<earliest)) earliest=s.due;
    if (!earliest) return;
    auto now=timingNow();
    armOnce(followerTimer,earliest>now ? static_cast<unsigned>(earliest-now) : 1u);
}
void queueFollower(RE::Actor *a) {
    if (!followerTimer || loading || !a || a==RE::PlayerCharacter::GetSingleton()) return;
    auto id=a->GetFormID();
    if (!a->IsPlayerTeammate() || !supportedRace(a->GetRace())) {
        if(auto it=followers.find(id);it!=followers.end()){
            it->second.pair.revert();
            forget(id);
            followers.erase(it);
        }
        return;
    }
    auto &s=followers[id];
    { std::lock_guard lock(trackedLock); tracked.insert(id); }
    auto h=a->GetHandle();
    if (s.handle.get().get()!=a) s.pair.revert();
    s.handle=h;
    s.pass=0;
    s.due=timingNow()+wearers::delay(0);
    armFollower();
}
void followerVisualChanged(unsigned id) noexcept {
    if (!id || id==0x14 || loading) return;
    tasks->AddTask([id,epoch=loadEpoch.load()] {
        if (loading || epoch!=loadEpoch.load()) return;
        queueFollower(RE::TESForm::LookupByID<RE::Actor>(id));
    });
}
void discoverFollowers() {
    if (!followerTimer || loading) return;
    if (auto* list=RE::ProcessLists::GetSingleton())
        list->ForEachHighActor([](RE::Actor *a){
            if (a && a->IsPlayerTeammate()) queueFollower(a);
            return RE::BSContainer::ForEachResult::kContinue;
        });
}
void clearWearers() {
    if (followerTimer) SetThreadpoolTimer(followerTimer,nullptr,0,0);
    for (auto &[id,s]:followers) s.pair.revert();
    followers.clear();
    { std::lock_guard lock(trackedLock); tracked.clear(); }
    playerPair.revert();
}
void CALLBACK followerTick(PTP_CALLBACK_INSTANCE,void*,PTP_TIMER) {
    if (loading) return;
    tasks->AddTask([epoch=loadEpoch.load()] {
        if (loading || epoch!=loadEpoch.load()) return;
        auto now=timingNow();
        for (auto it=followers.begin();it!=followers.end();) {
            auto &[id,s]=*it;
            auto a=s.handle.get();
            if (!a || a->GetFormID()!=id || !a->IsPlayerTeammate() || a->IsDead() || a->IsDeleted()) {
                s.pair.revert();
                forget(id);
                it=followers.erase(it);
                continue;
            }
            if (s.due && now>=s.due) {
                auto delay=wearers::delay(++s.pass);
                s.due=delay ? now+delay : 0;
                checkActor(a.get(),s.pair,"follower",false,true);
                if (!s.due && (!a->Get3D(false) || !a->GetBiped(false))) s.pair.revert();
                if (!s.due && diagnostics) {
                    auto *body=a->GetWornArmor(Slot::kBody);
                    auto *leg=a->GetWornArmor(Slot::kModLegRight);
                    unsigned look[4]{};
                    const auto status=followerLook ? followerLook(id,look,nullptr) : 0u;
                    auto b=a->GetBiped(false);
                    auto *aa=b ? b->objects[RE::BIPED_OBJECTS::kModLegRight].addon : nullptr;
                    spdlog::debug("follower53 actor={:08X} body={:08X} leg={:08X} activeTop={:08X} OG={} staged={:08X}/{:08X} addon53={:08X}",
                        id,body ? body->GetFormID():0,leg ? leg->GetFormID():0,s.pair.top ? s.pair.top->GetFormID():0,
                        status,look[0],look[1],aa ? aa->GetFormID():0);
                }
            }
            if (!s.due && !s.pair.top) { forget(id); it=followers.erase(it); } else ++it;
        }
        armFollower();
    });
}
struct ObjectSink final:RE::BSTEventSink<RE::TESObjectLoadedEvent> {
    RE::BSEventNotifyControl ProcessEvent(const RE::TESObjectLoadedEvent* e,
        RE::BSTEventSource<RE::TESObjectLoadedEvent>*) override {
        if (!e || loading) return RE::BSEventNotifyControl::kContinue;
        if (!e->loaded && !trackedActor(e->formID)) return RE::BSEventNotifyControl::kContinue;
        auto *a=e->loaded ? RE::TESForm::LookupByID<RE::Actor>(e->formID) : nullptr;
        if (!e->loaded || (a && a!=RE::PlayerCharacter::GetSingleton() && a->IsPlayerTeammate())) {
            tasks->AddTask([id=e->formID,loaded=e->loaded,epoch=loadEpoch.load()] {
                if (loading || epoch!=loadEpoch.load()) return;
                auto *actor=RE::TESForm::LookupByID<RE::Actor>(id);
                if (loaded && actor && actor->IsPlayerTeammate()) queueFollower(actor);
                else if (auto it=followers.find(id);it!=followers.end()) {
                    it->second.pair.revert();
                    forget(id);
                    followers.erase(it);
                }
            });
        }
        return RE::BSEventNotifyControl::kContinue;
    }
} objectSink;
void CALLBACK tick(PTP_CALLBACK_INSTANCE, void *, PTP_TIMER timer) {
    // Worker only posts a task. Resolve the current actor and clones on the game thread.
    if (loading)
        return;
    bool retry = timer == retryTimer;
    bool loadCheck = timer == loadTimer || retry;
    auto seq = loadCheck ? loadEpoch.load() : generation.load();
    const char *phase = loadCheck ? "load+4s" : timer == settle ? "settle" : timer == fast ? "fast" : timer == late ? "late" : "early";
    tasks->AddTask([seq, phase, loadCheck, retry] {
        if (!retry) {
            check(seq, phase, loadCheck);
            if (loadCheck && !loading && seq==loadEpoch.load()) discoverFollowers();
            return;
        }
        if (loading || seq != loadEpoch.load() || !policy::nextLoadDelay(completed))
            return;
        auto elapsed = GetTickCount64() - loadStart.load();
        ++completed;
        spdlog::debug("recheck epoch={} pass={} elapsed={}ms", seq, completed, elapsed);
        check(seq, "load-recheck", true, true);
        if (auto delay = policy::nextLoadDelay(completed))
            armOnce(retryTimer, delay);
        else
            spdlog::debug("recheck finished epoch={} elapsed={}ms", seq, elapsed);
    });
}
void schedule(bool afterLoad, bool internal) {
    const auto now = timingNow();
    if (!internal) changeAt = now;
    scheduledAt = now;
    loadPass = afterLoad;
    ++generation;
    if (afterLoad) {
        loadStart = GetTickCount64();
        armOnce(loadTimer, 4000);
    }
    armOnce(fast, policy::firstDelay(afterLoad));
    if (!afterLoad) armOnce(settle, 90);
    else SetThreadpoolTimer(settle, nullptr, 0, 0);
    armOnce(early, 250);
    armOnce(late, 1100);
}
struct Sink final : RE::BSTEventSink<RE::TESEquipEvent> {
    RE::BSEventNotifyControl ProcessEvent(const RE::TESEquipEvent *e,
                                          RE::BSTEventSource<RE::TESEquipEvent> *) override {
        if (!e || !e->actor || loading) return RE::BSEventNotifyControl::kContinue;
        if (e->actor.get() == RE::PlayerCharacter::GetSingleton()) schedule();
        else if (followerTimer) {
            if (auto *a=e->actor->As<RE::Actor>(); a && (a->IsPlayerTeammate() || trackedActor(a->GetFormID()))) {
                auto handle=a->GetHandle();
                tasks->AddTask([handle,epoch=loadEpoch.load()] {
                    if (!loading && epoch==loadEpoch.load())
                        if (auto actor=handle.get()) queueFollower(actor.get());
                });
            }
        }
        return RE::BSEventNotifyControl::kContinue;
    }
} sink;
void message(SKSE::MessagingInterface::Message *m) {
    using M = SKSE::MessagingInterface;
    if (m->type == M::kPreLoadGame) {
        loading = true;
        clearWearers();
        if (retryTimer)
            SetThreadpoolTimer(retryTimer, nullptr, 0, 0);
        ++loadEpoch;
        ++generation;
        return;
    }
    if (m->type == M::kPostLoadGame || m->type == M::kNewGame) {
        clearWearers();
        ++loadEpoch;
        loading = false;
        spdlog::info("load event {} epoch={}", m->type, loadEpoch.load());
        if (late && early && fast && settle && loadTimer) {
            schedule(true);
            if (loadRecheck && retryTimer) {
                completed = 0;
                armOnce(retryTimer, policy::nextLoadDelay(0));
            }
        }
        return;
    }
    if (m->type != M::kDataLoaded)
        return;
    if (GetModuleHandleW(L"UBE53Probe.dll")) {
        spdlog::error("UBE53Probe is loaded. UBE53Fix disabled. Disable Probe and restart.");
        return;
    }
    auto *d = RE::TESDataHandler::GetSingleton();
    if (!d || !apply)
        return;

    ubeRace = d->LookupForm<RE::TESRace>(0x5734, "UBE_AllRace.esp");
    skinAA = d->LookupForm<RE::TESObjectARMA>(0x11D4A, "UBE_AllRace.esp");
    constexpr char tng[] = "TheNewGentleman.esp";
    bool installed = d->LookupLoadedModByName(tng) || d->LookupLoadedLightModByName(tng);
    if (installed)
        tgw = d->LookupForm<RE::BGSKeyword>(0xFF8, tng);
    constexpr char bridge[] = "UBE_TNG_Addon.esp";
    const bool hasBridge = d->LookupLoadedModByName(bridge) || d->LookupLoadedLightModByName(bridge);
    constexpr char uberPlugin[] = "UBE_SOS_Addon.esp";
    if (installed && !hasBridge && (d->LookupLoadedModByName(uberPlugin) || d->LookupLoadedLightModByName(uberPlugin)) &&
        GetPrivateProfileIntW(L"Fix",L"UberWoman52",0,L".\\Data\\SKSE\\Plugins\\UBE53Fix.ini")==1) {
        auto *aa = d->LookupForm<AA>(0xBA3,uberPlugin);
        const char *path = aa ? aa->bipedModels[1].GetModel() : nullptr;
        if (aa && !aa->IsDeleted() && aa->GetSlotMask().underlying()==(1u<<22) &&
            path && audit::normalize(path)=="!ube\\sos_addon\\ube_penis_1.nif")
            uber52 = aa;
    }
    spdlog::info("TNG52 recognized={}",uber52!=nullptr);
    if (hasBridge) {
        cover53 = d->LookupForm<Armor>(0x8FF, bridge);
        coverAddon = d->LookupForm<AA>(0x9FF, bridge);
    }
    unresolved = !policy::dependencies(installed, tgw != nullptr, hasBridge,
                                       cover53 && coverAddon && linked(cover53, coverAddon) &&
                                           cover53->GetSlotMask().underlying() == slots::leg &&
                                           coverAddon->GetSlotMask().underlying() == slots::leg);
    if (installed && hasBridge && !unresolved &&
        GetPrivateProfileIntW(L"Fix",L"OfficialTNG52",0,L".\\Data\\SKSE\\Plugins\\UBE53Fix.ini")==1 &&
        !d->LookupLoadedModByName(uberPlugin) && !d->LookupLoadedLightModByName(uberPlugin)) {
        auto *ma = d->LookupForm<AA>(0x901,bridge);
        auto *mr = d->LookupForm<Armor>(0x801,bridge);
        auto *mp = ma ? ma->bipedModels[0].GetModel() : nullptr;
        if (ma && mr && !ma->IsDeleted() && !mr->IsDeleted() && linked(mr,ma) &&
            ma->GetSlotMask().underlying()==structure::clothingSlot &&
            mr->GetSlotMask().underlying()==structure::clothingSlot &&
            mp && audit::normalize(mp)==R"(!ube\sos_addon\ube_penis_male_1.nif)") {
            officialMale52 = ma;
            male52 = mr;
        }
        auto *aa = d->LookupForm<AA>(0x900,bridge);
        auto *ar = d->LookupForm<Armor>(0x800,bridge);
        auto *tc = d->LookupForm<Armor>(0xAFF,tng);
        auto *blank = d->LookupForm<AA>(0x8FF,tng);
        auto *bp = blank ? blank->bipedModels[0].GetModel() : nullptr;
        if (officialMale52 && tc && !tc->IsDeleted() && tc->armorAddons.size()==1 &&
            blank && !blank->IsDeleted() && linked(tc,blank) &&
            tc->GetSlotMask().underlying()==structure::clothingSlot &&
            blank->GetSlotMask().underlying()==structure::clothingSlot &&
            bp && audit::normalize(bp)==R"(actors\character\character assets\tng\f_blank.nif)") {
            blankAA = blank;
            blankOwner = tc;
        }
        spdlog::info("blank52 verified={}",blankAA!=nullptr);
        const auto *path = aa ? aa->bipedModels[1].GetModel() : nullptr;
        if (aa && ar && !aa->IsDeleted() && !ar->IsDeleted() && linked(ar,aa) &&
            aa->GetSlotMask().underlying()==(1u<<22) && ar->GetSlotMask().underlying()==(1u<<22) &&
            path && audit::normalize(path)=="!ube\\sos_addon\\ube_penis_1.nif") {
            official52 = aa;
            female52 = ar;
            if (tc && !tc->IsDeleted() && tc->GetSlotMask().underlying()==(1u<<22))
                tngCover52 = tc;
        }
    }
    maleEnabled = GetPrivateProfileIntW(L"Fix",L"MaleUBE",0,LR"(.\Data\SKSE\Plugins\UBE53Fix.ini)")==1;
    spdlog::info("male53 enabled={} officialMale52={}",maleEnabled,officialMale52!=nullptr);
    spdlog::info("official52 recognized={} TNGcover52={}",official52!=nullptr,tngCover52!=nullptr);
    spdlog::info("TNG bridge={} cover records={} unresolved={}", hasBridge, cover53 && coverAddon,
                 unresolved);
    spdlog::info("ready 1.0.1 apply={} UBE={} TNG={} keyword={}", apply, ubeRace && skinAA, installed,
                 tgw != nullptr);
    if (!ubeRace || !skinAA || unresolved) {
        spdlog::warn("guard: missing UBE or TNG records");
        return;
    }
    const bool compat =
        GetPrivateProfileIntW(L"Fix", L"LegacyReservations", 0, L".\\Data\\SKSE\\Plugins\\UBE53Fix.ini") == 1;
    const auto indexStart = timingNow();
    unused::release(d, ubeRace, skinAA, apply, compat);
    spdlog::info("cache53 startup mesh read+parse={}ms",std::chrono::duration_cast<std::chrono::milliseconds>(unused::meshes.startupIO).count());
    spdlog::info("index elapsed={}ms diagnostics={}", timingNow()-indexStart, diagnostics);
    loadRecheck =
        GetPrivateProfileIntW(L"Fix", L"LoadRecheck", 1, L".\\Data\\SKSE\\Plugins\\UBE53Fix.ini") == 1;
    if (loadRecheck)
        retryTimer = CreateThreadpoolTimer(tick, nullptr, nullptr);
    spdlog::info("load-recheck enabled={} passes=44", retryTimer != nullptr);
    settle = CreateThreadpoolTimer(tick, nullptr, nullptr);
    fast = CreateThreadpoolTimer(tick, nullptr, nullptr);
    loadTimer = CreateThreadpoolTimer(tick, nullptr, nullptr);
    early = CreateThreadpoolTimer(tick, nullptr, nullptr);
    late = CreateThreadpoolTimer(tick, nullptr, nullptr);
    if (!early || !late || !fast || !settle || !loadTimer) {
        spdlog::error("Could not initialize timers");
        return;
    }
    if (auto module = GetModuleHandleW(L"OutfitGallery.dll")) {
        auto query = reinterpret_cast<LookQuery>(GetProcAddress(module, "OG_VisualSlots53_V1"));
        if (query && query(nullptr, visualChanged) == 1) ogLook = query;
    }
    spdlog::info("OG53 bridge={}", ogLook != nullptr);
    if (GetPrivateProfileIntW(L"Fix",L"Followers",0,LR"(.\Data\SKSE\Plugins\UBE53Fix.ini)")==1)
        followerTimer=CreateThreadpoolTimer(followerTick,nullptr,nullptr);
    if (followerTimer)
        RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESObjectLoadedEvent>(&objectSink);
    if (followerTimer && ogLook) {
        auto query=reinterpret_cast<FollowerQuery>(GetProcAddress(GetModuleHandleW(L"OutfitGallery.dll"), "OG_FollowerSlots53_V1"));
        if (query && query(0,nullptr,followerVisualChanged)==1) followerLook=query;
    }
    spdlog::info("follower53 enabled={} bridge={}",followerTimer!=nullptr,followerLook!=nullptr);
    RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESEquipEvent>(&sink);
    schedule(true);
}
// Advertise only the exact executable versions accepted by both loader paths.
constexpr std::array runtimes{
    SKSE::RUNTIME_SSE_1_5_97, SKSE::RUNTIME_SSE_1_6_640, SKSE::RUNTIME_SSE_1_6_1170,
    SKSE::RUNTIME_SSE_1_6_1179, SKSE::RUNTIME_SSE_1_7_104
};
bool accepted(const SKSE::QueryInterface* api) {
    if (!api || api->IsEditor()) return false;
    return std::ranges::find(runtimes,api->RuntimeVersion())!=runtimes.end();
}
constexpr auto declaration = [] {
    SKSE::PluginVersionData v{};
    v.PluginVersion({1, 0, 1, 0});
    v.PluginName("UBE53Fix");
    v.AuthorName("Codex");
    v.UsesUpdatedStructs();
    static_assert(runtimes.size()<std::size(v.compatibleVersions));
    for (std::size_t i=0; i<runtimes.size(); ++i)
        v.compatibleVersions[i]=runtimes[i].pack();
    return v;
}();
} // namespace
extern "C" __declspec(dllexport) constinit auto SKSEPlugin_Version = declaration;
extern "C" __declspec(dllexport) bool SKSEPlugin_Query(const SKSE::QueryInterface* api, SKSE::PluginInfo* info) {
    if (!info) return false;
    info->infoVersion=SKSE::PluginInfo::kVersion;
    info->name=declaration.pluginName;
    info->version=declaration.pluginVersion;
    return accepted(api);
}
extern "C" __declspec(dllexport) bool SKSEPlugin_Load(const SKSE::LoadInterface *skse) {
    if (!accepted(skse))
        return false;
    SKSE::Init(skse);
    auto dir = SKSE::log::log_directory();
    if (!dir)
        return false;
    auto logger = spdlog::basic_logger_mt("UBE53Fix", (*dir / "UBE53Fix.log").string(), true);
    spdlog::set_default_logger(logger);
    diagnostics =
        GetPrivateProfileIntW(L"Fix", L"Diagnostics", 0, L".\\Data\\SKSE\\Plugins\\UBE53Fix.ini") == 1;
    logger->set_level(diagnostics ? spdlog::level::debug : spdlog::level::info);
    spdlog::flush_on(diagnostics ? spdlog::level::debug : spdlog::level::info);
    spdlog::info("UBE53Fix 1.0.1 runtime={} SKSE={} branch={}",
        skse->RuntimeVersion().string("."), REL::Version::unpack(skse->SKSEVersion()).string("."),
        REL::Module::IsAE() ? "AE" : "SE");
    apply = GetPrivateProfileIntW(L"Fix", L"Apply", 0, L".\\Data\\SKSE\\Plugins\\UBE53Fix.ini") == 1;
    tasks = SKSE::GetTaskInterface();
    return tasks && SKSE::GetMessagingInterface()->RegisterListener(message);
}
