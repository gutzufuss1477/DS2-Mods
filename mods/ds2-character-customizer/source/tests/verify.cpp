#define PORTER_TEST
#include "../src/plugin.cpp"
#include <filesystem>
#include <fstream>
#include <cstdlib>
#define TEST(x) do { if(!(x)) {std::fprintf(stderr,"FAIL %d %s (error %lu)\n",__LINE__,#x,GetLastError());std::exit(1);} } while(false)

namespace fs=std::filesystem;
namespace {
using namespace porter;
constexpr DWORD readOnly=GENERIC_READ;
constexpr DWORD sharing=FILE_SHARE_READ|FILE_SHARE_DELETE;
void loader(const wchar_t* mod,fs::path config) {
    TEST(settings((config/"MaskedPorter.ini").c_str())==Mode::hood);
    TEST(verifyFile((config/"package.00.00.core").c_str(),selectorHash,selectorSize));
    TEST(!verifyFile(mod,selectorHash,selectorSize));
    TEST(!verifyFile(mod,steamHash));
    HMODULE lib=LoadLibraryW(mod);TEST(lib);
    auto sym=GetProcAddress(lib,"InitializeASI");TEST(sym);
    void (*init)()=nullptr; std::memcpy(&init,&sym,sizeof(init));init();init();
    TEST(FreeLibrary(lib));
    for(unsigned i=0;i<150 && GetModuleHandleW(L"MaskedPorter.asi");++i)Sleep(10);
    TEST(!GetModuleHandleW(L"MaskedPorter.asi"));
    TEST(!transportRead(GENERIC_WRITE,OPEN_EXISTING,0));
    TEST(!transportRead(GENERIC_READ,CREATE_ALWAYS,0));
    TEST(!transportRead(GENERIC_READ,OPEN_EXISTING,FILE_FLAG_DELETE_ON_CLOSE));
    TEST(!targetPath(L"C:\\elsewhere\\streaming_graph.core",L"",L""));
    TEST(targetPath(L"LocalCacheWinGame\\package\\streaming_graph.core",L"",L""));
    TEST(!targetPath(L"LocalCacheWinGame\\package\\streaming_links.stream",L"",L""));
    const auto temp=fs::absolute("settings-"+std::to_string(GetCurrentProcessId())+".ini");TEST(!fs::exists(temp));
    for(const auto s:{"Vest","Hood","Bandit","madeup",""}) {
        {std::ofstream out(temp);out<<"[MaskedPorter]\nEnabled=1\nOutfit="<<s;}
        TEST(settings(temp.c_str())==(!strcmp(s,"Bandit")?Mode::bandit:!strcmp(s,"Vest") ? Mode::vest : !strcmp(s,"Hood") ? Mode::hood : Mode::invalid));
    }
    {std::ofstream out(temp);out<<"[MaskedPorter]\nEnabled=0\nOutfit=Hood";}
    TEST(settings(temp.c_str())==Mode::off);
    fs::remove(temp);
    TEST(settings(temp.c_str())==Mode::invalid);
    std::puts("PASS loader, switches, companion metadata, write, unrelated and missing path guards");
}
void graph(const fs::path& dir,bool trike) {
    auto src=dir/"streaming_graph.core";
    auto links=dir/"streaming_links.stream";
    auto tmp=fs::absolute("host-"+std::to_string(GetCurrentProcessId()));
    TEST(!fs::exists(tmp));
    TEST(fs::create_directory(tmp));
    wcscpy_s(folder,(tmp/"cache").c_str());
    wcscpy_s(logFile,(tmp/"test.log").c_str());
    TEST(fs::create_directory(tmp/"package"));
    wcscpy_s(packageFolder,(tmp/"package").c_str());
    if (!trike) {
        TEST(!prepareLayers(tmp.c_str(),packageFolder));
        TEST(prepareLayers(dir.c_str(),packageFolder));
        TEST(prepareLayers(tmp.c_str(),packageFolder));
        const auto layers=fs::directory_iterator(tmp/"package")->path();
        TEST(fs::file_size(layers)>8000000);
        fs::resize_file(layers,100);
        TEST(!prepareLayers(dir.c_str(),packageFolder) && fs::file_size(layers)==100);
        TEST(fs::remove(layers));
    }
    auto& selectedTable=trike?trikeTable:gameTable;
    wcscpy_s(selectedTable,links.c_str());
    wcscpy_s(trike?trikeGraph:gameGraph,1024,src.c_str());
    TEST(verifyFile(selectedTable,trike?trikeLinks:linkHash));
    File f(CreateFileW(src.c_str(),readOnly,sharing,nullptr,OPEN_EXISTING,0,nullptr));
    Mapping m(f.h);
    TEST(m.data);
    // Model the two imports in private, non-executable test memory.
    BYTE* image=static_cast<BYTE*>(VirtualAlloc(nullptr,0x2c17000,MEM_RESERVE,PAGE_NOACCESS));
    TEST(image && VirtualAlloc(image+0x2c16000,4096,MEM_COMMIT,PAGE_READWRITE));
    auto a=reinterpret_cast<Narrow*>(image+0x2c16f00);
    auto w=reinterpret_cast<Wide*>(image+0x2c16f40);
    *a=CreateFileA;
    TEST(!attach(image));
    *w=CreateFileW;
    DWORD old{};
    TEST(VirtualProtect(a,0x48,PAGE_READONLY,&old));
    TEST(attach(image) && *w==openW && *a==openA);
    TEST(!attach(image));
    MEMORY_BASIC_INFORMATION info{};
    TEST(VirtualQuery(a,&info,sizeof(info)) && info.Protect==PAGE_READONLY);
    TEST(!choose(Mode::off,m.data,m.size));
    for (Mode testMode:{Mode::hood,Mode::vest,Mode::bandit,Mode::editor}) {
        mode=testMode;
        const auto chosen=choose(mode,m.data,m.size);
        TEST(chosen && !strcmp(chosen->profile,trike?"Trike10":"Steam"));
        TEST(!strcmp(chosen->outfit,testMode==Mode::editor?"Editor":testMode==Mode::bandit?"Bandit":testMode==Mode::vest?"Vest":"Hood"));
        TEST(!choose(mode,m.data,m.size-1));
        std::vector<BYTE> out;
        TEST(transform(chosen->graph,m.data,m.size,out));
        TEST(!choose(mode,out.data(),static_cast<DWORD>(out.size())));
        auto broken=chosen->graph;
        broken.edits[1].pos=broken.size+1;
        TEST(!transform(broken,m.data,m.size,out));
        broken=chosen->graph;
        broken.edits[2].bytes[0]^=1;
        TEST(!transform(broken,m.data,m.size,out));
        const auto cached=tmp/"cache"/(std::string(chosen->graph.result)+".core");
        const auto stream=tmp/"package"/(std::string(chosen->table.result)+".stream");
        const auto original=[&](){
            applied=false;
            File returned(openW(src.c_str(),readOnly,sharing,nullptr,OPEN_EXISTING,0,nullptr));
            Mapping check(returned.h);
            TEST(!applied && check.size==m.size && digest(check.data,check.size,chosen->graph.source));
        };
        wcscpy_s(selectedTable,src.c_str());
        original();
        wcscpy_s(selectedTable,links.c_str());
        TEST(!fs::exists(cached) && !fs::exists(stream));
        for (unsigned pass=0;pass<2;++pass) {
            applied=false;
            File returned(pass==0 ? (*w)(src.c_str(),readOnly,sharing,nullptr,OPEN_EXISTING,0,nullptr)
                                   : (*a)(src.string().c_str(),readOnly,sharing,nullptr,OPEN_EXISTING,0,nullptr));
            Mapping check(returned.h);
            TEST(applied && check.size==chosen->graph.length && digest(check.data,check.size,chosen->graph.result));
            LARGE_INTEGER zero{},at{};
            TEST(SetFilePointerEx(returned.h,zero,&at,FILE_CURRENT) && at.QuadPart==0);
            TEST(verifyFile(cached.c_str(),chosen->graph.result));
            TEST(verifyFile(stream.c_str(),chosen->table.result,chosen->table.length));
            File cf(CreateFileW(stream.c_str(),readOnly,sharing,nullptr,OPEN_EXISTING,0,nullptr));
            Mapping cm(cf.h);
            TEST(digest(cm.data,chosen->table.size,chosen->table.source));
        }
        {std::ofstream bad(stream,std::ios::binary);bad<<"damaged private links";}
        original();
        TEST(fs::remove(stream));
        {std::ofstream bad(cached,std::ios::binary);bad<<"test damaged cache";}
        original();
        TEST(fs::remove(stream));
        TEST(fs::remove(cached));
        TEST(verifyFile(src.c_str(),chosen->graph.source));
        TEST(verifyFile(selectedTable,chosen->table.source));
        std::printf("PASS %s %s, original preserved, W build, A reuse, damaged cache fallback, output SHA-256\n",
            chosen->profile,chosen->outfit);
    }
    TEST(VirtualFree(image,0,MEM_RELEASE));
    TEST(fs::remove(tmp/"test.log"));
    TEST(fs::remove(tmp/"cache"));TEST(fs::remove(tmp/"package"));TEST(fs::remove(tmp));
}
}
int wmain(int argc,wchar_t** argv) {
    if (argc!=4) return 2;
    if (!wcscmp(argv[1],L"stage-bandit")) {
        TEST(fs::is_regular_file(argv[2]) && !fs::exists(argv[3]));
        wardrobe::Looks previous,check;
        TEST(wardrobe::readLooks(argv[2],previous));
        const auto porterLook=previous.porter;
        previous.figure=wardrobe::Figure::bandit;
        TEST(wardrobe::saveLooks(argv[3],previous));
        TEST(wardrobe::readLooks(argv[3],check) && check==previous && check.porter==porterLook);
        std::printf("PASS staged Bandit, existing Porter=%08llX preserved\n",porterLook);
        return 0;
    }
    if (!wcscmp(argv[1],L"loader")) loader(argv[2],argv[3]);
    else graph(argv[2],!wcscmp(argv[3],L"Trike10"));
}
