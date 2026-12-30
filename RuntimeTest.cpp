#include "pch.h"
#include <iostream>
#include <filesystem>
namespace {
constexpr std::array targets{
    REL::Version{1,5,97,0},REL::Version{1,6,640,0},REL::Version{1,6,1170,0},
    REL::Version{1,6,1179,0},REL::Version{1,7,104,0}
};
int inspectPlugin(const wchar_t* file) {
    const auto dll=LoadLibraryW(file);
    if(!dll) return 1;
    const auto* data=reinterpret_cast<const SKSE::PluginVersionData*>(GetProcAddress(dll,"SKSEPlugin_Version"));
    auto query=reinterpret_cast<bool(*)(const SKSE::QueryInterface*,SKSE::PluginInfo*)>(GetProcAddress(dll,"SKSEPlugin_Query"));
    auto load=reinterpret_cast<bool(*)(const SKSE::LoadInterface*)>(GetProcAddress(dll,"SKSEPlugin_Load"));
    if(!data || !query || !load || data->dataVersion!=1 || data->GetPluginName()!="UBE53Fix" ||
       data->GetPluginVersion()!=REL::Version{1,0,0,0} || data->versionIndependence!=4 ||
       !(data->versionIndependenceEx & 2)) return 2;
    SKSE::Impl::SKSEInterface stub{};
    SKSE::PluginInfo info{};
    auto* api=reinterpret_cast<const SKSE::LoadInterface*>(&stub);
    for(size_t i=0;i<targets.size();++i){
        stub.runtimeVersion=targets[i].pack();
        if(data->compatibleVersions[i]!=stub.runtimeVersion || !query(api,&info) ||
           info.infoVersion!=1 || !info.name || std::string_view(info.name)!="UBE53Fix" ||
           info.version!=data->pluginVersion) return 3;
        // Only exercise rejection paths of Load. A successful Load needs a real SKSE host.
        stub.isEditor=1;
        if(query(api,&info) || load(api)) return 4;
        stub.isEditor=0;
    }
    for(size_t i=targets.size();i<16;++i) if(data->compatibleVersions[i]) return 5;
    for(auto version:{REL::Version{1,4,15,0},REL::Version{1,5,80,0},REL::Version{1,6,659,0},
                      REL::Version{1,6,1170,1},REL::Version{1,7,99,0},REL::Version{1,7,105,0}}){
        stub.runtimeVersion=version.pack();
        if(query(api,&info) || load(api)) return 6;
    }
    if(query(nullptr,&info) || query(api,nullptr) || load(nullptr)) return 7;
    std::cout<<"Exported version list, Query acceptance, editor and unsupported Load rejection passed\n";
    FreeLibrary(dll);
    return 0;
}
int checkDatabase(int i,const wchar_t* folder) {
    if(i<0 || i>=int(targets.size())) return 10;
    auto version=targets[i];
    auto file=std::filesystem::path(folder)/((i?L"versionlib-":L"version-")+version.wstring()+L".bin");
    if(!std::filesystem::exists(file) || !REL::Module::mock(version) ||
       REL::Module::IsAE()!=(i!=0) || !REL::IDDB::inject(file.c_str(),version)) return 11;
    // Confirm selected IDs resolve. Do not call engine functions outside Skyrim.
    for(auto pair:{REL::RelocationID(15576,15753),REL::RelocationID(36492,37491),
                   REL::RelocationID(38404,39395),REL::RelocationID(690430,398285)}) {
        if(!pair.offset()) return 12;
    }
    std::cout<<version.string(".")<<" database read, branch and four key lookups passed\n";
    return 0;
}
}
int wmain(int argc,wchar_t** argv) {
    if(argc==2) return inspectPlugin(argv[1]);
    if(argc==3) return checkDatabase(_wtoi(argv[1]),argv[2]);
    return 99;
}
