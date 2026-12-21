// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the real stream writer with the same paths and thumbnails used by both UIs.
#include <cassert>
#include <filesystem>
#include <fstream>
#include <string>
static char directory[]="/tmp/peel-slots-XXXXXX";
#define PEEL_SLOT_ROOT directory
#include "slots.h"
#include "peel_state_stream.h"

int main() {
    using namespace PeelState;
    int retries=0;
    assert(!slot_resume_retry(RestoreFailed,&retries) && retries==0);
    assert(!slot_resume_retry(Invalid,&retries));
    for(int i=0;i<SLOT_RESUME_TRIES;++i)assert(slot_resume_retry(Busy,&retries));
    assert(!slot_resume_retry(Busy,&retries));
    assert(!slot_resume_retry(Ok,&retries));
    assert(mkdtemp(directory));
    std::string rom=std::string(directory)+"/demo.3dsx";
    std::ofstream(rom)<<"slot-test";
    slot_set slots{};
    assert(slot_scan(&slots,rom.c_str()) && slots.latest<0);
    slot_picture preview{};
    auto roundtrip=[&](int i,bool loading) {
        const auto& s=slots.item[i];
        auto save=[i](std::ostream& out) { out<<"slot-"<<i; };
        auto restore=[i](std::istream& in) {
            char text[6]={};
            in.read(text,sizeof text);
            assert(std::string(text,6)=="slot-"+std::to_string(i));
        };
        assert(transfer(s.dir,rom.c_str(),loading,save,restore)==Ok);
    };
    for(int i=0;i<SLOT_COUNT;i++) {
        roundtrip(i,false);
        preview.pixels[0]=0x100+i;
        preview.mode=i%3;
        assert(slot_picture_write(&slots.item[i],&preview));
    }
    assert(slot_scan(&slots,rom.c_str()) && slots.latest==4);
    for(int i=SLOT_COUNT-1;i>=0;i--) {
        const auto& s=slots.item[i];
        assert(s.bytes && s.date[0] && slot_picture_read(&s,&preview));
        assert(preview.pixels[0]==0x100u+i && preview.mode==unsigned(i%3));
        roundtrip(i,true);
    }
    slot_info undo{}, other{};
    assert(slot_undo_info(&undo,&slots,0) && !undo.bytes);
    static std::string live="before";
    static bool fail=false;
    auto io=[](const char* dir,const char* rom,int load) -> int {
        if (!load && fail) return WriteFailed;
        return transfer(dir,rom,load,[](std::ostream& out){ out<<live; },
            [](std::istream& in){ char b[6]; in.read(b,6); live.assign(b,6); });
    };
    assert(slot_protected_load(io,rom.c_str(),&slots.item[2],&undo,1)==Ok);
    assert(live=="slot-2" && slot_undo_info(&undo,&slots,0) && undo.bytes && undo.date[0]);
    assert(slot_undo_info(&other,&slots,1) && !other.bytes);
    assert(slot_scan(&slots,rom.c_str()) && slots.latest==4);
    fail=true;
    assert(slot_protected_load(io,rom.c_str(),&slots.item[0],&undo,1)==SLOT_BACKUP_FAILED);
    assert(live=="slot-2");
    assert(slot_protected_load(io,rom.c_str(),&slots.item[3],&undo,0)==Ok && live=="slot-3");
    assert(slot_protected_load(io,rom.c_str(),&undo,&undo,0)==Ok && live=="before");
    for(int i=0;i<SLOT_COUNT;i++) roundtrip(i,true);
    puts("PASS pre-load recovery, failed backup blocks load, undo, Continue and scale isolation");
    slot_info rescue{}, quick{};
    fail=false;
    assert(!slot_rescue_info(&rescue,&slots,3));
    for(unsigned i=0;i<3;++i) {
        assert(slot_rescue_info(&rescue,&slots,i) && !rescue.bytes);
        assert(slot_quick_info(&quick,&slots,i) && !quick.bytes);
        assert(strcmp(rescue.path,quick.path) && strcmp(rescue.path,undo.path));
        live="safe-"+std::to_string(i);
        assert(io(rescue.dir,rom.c_str(),0)==Ok);
        assert(transfer(rescue.dir,rom.c_str(),false,[](std::ostream& out){
            out<<"incomplete";out.setstate(std::ios::badbit);
        },[](std::istream&){})==WriteFailed);
    }
    for(unsigned i=0;i<3;++i) {
        assert(slot_rescue_info(&rescue,&slots,i) && rescue.bytes);
        assert(slot_protected_load(io,rom.c_str(),&rescue,&undo,0)==Ok);
        assert(live=="safe-"+std::to_string(i));
    }
    assert(slot_protected_load(io,rom.c_str(),&undo,&undo,0)==Ok && live=="before");
    assert(slot_scan(&slots,rom.c_str()) && slots.latest==4);
    for(int i=0;i<SLOT_COUNT;i++)roundtrip(i,true);
    puts("PASS emergency state isolation and preservation on interrupted writes");
    std::ofstream(slots.item[2].path,std::ios::app)<<'x';
    assert(slot_scan(&slots,rom.c_str()) && !slot_picture_read(&slots.item[2],&preview));
    assert(slot_picture_read(&slots.item[1],&preview));
    std::filesystem::remove_all(directory);
    puts("PASS five independent state streams, timestamps, thumbnail modes and stale preview");
}
