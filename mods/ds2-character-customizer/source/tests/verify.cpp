#define PORTER_TEST
#include "../src/plugin.cpp"
#include "../src/swimfit.h"
#include <filesystem>
#include <algorithm>
#include <string>
#include <fstream>
#include <cstdlib>
#define TEST(x) do { if(!(x)) {std::fprintf(stderr,"FAIL %d %s (error %lu)\n",__LINE__,#x,GetLastError());std::exit(1);} } while(false)

namespace fs=std::filesystem;
namespace {
using namespace porter;
constexpr DWORD readOnly=GENERIC_READ;
constexpr DWORD sharing=FILE_SHARE_READ|FILE_SHARE_DELETE;
void checkSwimLayout() {
    // Unlike the compute-skinned source mesh, the VS pass reads all
    // texture coordinates of a vertex from one slot with stride 8 or 12.
    for (const bool skin:{false,true}) {
        swim::Panel panel;
        panel.thirdUV=skin;
        for (unsigned i=0;i<5;++i) {
            swim::Vertex v{};
            v.uv[0]=swim::Word(11+i);v.uv[1]=swim::Word(21+i);
            v.uv1[0]=swim::Word(31+i);v.uv1[1]=swim::Word(41+i);
            panel.vertices.push_back(v);
        }
        panel.indices={0,1,2};
        swim::Bytes b(7,0xff);
        panel.emit(b);
        // 140 bytes of positions, 4 padding, 40 normals, 8 padding.
        const size_t start=7+192;
        const size_t stride=skin?12:8;
        const size_t index=start+(skin?64:48);
        TEST(b.size()==index+6);
        for (size_t i=0;i<panel.vertices.size();++i) {
            const auto row=b.data()+start+i*stride;
            TEST(std::memcmp(row,panel.vertices[i].uv,4)==0);
            TEST(std::memcmp(row+4,panel.vertices[i].uv1,4)==0);
            if (skin) TEST(std::memcmp(row+8,row+4,4)==0);
        }
        TEST(std::memcmp(b.data()+index,panel.indices.data(),6)==0);
    }
    puts("PASS  Swim VS layout, interleaved fabric and skin texture coordinates");
}
void loader(const wchar_t* mod,fs::path config) {
    checkSwimLayout();
    TEST(settings((config/"MaskedPorter.ini").c_str())==Mode::hood);
    TEST(verifyFile((config/"package.00.00.core").c_str(),selectorHash,selectorSize));
    TEST(verifySkin(config.c_str()));
    wardrobe::RoomSkin room{};
    configureRoom(room,true,(config/"MaskedPorter.ini").c_str());
    TEST(room.enabled && room.swim && !room.quickShower && !room.traceShower);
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
    {std::ofstream out(temp);out<<"[MaskedPorter]\nPrivateRoomSkin=1\nFragileSwim=1\n"
        "FragileQuickShower=1\nFragileDiagnostics=1\n";}
    room.quickShower=true;
    configureRoom(room,true,temp.c_str());
    TEST(room.enabled && room.swim && !room.quickShower && room.traceShower);
    configureRoom(room,false,temp.c_str());
    TEST(!room.enabled && !room.swim && !room.quickShower && !room.traceShower);
    {std::ofstream out(temp);out<<"[MaskedPorter]\nPrivateRoomSkin=1\nFragileSwim=0\n"
        "FragileQuickShower=1\nFragileDiagnostics=1\n";}
    configureRoom(room,true,temp.c_str());
    TEST(room.enabled && !room.swim && !room.quickShower && !room.traceShower);
    puts("PASS  H3 full playback with 1.1.0 settings, original shower and optional diagnostics");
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
void graph(const fs::path& dir,bool trike,const fs::path& config) {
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
        const auto pkg=tmp/"package";
        TEST(!verifySkin(packageFolder));
        TEST(fs::copy_file(config/skinName,pkg/skinName));
        TEST(verifySkin(packageFolder));
        fs::resize_file(pkg/skinName,100);
        TEST(!verifySkin(packageFolder));
        TEST(fs::remove(pkg/skinName));
        TEST(!prepareLayers(dir.c_str(),packageFolder));
        TEST(fs::copy_file(config/panelsName,pkg/panelsName));
        {std::fstream bad(pkg/panelsName,std::ios::in|std::ios::out|std::ios::binary);
         const int first=bad.get();TEST(first!=EOF);bad.seekp(0);bad.put(char(first^1));}
        TEST(!prepareLayers(dir.c_str(),packageFolder));
        TEST(fs::remove(pkg/panelsName));
        TEST(fs::copy_file(config/panelsName,pkg/panelsName));
        TEST(!prepareLayers(tmp.c_str(),packageFolder));
        TEST(prepareLayers(dir.c_str(),packageFolder));
        TEST(fs::remove(pkg/panelsName));
        TEST(prepareLayers(tmp.c_str(),packageFolder));
        const auto layers=fs::directory_iterator(tmp/"package")->path();
        TEST(verifyFile(layers.c_str(),"285dd47b49b06d7dc1a524b7b87c05f1e69be6ad7961b385d0eed3d972b33297",20240834));
        fs::resize_file(layers,100);
        TEST(!prepareLayers(dir.c_str(),packageFolder) && fs::file_size(layers)==100);
        TEST(fs::remove(layers));
        TEST(!prepareScanner(tmp.c_str(),packageFolder));
        TEST(prepareScanner(dir.c_str(),packageFolder));
        const auto scanner=fs::directory_iterator(tmp/"package")->path();
        TEST(scanner.filename()==std::string(scannerRecipe().result)+".core");
        TEST(verifyFile(scanner.c_str(),scannerRecipe().result,scannerRecipe().length));
        TEST(prepareScanner(tmp.c_str(),packageFolder));
        fs::resize_file(scanner,100);
        TEST(!prepareScanner(dir.c_str(),packageFolder) && fs::file_size(scanner)==100);
        TEST(fs::remove(scanner));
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
    // Rehearse the upgrade in isolation. Only use local copies of the
    // exact graph and table from the specified previous releases.
    struct Cache {const wchar_t* variable;const char* version;const char* graph;const char* table;};
    const Cache prior[]={
        {L"PORTER_TEST_CACHE_110","1.1.0",
         trike?"37ba09e46f93ddb8d98af225f26b86fd2ee5a4f520ca326691dfbec2a20b5b84":"8efb770618d65b85e4fc7d83af5c19d0831b8af11dbf061f39cd9650a9a05574",
         trike?"2d74d97833c548c3259ce69534d4066a897e11504208e6dee87d54150e1c3c58":"535ddbbed0e704bc1d40e7189999c703d003222de4e0a6c6e8f92c53ab6857d1"},
        {L"PORTER_TEST_CACHE_100","1.0",
         trike?"35dfbbd12f4e2b3cd646d822f6fcb6cb667a0f61a0c8908906fd5d62b7efcb25":"bc01cff25ef0fab689479cfee213eb96d647fa097731a32af458cddc75093e73",
         trike?"20846c9a7a980392c9550e5f0db445fef27958ce5b970ce034da0dc595906683":"26c071f659bd67a1af40db9e791822953f26ccfc1ea803366bb4f9e9acc5277d"},
        {L"PORTER_TEST_CACHE_110_RC2","1.1.0-rc2",
         trike?"fe544316a23da9b7282eeece8f811ace4f7115cb255fa08fc8772a0c75a99e58":"86461b38a425a144ae9dd043558dadc96ddac98d6f7a5a1e8b0c95b7c1bb3641",
         trike?"cc5333d1b8dc727778042c9ef20d5aa54c4eefc1ea296d345e1a9378e56d60bd":"5a827797e151eb9defc4ecd5993c9753f547306c1d43deebbaa3eda9413c2bab"},
        {L"PORTER_TEST_CACHE_110_RC1","1.1.0-rc1",
         trike?"b5a642ea392639d606b54070c7daafb7af10a861b3b27ad6a34a7bba75be0e88":"af42ac55835bcf7efe11e88bd7866f2dd629a6bcc55aaef9edc56949e3ef0b28",
         trike?"f2b9b1efe4401c2313b25a822724423919d4dfff5c16752eede133c6364a48a7":"94f093e89586f4233f97e68022016a5a3082794abfad168eb2cce93e0f46c811"}
    };
    const auto previousCaches=[&](bool staging) {
        for (const auto& prev:prior) {
            wchar_t oldDir[1024]{};
            const DWORD oldLen=GetEnvironmentVariableW(prev.variable,oldDir,1024);
            TEST(oldLen<1024);
            if (!oldLen) continue;
            const auto oldCore=tmp/"cache"/(std::string(prev.graph)+".core");
            const auto oldStream=tmp/"package"/(std::string(prev.table)+".stream");
            if (staging) {
                fs::create_directory(tmp/"cache");
                TEST(fs::copy_file(fs::path(oldDir)/(trike?"Trike10-Editor.core":"Steam-Editor.core"),oldCore));
                TEST(fs::copy_file(fs::path(oldDir)/oldStream.filename(),oldStream));
            }
            TEST(verifyFile(oldCore.c_str(),prev.graph) && verifyFile(oldStream.c_str(),prev.table));
            if (!staging) {
                TEST(fs::remove(oldCore) && fs::remove(oldStream));
                std::printf("PASS  %s content cache retained byte for byte after upgrade\n",prev.version);
            }
        }
    };
    previousCaches(true);
    for (bool withScanner:{false,true}) for (Mode testMode:{Mode::hood,Mode::vest,Mode::bandit,Mode::room,Mode::swim,Mode::editor}) {
        mode=testMode;
        wardrobe::state.scan.enabled=withScanner;
        const auto chosen=choose(mode,m.data,m.size,withScanner);
        if (withScanner && (mode==Mode::hood || mode==Mode::vest || mode==Mode::bandit)) {
            TEST(!chosen);continue;
        }
        TEST(chosen && !strcmp(chosen->profile,trike?"Trike10":"Steam"));
        TEST(!strcmp(chosen->outfit,testMode==Mode::swim?"Swim":testMode==Mode::room?"Room":testMode==Mode::editor?"Editor":
                     testMode==Mode::bandit?"Bandit":testMode==Mode::vest?"Vest":"Hood"));
        TEST(!choose(mode,m.data,m.size-1,withScanner));
        std::vector<BYTE> out;
        TEST(transform(chosen->graph,m.data,m.size,out));
        TEST(!choose(mode,out.data(),static_cast<DWORD>(out.size()),withScanner));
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
            // A self-consistent graph digest can still point at an old
            // stream. Verify the private path against the actual chosen table.
            const std::string path="cache:package/masked_porter/"+std::string(chosen->table.result)+".stream";
            TEST(std::search(check.data,check.data+check.size,path.begin(),path.end())!=check.data+check.size);
            const std::string head="cache:package/masked_porter/"+std::string(scannerRecipe().result)+".core";
            TEST((std::search(check.data,check.data+check.size,head.begin(),head.end())!=check.data+check.size)==withScanner);
            const std::string skin="cache:package/masked_porter/c82c1f03f5504322f3426844ba7f0c188730810d7d4b4e2278c3dfb285ca1a42.stream";
            auto skinRef=std::search(check.data,check.data+check.size,skin.begin(),skin.end());
            TEST((skinRef!=check.data+check.size)==(mode==Mode::swim));
            if (skinRef!=check.data+check.size) {
                TEST(std::search(skinRef+skin.size(),check.data+check.size,skin.begin(),skin.end())==check.data+check.size);
                if (withScanner)
                    TEST(skinRef<std::search(check.data,check.data+check.size,head.begin(),head.end()));
            }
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
        std::printf("PASS %s %s scanner=%u, original preserved, W build, A reuse, damaged cache fallback, output SHA-256\n",
            chosen->profile,chosen->outfit,unsigned(withScanner));
    }
    TEST(VirtualFree(image,0,MEM_RELEASE));
    previousCaches(false);
    TEST(fs::remove(tmp/"test.log"));
    TEST(fs::remove(tmp/"cache"));TEST(fs::remove(tmp/"package"));TEST(fs::remove(tmp));
}
}
int wmain(int argc,wchar_t** argv) {
    if (argc==5 && !wcscmp(argv[1],L"graph")) {
        graph(argv[2],!wcscmp(argv[3],L"Trike10"),argv[4]);
        return 0;
    }
    if (argc!=4) return 2;
    if (!wcscmp(argv[1],L"upgrade-profile")) {
        TEST(fs::is_regular_file(argv[2]) && !fs::exists(argv[3]));
        wardrobe::Looks previous,loaded,check;
        TEST(wardrobe::readLooks(argv[2],previous));
        TEST(wardrobe::readStartup(argv[2],loaded) && loaded.sam() && !loaded.preset);
        previous.figure=wardrobe::Figure::sam;
        previous.preset=false;
        TEST(loaded==previous);
        TEST(wardrobe::saveLooks(argv[3],loaded));
        TEST(wardrobe::readStartup(argv[3],check) && loaded==check);
        return 0;
    }
    if (!wcscmp(argv[1],L"test-profile")) {
        wardrobe::Looks look,loaded;
        TEST(!fs::exists(argv[3]));
        look.porter|=wardrobe::raincoat|wardrobe::npcHead;
        if (!fs::exists(argv[2])) {
            TEST(wardrobe::readStartup(argv[2],loaded) && loaded.sam());
        } else {
            TEST(wardrobe::readStartup(argv[2],loaded) && loaded.sam());
            loaded.figure=wardrobe::Figure::porter;
            TEST(loaded==look);
        }
        TEST(wardrobe::saveLooks(argv[3],look));
        TEST(wardrobe::readStartup(argv[3],loaded) && loaded==look);
        return 0;
    }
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
    else return 2;
}
