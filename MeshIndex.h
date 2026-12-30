#pragma once
#include <chrono>
#include "Audit.h"
#include <unordered_map>

// Read on DataLoaded and the game thread only. Never retain actor/clone pointers.
namespace meshindex {
using slots::U;
struct Facts {
    U low{}, high{}, lowAttached{}, highAttached{};
    bool combined{}, singleBase{};
    std::string plainShape{};
    bool matchesPlain(const Facts& source) const {
        return !low && !high && !source.low && !source.high &&
               !plainShape.empty() && plainShape==source.plainShape;
    }
    bool complete() const { return low && high; }
    unsigned role(U mask, bool indexedTop) const {
        if (!complete() || low!=high) return 0;
        if (low==slots::leg && mask==slots::leg) return 1;
        if (low==slots::leg && mask==slots::otherLeg) return 3;
        if (low==(slots::body|slots::leg) && combined && (mask & slots::body) &&
            ((mask & slots::leg) || indexedTop)) return 2;
        return 0;
    }
};
class Index {
    std::unordered_map<std::string,Facts> pairs;
public:
    unsigned startupReads{}, startupHits{}, reused{}, fallback{};
    std::chrono::steady_clock::duration startupIO{};
    template<class Reader>
    Facts get(const std::string& key, bool startup, Reader read) {
        if (!key.ends_with("_1.nif") || !audit::safeFile(key)) return {};
        if (auto it=pairs.find(key); it!=pairs.end()) {
            if(startup) ++startupHits; else ++reused;
            return it->second;
        }
        if(startup) ++startupReads; else ++fallback;
        auto path = "Data\\meshes\\" + key;
        slots::Report hi,lo;
        auto begin=std::chrono::steady_clock::now();
        auto one = read(path,&hi);
        path[path.size()-5]='0';
        auto zero = read(path,&lo);
        if (startup) startupIO+=std::chrono::steady_clock::now()-begin;
        Facts value{zero,one,lo.attachedParts,hi.attachedParts,
                    lo.combinedBody && hi.combinedBody,lo.baseOnly53 && hi.baseOnly53};
        if (!zero && !one && lo.plainShape==hi.plainShape) value.plainShape=lo.plainShape;
        pairs.emplace(key,value);
        return value;
    }
    Facts get(const std::string& key, bool startup) {
        return get(key,startup,[](const auto& path,slots::Report* r){return slots::read(path,r);});
    }
    void finishStartup() {
        // A failed startup probe must not suppress the first equip-time attempt.
        std::erase_if(pairs,[](const auto &p){return !p.second.complete();});
    }
    size_t size() const { return pairs.size(); }
};
struct Paths {
    std::string male, female;
    bool shared;
    Paths(const char* m,const char* f):male(m?m:""),female(f?f:""),
        shared(!male.empty() && !female.empty() && audit::normalize(male)==audit::normalize(female)) {}
    bool matches(const char* m,const char* f) const {return male==(m?m:"") && female==(f?f:"");}
};
}
