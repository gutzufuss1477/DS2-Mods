#pragma once
#include "editor.h"
#include <memory>
#include <vector>
namespace wardrobe {
struct Scene;
struct Preview {
    std::shared_ptr<Scene> scenes[2];
    std::vector<DWORD> image;
    int w{},h{},lastX{},lastY{};
    float angle=-0.25f,zoom=1.0f,center=.89f;
    bool show=true,drag=false,dirty=true;
    bool scrolling{},lastMoving{};
    bool moving() const noexcept {return drag || scrolling;}
    Figure figure=Figure::sam;
    Bits look=0;
    unsigned baseRenders=0;
    void turn(float radians);
    void scale(float factor,float anchor);
    void move(int x,int y,int width,int height);
    void reset(bool rear=false);
    bool update(const wchar_t* file,const Looks& draft,int width,int height) noexcept;
};
}
