#pragma once
#include <map>
#include "Structure.h"
namespace wearers {
using slots::U;
template<class Player,class Follower>
unsigned readLook(bool player,unsigned id,unsigned (&out)[4],Player p,Follower f) {
    if (player) return p ? p(out,nullptr) : 0u;
    return id && id!=0x14 && f ? f(id,out,nullptr) : 0u;
}
// Game-thread only. A top can yield one slot at a time; incompatible requests wait.
template<class Key> class Table {
    struct Record { U original,bit,count; };
    std::map<Key,Record> rows;
public:
    U original(Key key,U bit,U current) const {
        auto it=rows.find(key);
        if(it==rows.end()) return 0;
        const auto& r=it->second;
        return r.bit==bit && structure::ownsChange(r.original,current,bit) ? r.original : 0;
    }
    bool busy(Key key) const { return rows.contains(key); }
    bool take(Key key,U original,U bit) {
        auto [it,fresh]=rows.try_emplace(key,Record{original,bit,0});
        if(it->second.original!=original || it->second.bit!=bit) return false;
        ++it->second.count;
        return true;
    }
    bool last(Key key) {
        auto it=rows.find(key);
        if(it==rows.end() || --it->second.count) return false;
        rows.erase(it);
        return true;
    }
};
constexpr unsigned delay(unsigned i) {
    return i==0 ? 40 : i==1 ? 160 : i==2 ? 900 : 0;
}
}
