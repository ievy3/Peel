// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <string_view>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

namespace peel::typing {
// Only the index and the selected candidate pages need to be resident.
// No pointers into this file escape the keyboard.
class Pinyin {
    const unsigned char* bytes=nullptr;
    size_t size=0;
    static uint32_t u16(const unsigned char* p){return p[0]+256u*p[1];}
    static uint32_t u32(const unsigned char* p){return u16(p)+(u16(p+2)<<16);}
public:
    Pinyin()=default;
    Pinyin(const Pinyin&)=delete;
    Pinyin& operator=(const Pinyin&)=delete;
    ~Pinyin(){release();}
    bool mapped() const {return bytes!=nullptr;}
    void release(){
        if(bytes)munmap(const_cast<unsigned char*>(bytes),size);
        bytes=nullptr;size=0;
    }
    bool load(const char* path){
        if(bytes)return true;
        int fd=open(path,O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
        if(fd<0)return false;
        struct stat st{};
        if(fstat(fd,&st) || !S_ISREG(st.st_mode) || st.st_size<24 || st.st_size>262144) {
            close(fd);return false;
        }
        void* p=mmap(nullptr,st.st_size,PROT_READ,MAP_PRIVATE,fd,0);
        close(fd);
        if(p==MAP_FAILED)return false;
        bytes=static_cast<const unsigned char*>(p);
        size=st.st_size;
        if(memcmp(bytes,"PY01",4) || !u32(bytes+4) || u32(bytes+4)>(size-8)/16) {
            release();return false;
        }
        return true;
    }
    struct Results {
        int count=0;
        char32_t chars[8]{};
    };
    Results lookup(std::string_view input,bool traditional,int page) const {
        if(!bytes || input.empty() || input.size()>7 || page<0 || page>8191)return {};
        size_t l=0,r=u32(bytes+4);
        while(l<r) {
            auto m=(l+r)/2;
            auto entry=bytes+8+16*m;
            int cmp=input.compare(std::string_view(reinterpret_cast<const char*>(entry),
                    strnlen(reinterpret_cast<const char*>(entry),8)));
            if(cmp<0){r=m;continue;}
            if(cmp>0){l=m+1;continue;}
            size_t offset=u32(entry+8),simple=u16(entry+12),trad=u16(entry+14);
            if(offset<8+16*u32(bytes+4) || offset>size || simple+trad>(size-offset)/2)return {};
            Results result;
            result.count=int(traditional?trad:simple);
            if(traditional)offset+=2*simple;
            for(int i=0;i<8 && 8*page+i<result.count;i++){
                auto cp=u16(bytes+offset+2*(8*page+i));
                if(cp<0x4e00 || cp>0x9fff)return {};
                result.chars[i]=cp;
            }
            return result;
        }
        return {};
    }
};
}
