#pragma once
#include "life.h"
#include "capture.h"

namespace prune::life {
// Only called by an explicit --verify observer. No files, raw input or pointer coordinates.
class View {
    struct Snapshot {volatile LONG generation; LONG bytes; char text[65528];};
    static_assert(sizeof(Snapshot)==65536);
    HANDLE map=nullptr;
    Snapshot* page=nullptr;
    double due=0;
public:
    ~View(){close();}
    void close(){
        if(page)UnmapViewOfFile(page);
        if(map)CloseHandle(map);
        page=nullptr;map=nullptr;
    }
    bool open(){
        if(page)return true;
        map=FrameCapture::create(L"Life",sizeof(Snapshot));
        if(!map)return false;
        page=static_cast<Snapshot*>(MapViewOfFile(map,FILE_MAP_WRITE,0,0,sizeof(Snapshot)));
        if(!page){close();return false;}
        due=0;return true;
    }
    void publish(double now,const Life& life,Context w){
        if(!page||now<due)return;
        due=now+.12;
        const Text data=life.report(w);
        if(data.size()>sizeof(page->text))return;
        InterlockedIncrement(&page->generation);
        page->bytes=LONG(data.size());
        std::memcpy(page->text,data.data(),data.size());
        InterlockedIncrement(&page->generation);
    }
};
}
