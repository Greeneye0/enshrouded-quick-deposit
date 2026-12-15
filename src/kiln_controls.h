#pragma once
// Optional client controls. No SDK or loader imports. Shared section owned by
// the companion. Never retain a view between polls (unload destroys it).
#include <windows.h>
#include <string>
#include <cstdio>
#include <cstring>
#include <atomic>
namespace kiln_controls {
inline std::wstring assets, saves, library;
inline const wchar_t* Storage(const wchar_t* dir, const char* id) {
    if (!saves.empty()) return saves.c_str();
    assets = dir ? dir : L"";
    for(auto& ch:assets) if(ch==L'/') ch=L'\\';
    if (!assets.empty() && assets.back()!=L'\\' && assets.back()!=L'/') assets+=L"\\";
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr,path,MAX_PATH);
    if (auto slash=wcsrchr(path,L'\\')) slash[1]=0;
    std::wstring root=std::wstring(path)+L"greeneye\\";
    saves=assets;
    if (!_wcsnicmp(assets.c_str(),root.c_str(),root.size())) return saves.c_str();
    // Kiln Library layout is greeneye/<id>/<version+digest>. Search only
    // sibling versions of this ID, never a neighboring mod or a junction.
    auto self=assets.substr(0,assets.empty()?0:assets.size()-1);
    auto slash=self.rfind(L'\\');
    auto suffix=L"\\greeneye\\"+std::wstring(id,id+strlen(id));
    if(slash!=std::wstring::npos && slash>=suffix.size() &&
       !_wcsnicmp(self.c_str()+slash-suffix.size(),suffix.c_str(),suffix.size()))
        library=self.substr(0,slash+1);
    CreateDirectoryW(root.c_str(),nullptr);
    WIN32_FIND_DATAW entry{};
    HANDLE h=FindFirstFileW((root+L"*").c_str(),&entry);
    std::wstring target=root+std::wstring(id,id+strlen(id))+L"\\";
    if(h!=INVALID_HANDLE_VALUE) {
        do {
            if(!(entry.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)||entry.cFileName[0]=='.') continue;
            auto folder=root+entry.cFileName+L"\\";
            FILE* f=nullptr;
            if(_wfopen_s(&f,(folder+L"mod.json").c_str(),L"rb")) continue;
            char data[4096]{}; fread(data,1,sizeof(data)-1,f); fclose(f);
            auto key=strstr(data,"\"id\"");
            auto colon=key?strchr(key+4,':'):nullptr;
            auto value=colon?strchr(colon,'"'):nullptr;
            if(value && !strncmp(value+1,id,strlen(id)) && value[1+strlen(id)]=='"') {target=folder;break;}
        } while(FindNextFileW(h,&entry));
        FindClose(h);
    }
    CreateDirectoryW(target.c_str(),nullptr);
    saves=target;
    return saves.c_str();
}
inline void Import(const wchar_t* name) {
    // Existing game-side data always wins. Only import explicitly named
    // files, choosing the latest write, and leave the original untouched.
    if(assets.empty() || assets==saves || GetFileAttributesW((saves+name).c_str())!=INVALID_FILE_ATTRIBUTES) return;
    std::wstring source;
    FILETIME newest{};
    auto consider=[&](const std::wstring& path){
        WIN32_FILE_ATTRIBUTE_DATA data{};
        if(GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&data) &&
           !(data.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) &&
           CompareFileTime(&data.ftLastWriteTime,&newest)>0){
            source=path;
            newest=data.ftLastWriteTime;
        }
    };
    consider(assets+name);
    if(!library.empty()){
        WIN32_FIND_DATAW fd{};
        HANDLE h=FindFirstFileW((library+L"*").c_str(),&fd);
        if(h!=INVALID_HANDLE_VALUE){
            do {
                if(fd.cFileName[0]!=L'.' && (fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) &&
                   !(fd.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))
                    consider(library+fd.cFileName+L"\\"+name);
            }while(FindNextFileW(h,&fd));
            FindClose(h);
        }
    }
    if(!source.empty()) CopyFileW(source.c_str(),(saves+name).c_str(),TRUE);
}

// 256 little endian int32s. 0 ready, 1..31 confirmed, 33..63 requests
// (value+1, zero idle), 64 defaults, 128 keyboard, 192 XInput.
struct Link {
    ULONGLONG next=0;
    volatile LONG* p=nullptr;
    bool online=false;
    std::atomic<bool> enabled{true};
    int keyboard[4]{}, pad[4]{};
    bool Poll(const char* id) {
        auto now=GetTickCount64();
        if(now<next) return false;
        next=now+900;
        if(GetModuleHandleW(L"kiln-core.dll")){
            char name[128];
            sprintf_s(name,"Local\\Greeneye.%s.Controls.1.%lu",id,GetCurrentProcessId());
            HANDLE h=OpenFileMappingA(FILE_MAP_WRITE,FALSE,name);
            if(h) {
                p=static_cast<volatile LONG*>(MapViewOfFile(h,FILE_MAP_WRITE,0,0,1536));
                CloseHandle(h);
            }
        }
        if(p){next=now+150;online=true;return true;}
        if(!online)return false;
        online=false; enabled=true;
        for(auto& k:keyboard)k=0;
        for(auto& k:pad)k=0;
        return true;
    }
    template<class T> bool Field(int i,T& v,int low=0,int high=1,int scale=1) {
        if(!p)return false;
        LONG request=p[32+i];
        int actual=int(double(v)*scale+(double(v)<0?-0.5:0.5));
        bool changed=request>0 && request-1<=high-low && request-1+low!=actual;
        if(changed){actual=request-1+low;v=static_cast<T>(double(actual)/scale);}
        InterlockedExchange(p+i,actual);
        if(request)InterlockedCompareExchange(p+32+i,0,request);
        return changed;
    }
    bool Field(int i,std::atomic<bool>& flag){
        bool value=flag.load();
        if(!Field(i,value))return false;
        flag.store(value);
        return true;
    }
    template<class B> void Key(int i,const B& file,B& out) {
        int code=0;
        if(file.keyCount){
            auto& k=file.keys[0];
            code=k.vk|(k.ctrl?256:0)|(k.shift?512:0)|(k.alt?1024:0);
        }
        if(p){
            if(!p[0]){
                auto text=BindingToText(file);
                auto comma=text.find(", ");
                text=comma==std::string::npos?"":text.substr(comma+2);
                if(text=="NoPad")text.clear();
                auto label=reinterpret_cast<char*>(const_cast<LONG*>(p)+256+i*32);
                strncpy_s(label,128,text.c_str(),_TRUNCATE);
            }
            InterlockedExchange(p+64+i,code);
            keyboard[i]=p[128+i];pad[i]=p[192+i];
        }
        out=file;
        int k=keyboard[i]-1,b=pad[i];
        if(k>=0 && k<2048 && k!=code){
            out.keyCount=k?1:0;
            out.keys[0]={static_cast<unsigned char>(k),bool(k&512),bool(k&256),bool(k&1024)};
        }
        if(b>0 && b<(1<<18)){
            out.padCount=1;
            out.pads[0]={static_cast<unsigned short>(b),bool(b&65536),bool(b&131072)};
        }
    }
    void Done(){
        if(!p)return;
        InterlockedExchange(p,1);
        UnmapViewOfFile(const_cast<LONG*>(p));
        p=nullptr;
    }
};
inline Link link;
}
