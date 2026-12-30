#define TRIKE_TEST
#include "garage.cpp"
namespace instance {addr fakeManager=0;}
#include <vector>
#include <thread>
#include <string>
#include "ds-offline.h"
constexpr unsigned long long positions[]={0,30187520,50597888,441548800};
alignas(4096) Byte block[65536]{},want[65536]{},stockBlock[65536]{};
unsigned reads=0;
bool referenceBytes(const wchar_t* path,unsigned long long at,Byte* dest){
    FILE* fp=nullptr;
    if(_wfopen_s(&fp,path,L"rb") || !fp)return false;
    bool valid=_fseeki64(fp,static_cast<__int64>(at),SEEK_SET)==0 && fread(dest,1,sizeof(block),fp)==sizeof(block);
    fclose(fp);return valid;
}
bool readPayload(IDStorageFactory* factory,IDStorageFile* file,unsigned i){
    const auto profile=view::composition::selected;
    const auto pos=i==1&&profile?profile->links.bytes-4096ull:positions[i];
    if(!referenceBytes(view::composition::resolve(i),pos,want))return false;
    if(!i){
        if(!referenceBytes(view::originals[i],pos,stockBlock)||!memcmp(stockBlock,want,sizeof(block)))return false;
    }else if(pos+sizeof(block)<=view::sizes[0][i]||
             pos+sizeof(block)>(i==1&&profile?profile->resultLinks.bytes:view::sizes[1][i]))return false;
    IDStorageQueue* q=nullptr;
    IDStorageStatusArray* status=nullptr;
    DSTORAGE_QUEUE_DESC cfg{};
    cfg.SourceType=DSTORAGE_REQUEST_SOURCE_FILE;
    cfg.Capacity=DSTORAGE_MIN_QUEUE_CAPACITY;
    cfg.Priority=DSTORAGE_PRIORITY_NORMAL;
    if(FAILED(factory->CreateQueue(&cfg,IID_PPV_ARGS(&q))))return false;
    if(FAILED(factory->CreateStatusArray(1,"ReverseTrike",IID_PPV_ARGS(&status)))){q->Release();return false;}
    DSTORAGE_REQUEST r{};
    r.Options.SourceType=DSTORAGE_REQUEST_SOURCE_FILE;
    r.Options.DestinationType=DSTORAGE_REQUEST_DESTINATION_MEMORY;
    r.Source.File.Source=file;r.Source.File.Offset=pos;r.Source.File.Size=sizeof(block);
    r.Destination.Memory.Buffer=block;r.Destination.Memory.Size=sizeof(block);
    r.UncompressedSize=sizeof(block);
    memset(block,0,sizeof(block));
    q->EnqueueRequest(&r);
    q->EnqueueStatus(status,0);
    q->Submit();
    for(unsigned j=0;j<5000 && !status->IsComplete(0);++j)Sleep(1);
    bool ok=status->IsComplete(0) && status->GetHResult(0)==S_OK && !memcmp(block,want,sizeof(block));
    q->Close();status->Release();q->Release();
    if(ok)++reads;
    return ok;
}
BY_HANDLE_FILE_INFORMATION fileInfo{},returned{};
bool sameFile(const BY_HANDLE_FILE_INFORMATION& a,const BY_HANDLE_FILE_INFORMATION& b){
    return a.dwVolumeSerialNumber==b.dwVolumeSerialNumber && a.nFileIndexHigh==b.nFileIndexHigh &&
        a.nFileIndexLow==b.nFileIndexLow && a.nFileSizeHigh==b.nFileSizeHigh && a.nFileSizeLow==b.nFileSizeLow;
}
bool reference(const wchar_t* path){
    auto h=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    const bool ok=GetFileInformationByHandle(h,&fileInfo)!=0;CloseHandle(h);return ok;
}
__declspec(noinline) unsigned __fastcall dsFile(void* object,const wchar_t* path){
    // The only test inputs are package paths in the local fixture.
    auto* factory=static_cast<IDStorageFactory*>(object);
    IDStorageFile* resource=nullptr;
    HRESULT hr=factory->OpenFile(path,IID_PPV_ARGS(&resource));
    if(FAILED(hr) || !resource){fprintf(stderr,"Storage open error %lx\n",static_cast<unsigned long>(hr));return 0;}
    hr=resource->GetFileInformation(&returned);
    for(unsigned i=0;i<4;++i)if(!_wcsicmp(path,view::composition::resolve(i)) && !readPayload(factory,resource,i))hr=E_FAIL;
    resource->Release();
    return SUCCEEDED(hr)?719u:0u;
}
unsigned __fastcall reject(void*,const wchar_t*){return 0;}

#define CHECK(x) do{ if(!(x)){fprintf(stderr,"failed at %d %s\n",__LINE__,#x);return 1;} }while(0)
unsigned paid{},confirmed{};
void __fastcall countPay(void*){++paid;}
void __fastcall countConfirm(void*){++confirmed;}
bool testGarage(){
    Byte s[0x240]{},ui[0x140]{};
    auto& a=*rows(s);Row test[6]{};
    s[0x21]=1;
    a={2,5,test,0};
    test[0].kind=2;test[0].recipe=ui;test[0].preset=-1;
    test[1].kind=1;test[1].recipe=ui;test[1].preset=-1;
    void* state=s;memcpy(ui+0xd8,&state,8);
    Row before[2];memcpy(before,test,sizeof(before));
    confirmGame=countConfirm;payGame=countPay;
    if(append(a)!=2||memcmp(before,test,sizeof(before))||a.count!=4||append(a)!=-1)return false;
    if(!appendRoadster(a,2)||a.count!=5||appendRoadster(a,2)||findRow(a,carMarker)!=4||
       findRow(a)!=2||findRow(a,transporterMarker)!=3||memcmp(before,test,sizeof(before)))return false;
    a.selected=4;updateSelection(s);
    Byte carType=1,storedCar=17;
    displayed=0;
    if(!selected(s,carMarker)||wantReverse()||!refreshForVariant(0xc20bf8,&carType,&carType)||
       refreshForVariant(0xc20b7d,&storedCar,&storedCar))return false;
    displayed=3;
    if(refreshForVariant(0xc20bf8,&carType,&carType))return false;
    for(int stateValue=0;stateValue<5;stateValue++){
        s[0x124]=Byte(stateValue);s[0xd3]=1;confirm(ui);
        if(s[0xd3]||confirmed)return false;
        s[0xd3]=1;payment(ui);
        if(s[0xd3]||paid||s[0x124]!=stateValue)return false;
    }
    a.selected=1;updateSelection(s);
    if(!refreshForVariant(0xdf4619,&carType,&carType)||blockRoadster(s))return false;
    displayed=0;a.count=4;test[4]={};
    test[1].kind=2;if(appendRoadster(a,2))return false;test[1].kind=1;
    if(findRow(a)!=2 || findRow(a,transporterMarker)!=3 ||
       test[3].status!=test[0].status || test[3].recipe!=test[0].recipe)return false;
    for(int status=0;status<5;++status){
        a.selected=3;s[0x124]=Byte(status);s[0xd3]=1;
        updateSelection(s);confirm(ui);
        if(s[0xd3]||wantReverse()||selected(s)||!selected(s,transporterMarker))return false;
        s[0xd3]=1;payment(ui);
        if(s[0xd3]||s[0x124]!=status||paid||confirmed)return false;
    }
    if(test[2].status!=test[0].status||test[2].recipe!=test[0].recipe)return false;
    view::seen=1;view::failed=false;
    for(int i:{0,1,2,0,2,1}){
        for(Byte stateValue:{Byte(0),Byte(1),Byte(2),Byte(3),Byte(4)}){
            a.selected=i;s[0x124]=stateValue;s[0xd3]=1;
            updateSelection(s);confirm(ui);payment(ui);
            if(wantReverse()!=(i==2)||s[0x124]!=stateValue||s[0xd3]!=(i!=2))return false;
        }
    }
    if(paid!=20||confirmed!=20)return false;
    a.selected=2;updateSelection(s);s[0x21]=3;
    if(wantReverse()||gate(ui))return false;
    s[0x21]=1;view::failed=true;
    if(wantReverse()||!gate(ui))return false;
    view::failed=false;view::seen=0;
    if(wantReverse())return false;
    a.count=5;a.capacity=5;test[2]={};test[3]={};
    if(append(a)!=-1)return false;
    if(growIfFull(a,[](Row*,size_t)->Row*{return nullptr;})||a.data!=test||a.capacity!=5)return false;
    static Row moved[7];
    for(int j=2;j<5;j++){test[j].preset=j-2;test[j].items=&test[j];test[j].parts=1;}
    if(!growIfFull(a,[](Row* old,size_t n)->Row*{
        if(n!=336)return nullptr;
        memcpy(moved,old,240);return moved;
    })||append(a)!=5||a.count!=7||memcmp(moved,test,240)||
       findRow(a)!=5||findRow(a,transporterMarker)!=6)return false;
    a={4,5,test,0};
    if(growIfFull(a,[](Row*,size_t)->Row*{return nullptr;})||append(a)!=4||
        findRow(a)!=4||findRow(a,transporterMarker)!=-1||a.count!=5)return false;
    test[4]={};a={4,5,test,0};
    if(!growIfFull(a,[](Row* old,size_t n)->Row*{
        if(n!=288)return nullptr;
        memcpy(moved,old,192);return moved;
    })||append(a)!=4||a.count!=6||findRow(a)!=4||findRow(a,transporterMarker)!=5)return false;
    puts("OK 3 distinct motorcycles, locked purchase, 5 material states, 4/5 stock rows, presets and allocation fallback");
    a.data=test;
    a.count=1;test[0].preset=1;
    if(append(a)!=-1)return false;
    test[0].preset=-1;test[0].items=s;
    if(append(a)!=-1)return false;
    test[0].items=nullptr;test[0].kind=1;
    if(append(a)!=-1)return false;
    Byte kind=2,truck=1;
    if(!changePreview(0xdf4619,&kind,true,false)||!changePreview(0xdf465d,&kind,false,true)||
       changePreview(0xdf4619,&truck,true,false)||changePreview(0xdf4619,&kind,false,false)||
       changePreview(0x91,&kind,true,false))return false;
    selection.store(nullptr);
    void* mem=VirtualAlloc(nullptr,0x20000,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    if(!mem)return false;
    Byte* h=static_cast<Byte*>(mem);
    auto table=reinterpret_cast<void**>(h+0x100);
    unsigned size=5751,gid=24083;
    memcpy(h+0x40,&size,4);memcpy(h+0x44,&size,4);
    memcpy(h+0x48,&table,8);memcpy(h+0x64,&gid,4);
    auto stock=h+0x10000,addon=stock+0x400;
    table[2]=stock;table[5721]=addon;
    memcpy(stock+16,view::bikeKey,16);memcpy(addon+16,view::trikeKey,16);
    if(sibling(stock)!=addon || sibling(addon))return false;
    auto icon=stock+0x800;
    table[5747]=icon;
    addr vtable=0x10000;
    unsigned w=256,hgt=160;
    memcpy(icon,&vtable,sizeof(vtable));
    memcpy(icon+16,view::iconKey,16);
    memcpy(icon+0x24,&w,4);memcpy(icon+0x28,&hgt,4);
    if(sibling(stock,true)!=icon||sibling(stock)!=addon)return false;
    table[5744]=stock+0xc00;memcpy(stock+0xc10,view::hitcKey,16);
    table[5748]=stock+0xd00;memcpy(stock+0xd00,icon,0x38);
    memcpy(stock+0xd10,view::hitcIcon,16);
    const unsigned oldSeen=view::seen.exchange(1);
    const bool oldFailed=view::failed.exchange(false);
    auto truck0=stock+0x1000,car=stock+0x1400,art=stock+0x1800;
    table[3]=truck0;table[5749]=car;table[5750]=art;
    memcpy(truck0,&vtable,8);memcpy(car,&vtable,8);memcpy(art,icon,0x38);
    memcpy(truck0+16,view::truckKey,16);memcpy(car+16,view::roadKey,16);memcpy(art+16,view::roadIcon,16);
    if(carAsset(truck0,false)!=car||carAsset(truck0,true)!=art||carAsset(stock,false))return false;
    art[16]^=1;
    if(carAsset(truck0,true)||carAsset(truck0,false)!=car)return false;
    car[16]^=1;
    if(carAsset(truck0,false))return false;
    view::seen=oldSeen;view::failed=oldFailed;
    puts("OK Roadster, 5th row, normal truck return, vehicle and icon isolation, confirmation and payment blocked when unavailable");
    if(sibling(stock,true,true)!=table[5748]||sibling(stock,false,true)!=table[5744]||
       !changePreview(0xdf4619,&kind,2,1)||changePreview(0xdf4619,&kind,2,2))return false;
    stock[0xd10]^=1;
    if(sibling(stock,true,true)||sibling(stock,true)!=icon)return false;
    icon[19]^=1;
    if(sibling(stock,true)||sibling(stock)!=addon)return false;
    icon[19]^=1;icon[0x28]^=4;
    if(sibling(stock,true))return false;
    icon[0x28]^=4;
    addon[17]^=4;
    if(sibling(stock)||sibling(stock,true))return false;
    addon[17]^=4;h[0x40]^=1;
    if(sibling(stock))return false;
    VirtualFree(mem,0,MEM_RELEASE);
    return true;
}
#include "test_flow.inl"
#include "test_cargo.inl"
#include "test_front.inl"
#include "test_seat8.inl"
#include "test_hands9.inl"
#include "test_compose.inl"
int wmain(int argc,wchar_t** argv){
    setvbuf(stdout,nullptr,_IONBF,0);
    CHECK(argc==5||argc==9);
    CHECK(portable::locations(argv[1],argv[3]));
    CHECK(view::builder::verifyGame());
    portable::module=LoadLibraryExW(argv[2],nullptr,LOAD_LIBRARY_AS_IMAGE_RESOURCE|LOAD_LIBRARY_AS_DATAFILE);
    CHECK(portable::module);
    CHECK(view::paths(argv[1],false));
    const unsigned expectedMask=unsigned(_wtoi(argv[4]));
    if(expectedMask==98){
        CHECK(GetFileAttributesW(registryName)!=INVALID_FILE_ATTRIBUTES);
        CHECK(records::load(registryName));records::usable=true;
        CHECK(records::canBuild());
        for(unsigned k=0;k<records::book.header.count;++k)
            CHECK(records::variant(records::book.hashes[k])==records::Kind::Standard);
        printf("OK existing 0.9 file: %u original keys, no variant conflicts\n",records::book.header.count);
        CloseHandle(records::lease);return 0;
    }
    if(expectedMask==99){
        // Mismatch only the final source to ensure nothing is published.
        CHECK(wcscpy_s(view::originals[3],argv[1])==0);
        CHECK(!view::builder::ready() && view::failed.load() && !view::builder::rebuilt);
        CHECK(!view::builder::ready());
        for(auto& file:view::cache)CHECK(GetFileAttributesW(file)==INVALID_FILE_ATTRIBUTES);
        puts("OK incompatible base rejected, no output created");return 0;
    }
    const auto start=GetTickCount64();
    std::atomic<unsigned> joined{};
    std::thread readers[4];
    for(auto& worker:readers)worker=std::thread([&joined](){if(view::builder::ready())++joined;});
    for(auto& worker:readers)worker.join();
    CHECK(joined==4 && view::builder::complete.load());
    CHECK(view::builder::rebuilt==expectedMask);
    printf("OK cache mask %u, %llu ms, 4 simultaneous first readers\n",view::builder::rebuilt,GetTickCount64()-start);
    FreeLibrary(portable::module);portable::module=nullptr;
    CHECK(testGarage());
    CHECK(flowTest()==0);
    CHECK(cargoTest::run()==0);
    CHECK(frontTest()==0);
    CHECK(testSeat::run()==0);
    CHECK(testHands::run()==0);
    puts("OK garage gates, real material states, private UITexture, locked and full lists, adjacent bike selections, stock and truck, 5751-object group identity");
    HANDLE f=CreateFileW(argv[1],GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    CHECK(f!=INVALID_HANDLE_VALUE);
    HANDLE map=CreateFileMappingW(f,nullptr,PAGE_READONLY|SEC_IMAGE_NO_EXECUTE,0,0,nullptr);
    CHECK(map);
    auto base=static_cast<const Byte*>(MapViewOfFile(map,FILE_MAP_READ,0,0,0));
    CHECK(base && validImage(base));
    CHECK(!validImage(reinterpret_cast<const Byte*>(GetModuleHandleW(nullptr))));
    for(auto& site:sites){
        LPVOID saved=nullptr;
        CHECK(MH_Initialize()==MH_OK);
        auto fnSite=const_cast<Byte*>(base+site.rva);
        // Check relocation on this version's exact prologues without running any game code.
        void* code=VirtualAlloc(nullptr,4096,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
        CHECK(code);memcpy(code,fnSite,64);DWORD old=0;
        CHECK(VirtualProtect(code,4096,PAGE_EXECUTE_READ,&old));
        CHECK(MH_CreateHook(code,reinterpret_cast<void*>(countPay),&saved)==MH_OK);
        CHECK(MH_Uninitialize()==MH_OK);
        VirtualFree(code,0,MEM_RELEASE);
    }
    UnmapViewOfFile(base);CloseHandle(map);CloseHandle(f);
    CHECK(view::paths(argv[1],true));
    // Animation fixtures simulate fully loaded archives. Start the I/O test fresh.
    view::seen=0;view::failed=false;enabled=false;
    if(argc==9){
        CHECK(companionTest::start(argv[5],argv[6],_wtoi(argv[7]),unsigned(_wtoi(argv[8])))==0);
        if(view::failed)return 0;
    }
    std::wstring exe=argv[1],dir=exe.substr(0,exe.rfind(L'\\')+1);
    puts("DirectStorage 1.2");
    CHECK(SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_APPLICATION_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32));
    wchar_t app[1024]{};CHECK(GetModuleFileNameW(nullptr,app,1024));
    std::wstring appdir=app;appdir.resize(appdir.rfind(L'\\')+1);
    const auto dll=LoadLibraryW((appdir+L"dstorage.dll").c_str());
    CHECK(dll);
    decltype(&DStorageGetFactory) init=nullptr;
    auto fn=GetProcAddress(dll,"DStorageGetFactory");CHECK(fn);
    memcpy(&init,&fn,sizeof(init));
    IDStorageFactory* factory=nullptr;
    puts("factory test in offline host");
    const auto hrFactory=init(IID_PPV_ARGS(&factory));
    printf("factory=%lx error=%lu\n",static_cast<unsigned long>(hrFactory),GetLastError());
    CHECK(SUCCEEDED(hrFactory) && factory);
    wchar_t core[1024]{};
    HMODULE coreMod=GetModuleHandleW(L"DStorageCore.dll");
    CHECK(coreMod && GetModuleFileNameW(coreMod,core,1024));
    CHECK(!_wcsicmp(core,(appdir+L"DStorageCore.dll").c_str()));
    CHECK(MH_Initialize()==MH_OK);
    LPVOID direct=nullptr;
    CHECK(MH_CreateHook(reinterpret_cast<void*>(dsFile),reinterpret_cast<void*>(view::archive),&direct)==MH_OK);
    view::gameOpen=reinterpret_cast<view::ArchiveOpen>(direct);
    CHECK(MH_EnableHook(reinterpret_cast<void*>(dsFile))==MH_OK);
    view::ArchiveOpen volatile request=dsFile;
    for(unsigned i=0;i<4;++i){
        const std::wstring baseDir=dir+L"LocalCacheWinGame\\package\\";
        std::wstring other=baseDir+L"l200_aus\\"+view::names[i];
        CHECK(view::lookup(other.c_str())==-1);
        CHECK(view::lookup(view::cache[i])==-1 && view::lookup(view::originals[i])==int(i));
        CHECK(view::lookup((std::wstring(view::originals[i])+L".bkst14.previous").c_str())==-1);
        CHECK(reference(view::composition::resolve(i)));
        const auto native=view::openW(view::originals[i],GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        CHECK(native!=INVALID_HANDLE_VALUE && GetFileInformationByHandle(native,&returned) && sameFile(returned,fileInfo));
        CloseHandle(native);
        CHECK(!view::readAccess(GENERIC_WRITE,OPEN_EXISTING,0)&&!view::readAccess(GENERIC_READ,CREATE_ALWAYS,0));
        CHECK(view::lookup((std::wstring(L"LocalCacheWinGame\\package\\")+view::names[i]).c_str())==int(i));
        CHECK(request(factory,view::originals[i])==719u && sameFile(returned,fileInfo));
        CHECK(reference(view::originals[i]) && !sameFile(returned,fileInfo));
        std::wstring variant=std::wstring(L"\\\\?\\")+view::originals[i];
        CHECK(reference(view::composition::resolve(i)) && request(factory,variant.c_str())==719u && sameFile(returned,fileInfo));
        if(GetFileAttributesW(other.c_str())!=INVALID_FILE_ATTRIBUTES){
            CHECK(reference(other.c_str()) && request(factory,other.c_str())==719u && sameFile(returned,fileInfo));
        }
        printf("IDStorageFile %u original excluded, cache file identity matched.\n",i);
    }
    CHECK(view::seen==15 && view::hits==8 && !view::failed && reads==8);
    puts("OK 8 DirectStorage reads and 4 Win32 reads");
    CHECK(MH_DisableHook(reinterpret_cast<void*>(dsFile))==MH_OK);
    view::seen=0;view::gameOpen=reject;
    CHECK(view::archive(nullptr,view::originals[2])==0 && view::failed && view::seen==0);
    factory->Release();CHECK(MH_Uninitialize()==MH_OK);
    return 0;
}
