// Emulate the two placements of Crafting's existing CreateFileW handler.
// Only the fixtures from compose.py are opened. No live game or DLL loading.
namespace companionTest {
namespace merge=view::composition;
std::wstring files[2];
int variant=0;
bool outer=false;
view::Wide slot=nullptr;
std::atomic<unsigned> probes{0};
HANDLE WINAPI physical(const wchar_t* path,DWORD a,DWORD s,LPSECURITY_ATTRIBUTES sa,DWORD disp,DWORD flags,HANDLE tpl){
    const auto i=merge::alias(path);
    if(i>=0){
        ++probes;
        path=files[i].c_str();
    }
    return CreateFileW(path,a,s,sa,disp,flags,tpl);
}
#ifdef EXACT_HANDLERS
#include "handler_fixture.inl"
#else
HANDLE WINAPI craft(const wchar_t* path,DWORD a,DWORD s,LPSECURITY_ATTRIBUTES sa,DWORD disp,DWORD flags,HANDLE tpl){
    const auto n=path?wcslen(path):0;
    if(disp==OPEN_EXISTING&&!(a&GENERIC_WRITE)){
        // Reproduce the different name rules in virtual_graph_runtime.inl
        // and coffin_archive_path_scope.hpp from 1.10.2.
        const wchar_t* graph=L"streaming_graph.core";
        if(n>=wcslen(graph)&&!_wcsicmp(path+n-wcslen(graph),graph))
            path=merge::craftGraph;
        else if(view::lookup(path)==1&&merge::alias(path)==-1)
            path=merge::craftLinks[variant];
    }
    return (outer?&view::openW:&physical)(path,a,s,sa,disp,flags,tpl);
}
#endif
int start(const wchar_t* root,const wchar_t* name,int order,unsigned expectedBuild){
    merge::aliases(portable::game);
    const bool wrong=!wcscmp(name,L"mixed");
    const bool denied=!wcscmp(name,L"broken");
    const bool corrupt=!wcscmp(name,L"corrupt");
    const bool bypass=wrong||denied||corrupt;
    const std::wstring which=bypass?L"native":name;
    variant=which.find(L"chiral")==0?1:which.find(L"exoskeleton")==0?2:0;
    files[0]=std::wstring(root)+L"\\"+which+L".core";
    files[1]=std::wstring(root)+L"\\"+(wrong?L"basic":corrupt?L"corrupt":which)+L".links";
    if(denied)files[1]=std::wstring(root)+L"\\nonexistent.links";
    outer=order==1;
#ifdef EXACT_HANDLERS
    exactCraft::coffin_archive_cache::privateLinksPath=merge::craftLinks[variant];
    view::narrow=outer?&CreateFileA:&craftA;
    const auto readAnsi=outer?&craftA:&view::openA;
    puts("Testing the original Crafting 1.10.2 openW and openA handlers with local input fixtures");
#else
    const auto readAnsi=&view::openA;
#endif
    slot=outer?&craft:&view::openW;
    view::wide=outer?&physical:&craft;
    merge::liveSlot=&slot;
    CHECK(view::lookup(merge::craftGraph)==0);
    CHECK(view::lookup(merge::craftLinks[variant])==1);
    CHECK(view::lookup(L"C:\\test\\unrelated\\links-native-v1.cache")==-1);
    CHECK(view::lookup(L"C:\\test\\unrelated\\streaming_graph.core")==-1);
    std::atomic<unsigned> hits{0};
    std::thread readers[4];
    for(unsigned j=0;j<4;++j){
        readers[j]=std::thread([j,&hits](){
            const unsigned i=j%2;
            if(j==2){
                auto path=view::composition::resolve(i);
                if(path)++hits;
                return;
            }
            auto h=slot(view::originals[i],GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
            if(h!=INVALID_HANDLE_VALUE){++hits;CloseHandle(h);}
        });
    }
    for(auto& t:readers)t.join();
    if(bypass){
        CHECK(view::failed&&!merge::usable&&!merge::selected&&view::seen==0);
        for(unsigned i=0;i<4;++i)CHECK(!merge::resolve(i));
        CHECK(reference(files[0].c_str()));
        view::builder::Handle h(slot(view::originals[0],GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
        CHECK(h&&GetFileInformationByHandle(h.h,&returned)&&sameFile(fileInfo,returned));
        puts("OK unrecognized pair rejected as a unit, prior handler retained");
        return 0;
    }
    CHECK(hits==4&&probes==2&&merge::selected&&merge::usable&&!view::failed);
    CHECK(which==merge::selected->id&&merge::recreated==expectedBuild);
    for(unsigned i=0;i<2;++i){
        const auto result=merge::resolve(i);
        CHECK(result&&reference(result)&&view::lookup(result)==-1);
        view::builder::Handle fh(slot(view::originals[i],GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
        CHECK(fh&&GetFileInformationByHandle(fh.h,&returned)&&sameFile(fileInfo,returned));
        const char* path=i?"LocalCacheWinGame\\package\\streaming_links.stream":"LocalCacheWinGame\\package\\streaming_graph.core";
        view::builder::Handle fa(readAnsi(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
        CHECK(fa&&GetFileInformationByHandle(fa.h,&returned)&&sameFile(fileInfo,returned));
    }
    printf("OK merged inputs, order=%d, rebuild=%u, one probe per file, Win32 W/A and parallel selection\n",order,merge::recreated);
    return 0;
}
}
