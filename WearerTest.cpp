#include "Wearers.h"
int main(){
    using namespace slots;
    auto p=+[](unsigned* out,void*) { out[0]=7; return 1u; };
    auto f=+[](unsigned id,unsigned* out,void*) {
        if(id!=0xFE2F5819) return 0u;
        out[0]=0x4A1FDCAD; out[1]=0x4A1FDCA9; return 1u;
    };
    unsigned cat[4]{},other[4]{},pc[4]{};
    if(wearers::readLook(false,0xFE2F5819,cat,p,f)!=1 || cat[1]!=0x4A1FDCA9) return 6;
    if(wearers::readLook(false,42,other,p,f) || other[0]) return 7;
    if(wearers::readLook(true,0x14,pc,p,f)!=1 || pc[0]!=7 || cat[0]!=0x4A1FDCAD) return 8;
    f=nullptr;
    if(wearers::readLook(false,0xFE2F5819,other,p,f)) return 9;
    for(U mask : {body|leg,extendedBody|leg,body|leg|pelvis}){
        wearers::Table<int> t;
        U bit=mask & pelvis ? pelvis : leg;
        U current=mask & ~bit;
        if(!t.take(1,mask,bit) || !t.busy(1) || t.original(1,bit,current)!=mask) return 1;
        if(t.original(1,bit,mask) || t.original(1,bit,current|structure::clothingSlot)) return 2;
        if(t.take(1,mask,bit==leg?pelvis:leg) || t.take(1,mask^body,bit)) return 3;
        if(!t.take(1,mask,bit) || !t.take(2,mask,bit) || t.last(1)) return 4;
        if(!t.last(2) || !t.busy(1) || !t.last(1) || t.busy(1) || t.last(1)) return 5;
    }
    return wearers::delay(3)!=0;
}
