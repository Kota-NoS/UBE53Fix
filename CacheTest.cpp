#include "MeshIndex.h"
#include <iostream>
int main(int argc,char** argv) {
    using namespace slots;
    meshindex::Index cache;
    meshindex::Facts plain, other;
    plain.plainShape="garment|a.dds";
    if (plain.matchesPlain(other) || other.matchesPlain(other) || plain.role(leg,true)) return 20;
    other.plainShape="different|a.dds";
    if (plain.matchesPlain(other) || !plain.matchesPlain(plain)) return 21;
    other=plain;
    other.low=body;
    if (plain.matchesPlain(other)) return 22;
    if (argc==4 && std::string_view(argv[1])=="--plain") {
        auto probe=[](std::string path) {
            meshindex::Index index;
            return index.get("test_1.nif", true, [&](const std::string& key, Report* r) {
                path[path.size()-5]=key[key.size()-5];
                auto mask=slots::read(path,r);
                std::cout<<path<<" "<<mask<<" "<<r->detail<<" "<<r->plainShape<<"\n";
                return mask;
            });
        };
        return probe(argv[2]).matchesPlain(probe(argv[3])) ? 0 : 23;
    }
    unsigned calls=0;
    auto fake=[&](const std::string& p, Report* report)->U {
        ++calls;
        if (p.ends_with("missing_0.nif")) return 0;
        report->combinedBody=true;
        report->baseOnly53=true;
        report->attachedParts=3;
        return body|leg;
    };
    auto path=audit::normalize("Meshes/!UBE/Armor/Test_1.nif");
    auto a=cache.get(path,true,fake);
    cache.get(path,true,fake);
    if (calls!=2 || cache.startupHits!=1 || !a.singleBase || a.lowAttached!=3 || a.highAttached!=3) return 1;
    auto invalid=cache.get("!ube\\missing_1.nif",true,fake);
    if(invalid.complete() || invalid.role(body|leg,true) || calls!=4) return 2;
    cache.finishStartup();
    if(cache.size()!=1) return 3;
    auto b=cache.get("!ube\\armor\\test_1.nif",false,fake);
    if(calls!=4 || b.role(body|leg,false)!=2 || b.role(body,true)!=2 || b.role(body,false)!=0) return 4;
    cache.get("!ube\\missing_1.nif",false,fake);
    cache.get("!ube\\missing_1.nif",false,fake);
    if(calls!=6 || cache.fallback!=1 || cache.reused!=2) return 5;
    cache.get("!ube\\..\\a_1.nif",false,fake);
    if(calls!=6) return 6;
    meshindex::Paths shared("Meshes/!UBE/a_1.nif","!ube\\a_1.nif"), separate("m","f"), empty(nullptr,"f");
    if(!shared.shared || separate.shared || empty.shared || !empty.matches(nullptr,"f") || separate.matches("m","new")) return 7;
    meshindex::Facts accessory{leg,leg};
    if(accessory.role(leg,false)!=1 || accessory.role(otherLeg,false)!=3 || accessory.role(body,false)!=0) return 8;
    if(argc>1) {
        meshindex::Index real;
        unsigned reads=0;
        auto reader=[&](const std::string& p, Report* r){
            ++reads;
            return slots::read(std::string(argv[1])+p.substr(5),r);
        };
        for(int i=2;i<argc;++i) {
            std::string file=audit::normalize(argv[i]);
            auto x=real.get(file,true,reader);
            if(!x.complete()) return 9;
        }
        real.finishStartup();
        auto before=reads;
        for(int i=2;i<argc;++i) {
            auto file=audit::normalize(argv[i]);
            auto x=real.get(file,false,reader);
            Report hi,lo;
            auto full=std::string(argv[1])+"meshes\\"+file;
            auto one=slots::read(full,&hi);
            full[full.size()-5]='0';
            auto zero=slots::read(full,&lo);
            if(x.low!=zero || x.high!=one || (hi.combinedBody&&lo.combinedBody)!=x.combined ||
               x.lowAttached!=lo.attachedParts || x.highAttached!=hi.attachedParts ||
               x.singleBase!=(hi.baseOnly53&&lo.baseOnly53)) return 10;
        }
        std::cout<<"startup file reads="<<before<<" runtime file reads="<<reads-before
                 <<" reused pairs="<<real.reused<<" fallback pairs="<<real.fallback<<"\n";
        if(reads!=before || real.fallback) return 11;
    }
}
