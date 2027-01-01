#pragma once
#include "panel.h"

namespace sky {
// Backing store lives on the UI thread. The cursor is composited separately
// so a raw motion packet never forces the fonts and landscape to be rebuilt.
class Surface {
    HDC memory{};
    HBITMAP bitmap{};
    HGDIOBJ previous{};
    BYTE* pixels{};
    int w{},h{};
    RECT oldCursor{};
    bool dirty=true;
    void clear(){
        if(previous)SelectObject(memory,previous);
        if(bitmap)DeleteObject(bitmap);
        if(memory)DeleteDC(memory);
        memory=nullptr;bitmap=nullptr;previous=nullptr;pixels=nullptr;
    }
    bool prepare(HDC dc,int cx,int cy){
        if(pixels&&w==cx&&h==cy)return true;
        clear();
        dirty=true;w=cx;h=cy;
        BITMAPINFO info{};
        auto& header=info.bmiHeader;
        header.biSize=sizeof(header);header.biWidth=w;header.biHeight=-h;
        header.biPlanes=1;header.biBitCount=32;header.biCompression=BI_RGB;
        memory=CreateCompatibleDC(dc);
        void* data{};
        bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&data,nullptr,0);
        if(!bitmap||!memory||!data)return false;
        previous=SelectObject(memory,bitmap);
        if(!previous)return false;
        pixels=static_cast<BYTE*>(data);
        return true;
    }
    RECT cursor()const{
        if(panel.away||panel.device!=Device::mouse)return {};
        return {MulDiv(panel.x-5,w,width),MulDiv(panel.y-5,h,height),
                MulDiv(panel.x+22,w,width),MulDiv(panel.y+28,h,height)};
    }
public:
    Panel panel{};
    Surface()=default;
    Surface(const Surface&)=delete;
    Surface& operator=(const Surface&)=delete;
    ~Surface(){clear();}
    void invalidate(){dirty=true;}
    void refresh(HWND overlay,bool full){
        if(full||!pixels){
            dirty=true;
            InvalidateRect(overlay,nullptr,FALSE);
        }else{
            const auto pointer=cursor();
            InvalidateRect(overlay,&oldCursor,FALSE);
            InvalidateRect(overlay,&pointer,FALSE);
        }
        UpdateWindow(overlay);
    }
    bool draw(HDC dc,int cx,int cy,const RECT& r){
        if(cx<=0||cy<=0)return false;
        if(!prepare(dc,cx,cy)){
            Gdiplus::Graphics canvas(dc);panel.paint(canvas,cx,cy);
            return false;
        }
        const bool rebuilt=dirty;
        if(dirty){
            GdiFlush();
            Gdiplus::Bitmap image(w,h,w*4,PixelFormat32bppPARGB,pixels);
            Gdiplus::Graphics canvas(&image);
            panel.paint(canvas,w,h,false);
            dirty=false;
        }
        BitBlt(dc,r.left,r.top,r.right-r.left,r.bottom-r.top,memory,r.left,r.top,SRCCOPY);
        oldCursor=cursor();
        if(!IsRectEmpty(&oldCursor)){
            Gdiplus::Graphics screen(dc);
            panel.paintPointer(screen,w,h);
        }
        return rebuilt;
    }
};
}
