#pragma once
// Layouts verified against DS2.exe 1.10.89.0. No cached actor/model pointers.
namespace visibility {
constexpr u32 ManagerRva=0x623E4E0;
constexpr u32 FindComponentRva=0x11FFA0;
constexpr u32 BackpackTypeRva=0x435D5A0;
constexpr u32 RenderVisibilityRva=0x22A8D0;
constexpr u32 ModelShadowRva=0x33B480;
using FindComponent=u8* (*)(u8*,const u8*);
using RenderVisibility=void (*)(u8*,s32,u8);
using ModelShadow=void (*)(u8*,u8);

inline u8* equipment_info(u8* base) {
    u8* subspace=at<u8*>(base,0x623EA00);
    if(!subspace)return nullptr;
    u8* owner=at<u8*>(subspace,0x38);
    if(!owner)return nullptr;
    auto find=(FindComponent)(base+FindComponentRva);
    u8* equipment=find(owner+0x80,base+0x4355C00);
    if(!equipment)return nullptr;
    u8* weakBackpack=at<u8*>(equipment,0x2D8);
    return weakBackpack?weakBackpack+0x340:nullptr;
}
inline u8* gameplay_info(u8* base) {
    u8* players=at<u8*>(base,0x623DF40);
    if(!players)return nullptr;
    const s32 count=at<s32>(players,0x38);
    u8** entries=at<u8**>(players,0x40);
    if(!entries||count<=0||count>1024)return nullptr;
    auto find=(FindComponent)(base+FindComponentRva);
    for(s32 i=0;i<count;++i) {
        u8* player=entries[i];
        if(!player||at<u32>(player,0x70)!=0)continue;
        u8* actor=at<u8*>(player,0x48);
        if(!actor)return nullptr;
        u8* equipment=find(actor+0xA0,base+0x435ECE0);
        if(!equipment)return nullptr;
        u8* owner=at<u8*>(equipment,0x58);
        if(!owner)return nullptr;
        u8* backpack=find(owner+0x80,base+BackpackTypeRva);
        return backpack?backpack+0x360:nullptr;
    }
    return nullptr;
}
inline s32 context(u8* base,u8* info) {
    if(!base||!info)return -1;
    u8* manager=at<u8*>(base,ManagerRva);
    if(manager)for(s32 i=0;i<3;++i)
        if(at<u8*>(manager,0x45B0+(u32)i*8)==info)return i;
    if(equipment_info(base)==info)return 3;
    return gameplay_info(base)==info?4:-1;
}
struct Counts {u32 modules=0,charms=0,crystals=0,meshes=0;};
inline u32 hide_model(u8* base,u8* model) {
    if(!model)return 0;
    const s32 count=at<s32>(model,0x50);
    u8* nodes=at<u8*>(model,0x58);
    if(!nodes||count<=0||count>2048)return 0;
    // Validate every node before the native shadow setter, which traverses all
    // nodes without null checks. An incomplete model remains native this update.
    for(s32 i=0;i<count;++i) {
        u8* node=nodes+i*0x30;
        const s32 mesh=at<s32>(node,0x28);
        if(mesh<0)continue;
        u8* owner=at<u8*>(node,8);
        if(!owner||mesh>65535)return 0;
        u8* renderer=at<u8*>(owner,0xC8);
        if(!renderer||!at<u8*>(renderer,0x60))return 0;
    }
    ((ModelShadow)(base+ModelShadowRva))(model,0);
    u32 hidden=0;
    for(s32 i=0;i<count;++i) {
        u8* node=nodes+i*0x30;
        const s32 mesh=at<s32>(node,0x28);
        if(mesh<0)continue;
        u8* owner=at<u8*>(node,8);
        ((RenderVisibility)(base+RenderVisibilityRva))(at<u8*>(owner,0xC8),mesh,0);
        ++hidden;
    }
    return hidden;
}
inline u32 hide_tree(u8* base,u8* root) {
    if(!root)return 0;
    // Native Entity links: parent +80, first child +88, next sibling +90.
    // A bounded visited set also rejects cycles without retaining freed entities.
    u8* queue[128];queue[0]=root;u32 size=1,hidden=0;
    for(u32 current=0;current<size;++current) {
        u8* entity=queue[current];
        if(at<u64>(entity,0x98)&0x200)continue; // native removal flag
        hidden+=hide_model(base,at<u8*>(entity,0xD8));
        u8* child=at<u8*>(entity,0x88);
        for(u32 siblings=0;child&&siblings<128&&size<128;++siblings) {
            if(at<u8*>(child,0x80)!=entity)break;
            bool seen=false;
            for(u32 i=0;i<size;++i)if(queue[i]==child){seen=true;break;}
            if(seen)break;
            queue[size++]=child;
            child=at<u8*>(child,0x90);
        }
    }
    return hidden;
}
inline Counts hide_attachments(u8* base,u8* info) {
    Counts result;
    if(!at<u8*>(info,0x50F0))return result;
    for(u32 i=0;i<30;++i) {
        u8* record=at<u8*>(info,0x45B0+i*0x60);
        u8* entity=at<u8*>(info,0x45F8+i*0x60);
        if(!record||!record[0x18]||(record[0x1C]&1)||!entity)continue;
        u32 meshes=hide_tree(base,entity);
        result.modules+=meshes?1u:0u;result.meshes+=meshes;
    }
    for(u32 i=0;i<2;++i) {
        const u32 meshes=hide_tree(base,at<u8*>(info,0x5440+i*8));
        result.charms+=meshes?1u:0u;result.meshes+=meshes;
    }
    // F36130 loads DSBackpackComponentResource.ChiralCylinderEntity (+28)
    // and stores its created Entity at component+2B8. Require an exact owner
    // and info identity; NPC/detached/unrelated backpacks are not guessed.
    u8* owner=at<u8*>(info,0x50F0);
    auto find=(FindComponent)(base+FindComponentRva);
    u8* component=find(owner+0x80,base+BackpackTypeRva);
    if(component&&component+0x360==info) {
        const u32 meshes=hide_tree(base,at<u8*>(component,0x2B8));
        result.crystals=meshes?1u:0u;result.meshes+=meshes;
    }
    return result;
}
}
