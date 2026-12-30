#pragma once
#include <cstdint>
#include <fstream>
#include <vector>
#include <string>
#include <string_view>
#include "Collision.h"
namespace slots {
using U = std::uint32_t;
constexpr U body = 1u << 2, pelvis = 1u << 19, leg = 1u << 23;
// Narrow Skyrim SE 100 reader. Unknown layouts and incomplete pairs give no permission to edit.
struct Report {
    bool baseOnly53 = false;
    U attachedParts = 0;
    bool combinedBody = false;
    U partial = 0, helpers = 0, pending = 0;
    std::string reason = "invalid";
    std::string detail;
    std::string plainShape;
};
using Resolver = std::string (*)(const std::string &);
inline U read(const std::string &path, Report *report = nullptr, Resolver resolve = nullptr) noexcept {
    Report scratch;
    auto &info = report ? *report : scratch;
    try {
        std::ifstream f(path, std::ios::binary | std::ios::ate);
        if (!f) {
            info.reason = "missing";
            return 0;
        }
        auto end = static_cast<std::int64_t>(f.tellg());
        if (end < 90 || end > 128 * 1024 * 1024)
            return 0;
        f.exceptions(std::ios::failbit | std::ios::badbit);
        f.seekg(0);
        auto num = [&](int n = 4) {
            U x = 0;
            f.read(reinterpret_cast<char *>(&x), n);
            return x;
        };
        auto skip = [&](U n) {
            if (n > static_cast<U>(end))
                throw 1;
            f.seekg(n, std::ios::cur);
        };
        constexpr std::string_view prefix = "Gamebryo File Format, Version 20.2.0.7\n";
        std::string head(prefix.size(), 0);
        f.read(head.data(), head.size());
        if (head != prefix || num() != 0x14020007 || num(1) != 1 || num() != 12)
            return 0;
        U count = num();
        if (!count || count > 32768 || num() != 100)
            return 0;
        for (int j = 0; j < 3; j++)
            skip(num(1));
        U types = num(2);
        if (!types || types > 512)
            return 0;
        std::vector<std::string> names(types);
        for (U i = 0; i < types; i++) {
            U len = num();
            if (!len || len > 256)
                return 0;
            std::string name(len, 0);
            f.read(name.data(), len);
            names[i] = name;
        }
        std::vector<U> ids(count), sizes(count);
        for (auto &id : ids) {
            id = num(2);
            if (id >= types)
                return 0;
        }
        for (auto &n : sizes) {
            n = num();
            if (n > static_cast<U>(end))
                return 0;
        }
        U strings = num();
        if (strings > 65536)
            return 0;
        num();
        std::vector<std::string> table(strings);
        U total = 0;
        for (auto &s : table) {
            auto n = num();
            if (n > 65536 || (total += n) > 8 * 1024 * 1024)
                return 0;
            s.resize(n);
            f.read(s.data(), n);
        }
        U groups = num();
        if (groups > count)
            return 0;
        skip(groups * 4);
        auto start = static_cast<std::int64_t>(f.tellg());
        U mask = 0;
        std::vector<std::int64_t> offsets(count);
        std::vector<U> special;
        std::vector<U> cloth;
        U bodyCount = 0;
        U owners53 = 0, mixedIndex = count;
        std::string xml;
        for (U i = 0; i < count; i++) {
            offsets[i] = start;
            start += sizes[i];
            if (start > end)
                return 0;
        }

        auto kind = [&](U i) -> const std::string & { return names[ids[i]]; };
        for (U i = 0; i < count; i++) {
            auto pos = offsets[i];
            if (kind(i) == "NiStringExtraData" && sizes[i] == 8) {
                f.seekg(pos);
                U key = num(), value = num();
                if (key < strings && table[key] == "HDT Skinned Mesh Physics Object") {
                    if (value >= strings || !xml.empty())
                        return 0;
                    xml = table[value];
                }
            }
            if (kind(i) == "NiSkinInstance")
                special.push_back(i);
            if (kind(i) != "BSDismemberSkinInstance")
                continue;
            if (sizes[i] < 24)
                return 0;
            f.seekg(pos + 12);
            U bones = num();
            if (bones > 4096 || 20 + 4 * bones > sizes[i])
                return 0;
            skip(4 * bones);
            U parts = num();
            if (!parts || parts > 1024 || 20 + 4 * (bones + parts) != sizes[i])
                return 0;
            U shape = 0;
            for (U j = 0; j < parts; j++) {
                num(2);
                U id = num(2);
                if (id == 0) {
                    if (special.empty() || special.back() != i)
                        special.push_back(i);
                    continue;
                }
                if (id < 30 || id > 61)
                    return 0;
                mask |= 1u << (id - 30);
                shape |= 1u << (id - 30);
            }
            if (shape & body) ++bodyCount;
            if (shape == leg) cloth.push_back(i);
            info.combinedBody |= shape == (body | leg);
            if (shape & leg)
                ++owners53;
            if (shape == (body | leg))
                mixedIndex = i;
        }
        if (start + 4 > end)
            return 0;
        f.seekg(start);
        U roots = num();
        if (!roots || roots > count || start + 4 + 4 * roots != end)
            return 0;
        for (U i = 0; i < roots; i++)
            if (num() >= count)
                return 0;
        info.partial = mask;
        const bool canVerifyBase = owners53 == 1 && mixedIndex < count && mask == (body | leg);
        const bool attached = special.empty() && bodyCount == 1 && mixedIndex < count &&
                              !cloth.empty() && mask == (body | leg);
        if (attached || !special.empty() || canVerifyBase) {
            smpx::Tags tags;
            if (!special.empty() && smpx::safe(xml)) {
                std::string file = resolve ? resolve(xml) : "Data\\" + xml;
                if (!file.empty())
                    tags = smpx::load(file);
            }
            struct Link {
                U material = 0xffffffffu;
                U count = 0;
                std::string name;
                bool noShader = false;
            };
            std::unordered_map<U, Link> links;
            U shapes = 0;
            for (U i = 0; i < count; i++) {
                const auto &k = kind(i);
                if (k != "BSTriShape" && k != "BSDynamicTriShape" && k != "BSSubIndexTriShape" &&
                    k != "BSMeshLODTriShape")
                    continue;
                ++shapes;
                if (sizes[i] < 100)
                    return 0;
                f.seekg(offsets[i]);
                U key = num(), extras = num();
                if (extras > 4096 || 100 + 4 * extras > sizes[i])
                    return 0;
                f.seekg(offsets[i] + 88 + 4 * extras);
                U skin = num(), shader = num();
                if (skin >= count)
                    continue;
                auto &link = links[skin];
                if (k=="BSTriShape") link.material=shader;
                ++link.count;
                if (key < strings)
                    link.name = table[key];
                link.noShader = shader == 0xffffffffu;
            }
            if (attached) {
                const auto &base = links[mixedIndex];
                bool ok = base.count == 1 && !base.noShader && base.name == "BaseShape";
                for (auto idx : cloth) {
                    const auto &part = links[idx];
                    ok &= part.count == 1 && !part.noShader && !part.name.empty() && part.name != "BaseShape";
                }
                if (ok) info.attachedParts = static_cast<U>(cloth.size());
            }
            if (canVerifyBase) {
                const auto &link = links[mixedIndex];
                info.baseOnly53 = link.count == 1 && !link.noShader && link.name == "BaseShape";
            }
            for (auto idx : special) {
                const auto &link = links[idx];
                bool confirmed =
                    link.count == 1 && smpx::helper(tags, link.name, link.noShader, info.baseOnly53);
                if (confirmed)
                    ++info.helpers;
                else
                    ++info.pending;
                if (info.detail.size() < 256) {
                    info.detail += confirmed ? " helper=" : " hold=";
                    info.detail += link.name.empty() ? "?" : link.name.substr(0, 60);
                    if (!confirmed) {
                        if (link.count != 1)
                            info.detail += "[link]";
                        else if (!link.noShader)
                            info.detail += "[shader]";
                        else if (auto t = tags.find(link.name); t != tags.end())
                            info.detail +=
                                "[" +
                                (t->second.empty() ? std::string("ambiguous") : t->second.substr(0, 30)) +
                                "]";
                        else
                            info.detail += "[no-tag]";
                    }
                }
            }
            // A regular NiSkinInstance gives NO slot mask. Keep separate evidence for
            // matching a single textured garment to its original model at startup.
            if (!mask && shapes==1 && special.size()==1 && xml.empty() && roots==1 &&
                kind(special.front())=="NiSkinInstance") {
                auto identify = [&]() -> std::string {
                    U idx=special.front();
                    const auto &link=links[idx];
                    U mat=link.material;
                    if (link.count!=1 || link.name.empty() || link.name.size()>128 ||
                        mat>=count || kind(mat)!="BSLightingShaderProperty" || sizes[mat]<44 ||
                        sizes[idx]<20) return {};
                    f.seekg(offsets[idx]);
                    U data=num(), partition=num(), root=num(), bones=num();
                    if (data>=count || kind(data)!="NiSkinData" || sizes[data]<57 ||
                        partition>=count || kind(partition)!="NiSkinPartition" || sizes[partition]<20 ||
                        root>=count || kind(root)!="NiNode" || !bones || bones>4096 ||
                        sizes[idx]!=16+4*bones) return {};
                    for (U j=0;j<bones;++j) {
                        U b=num();
                        if (b>=count || kind(b)!="NiNode") return {};
                    }
                    f.seekg(offsets[mat]);
                    U shaderType=num();
                    num();
                    if (shaderType>1 || num()!=0) return {};
                    f.seekg(offsets[mat]+40);
                    U tex=num();
                    if (tex>=count || kind(tex)!="BSShaderTextureSet" || sizes[tex]<9) return {};
                    f.seekg(offsets[tex]);
                    if (num()!=9) return {};
                    U len=num();
                    if (!len || len>512 || len+40>sizes[tex]) return {};
                    std::string diffuse(len,0);
                    f.read(diffuse.data(),len);
                    auto id=link.name+"|"+diffuse;
                    for (auto &c:id) {
                        if (!c) return {};
                        if (c>='A' && c<='Z') c+=32;
                        if (c=='/') c='\\';
                    }
                    if (!id.ends_with(".dds") || id.find("..")!=id.npos) return {};
                    for (auto token:{"body","baseshape","skin","virtual","tng","sos","schlong","genital","actors\\"})
                        if (id.find(token)!=id.npos) return {};
                    return id;
                };
                info.plainShape=identify();
            }
            if (info.pending) {
                info.reason = tags.empty() ? "unverified" : "mixed";
                return 0;
            }
        }
        info.reason = mask ? "ok" : "no-slots";
        return mask;
    } catch (...) {
        return 0;
    }
}
constexpr U otherLeg = 1u << (54 - 30);
constexpr U extendedBody = body | (1u << 4) | (1u << 8);
} // namespace slots
