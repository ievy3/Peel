// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../include/peel_paths.h"
#include "advice.h"
#include <fcntl.h>
#include <sys/file.h>
#include <cmath>
#include <cstddef>

namespace peel::learning {
using namespace std;
inline constexpr size_t perGame=32, maxBytes=10000000/4096*4096;
inline constexpr char storePath[]=PEEL_DATA_ROOT "/learning-v1.bin";
inline uint64_t digest(const void* bytes,size_t size) {
    auto p=static_cast<const unsigned char*>(bytes);
    uint64_t x=14695981039346656037ULL;
    for(size_t i=0;i<size;++i)x=(x^p[i])*1099511628211ULL;
    return x?x:1;
}
inline uint64_t identity(const string& s){return s.empty()?0:digest(s.data(),s.size());}
inline uint64_t gameId(const fs::path& profile){return identity(profile.stem().string());}

// Fixed-width, little-endian on the supported hosts and target. Only aggregate
// observations go into this file. Each slot is independently checksummed.
struct Record {
    uint64_t game,ctx,sequence,seconds;
    char config[8];
    uint32_t count,tag;
    enum Field {Speed,Top,Bottom,Held,BottomHeld,Worst,Thread,Wait,Shader,Heat,Fields};
    uint32_t mean[Fields],speedDeviation,holdDeviation,temperatures;
    uint32_t reserved[5];
    uint64_t checksum;
    string code() const {return string(config,7);}
    bool valid() const {
        return tag==0x314c3350 && count && game && ctx && sequence && !config[7] &&
            checksum==digest(this,offsetof(Record,checksum)) &&
            mean[Speed]<=1050 && mean[Top]<=2400 && mean[Bottom]<=2400 &&
            mean[Held]<=60000 && mean[BottomHeld]<=60000 && mean[Heat]<=150 &&
            (config[6]=='0' || config[6]=='1') && lab::valid(string(config,6));
    }
    // Equal weight during warm-up. After four runs, new evidence gets 25%.
    void merge(const Record& sample) {
        auto blend=[](uint32_t a,uint32_t b,uint32_t n){
            return uint32_t((uint64_t(a)*(n-1)+b+n/2)/n);
        };
        count=min(count,999999999u)+1;
        seconds+=sample.seconds;
        uint32_t n=min(count,4u);
        if(count>1) {
            auto distance=[&](Field i){return max(mean[i],sample.mean[i])-min(mean[i],sample.mean[i]);};
            speedDeviation=blend(speedDeviation,distance(Speed),n);
            holdDeviation=blend(holdDeviation,distance(Held),n);
        }
        for(int i=0;i<Heat;++i)mean[i]=blend(mean[i],sample.mean[i],n);
        if(sample.temperatures) {
            temperatures=min(temperatures,999999999u)+1;
            mean[Heat]=blend(mean[Heat],sample.mean[Heat],min(temperatures,4u));
        }
    }
    int confidence() const {
        if(count<3 || speedDeviation>30 || holdDeviation>500)return 0;
        return count>=6 && speedDeviation<=10 && holdDeviation<=150?2:1;
    }
    int score() const {
        // Prefer normal speed, then clarity. Heat is a weak tie-breaker.
        int cost=(1000-int(min(1000u,mean[Speed])))*5;
        cost+=int(mean[Held]+mean[BottomHeld])/10+int(min(2000u,mean[Worst]))/20;
        cost+=int(min(1000u,speedDeviation))+int(min(10000u,holdDeviation))/20;
        if(temperatures)cost+=max(0,int(mean[Heat])-70);
        return 5000-cost+(config[0]-'0')*18-(config[6]=='1'?3:0);
    }
    bool matches(const string& current,uint64_t context) const {
        // Never silently change fit, sharpness, sampling or reduced targets.
        return ctx==context && current.size()==7 && config[1]==current[1] &&
            config[3]==current[3] && config[4]==current[4] && config[5]==current[5];
    }
    bool beats(const Record& ref) const {
        if(score()<=ref.score() || mean[Speed]+5<ref.mean[Speed] ||
           mean[Top]+2<ref.mean[Top] || mean[Bottom]+2<ref.mean[Bottom] ||
           mean[Held]>ref.mean[Held] || mean[BottomHeld]>ref.mean[BottomHeld] ||
           mean[Worst]>ref.mean[Worst]+2)return false;
        return mean[Speed]>=ref.mean[Speed]+20 ||
            (ref.mean[Held]>=100 && mean[Held]*10<=ref.mean[Held]*7) ||
            (config[0]>ref.config[0] && mean[Speed]>=990);
    }
};
static_assert(sizeof(Record)==128 && offsetof(Record,checksum)==120);
inline bool observation(Record& r,const Values& d,const string& prefix,const string& context,
                        const string& code,const fs::path& path,const string& platform) {
    using namespace lab;
    if(code.size()!=7 || !valid(code.substr(0,6)) || (code[6]!='0' && code[6]!='1') ||
       platform.empty() || d.count("defect") || !usable(d,prefix,context,code))return false;
    auto n=[&](string k){return number(d,prefix+k);};
    if(n("shader")*100>=n("time"))return false;
    r={};r.tag=0x314c3350;r.game=gameId(path);r.ctx=identity(platform);
    copy(code.begin(),code.end(),r.config);
    r.seconds=n("time")/1000000;
    r.mean[Record::Speed]=n("speed");r.mean[Record::Top]=n("fps");r.mean[Record::Bottom]=n("bottom");
    r.mean[Record::Held]=perMinute(d,prefix,"held");
    r.mean[Record::BottomHeld]=perMinute(d,prefix,"bottomheld");
    r.mean[Record::Worst]=n("worst")/1000;r.mean[Record::Thread]=n("thread");
    r.mean[Record::Wait]=n("wait")*1000/n("time");r.mean[Record::Shader]=n("shader")*1000/n("time");
    auto heat=max(n("gpu"),n("cpu"));
    if(heat>=0 && heat<=150){r.mean[Record::Heat]=heat;r.temperatures=1;}
    return r.game!=0;
}

struct Stats {
    vector<Record> records;
    size_t bytes=0,total=0;
    bool ok=true;
};

// One small buffered scan on exit or on demand, never on a frame or cursor move.
// No temporary database copy. A torn write invalidates at most its own slot.
class Database {
    int fd=-1;
    size_t limit;
    struct Slot {off_t offset=-1;int64_t priority=0;};
    static bool at(int fd,const Record& rec,off_t pos) {
        return pwrite(fd,&rec,sizeof rec,pos)==ssize_t(sizeof rec);
    }
    bool validSize(off_t& bytes) const {
        struct stat st{};
        if(fd<0 || fstat(fd,&st) || !S_ISREG(st.st_mode) || st.st_nlink!=1 ||
           st.st_size<0 || uint64_t(st.st_size)>limit)return false;
        bytes=st.st_size;return true;
    }
    template<class F> bool scan(off_t bytes,F callback) const {
        Record block[128];
        bytes-=bytes%sizeof(Record);
        for(off_t pos=0;pos<bytes;) {
            size_t len=min<size_t>(sizeof block,bytes-pos);
            if(pread(fd,block,len,pos)!=ssize_t(len))return false;
            for(size_t i=0;i<len/sizeof(Record);++i)
                if(!callback(block[i],pos+off_t(i*sizeof(Record))))return false;
            pos+=len;
        }
        return true;
    }
    bool missing=false;
public:
    explicit Database(bool write=false,const char* path=storePath,size_t cap=maxBytes):
        limit(min(cap,maxBytes)/sizeof(Record)*sizeof(Record)) {
        fd=::open(path,(write?O_RDWR|O_CREAT:O_RDONLY)|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK,0600);
        if(fd<0){missing=!write && errno==ENOENT;return;}
        if(flock(fd,(write?LOCK_EX:LOCK_SH)|LOCK_NB)){close(fd);fd=-1;}
    }
    Database(const Database&)=delete;
    ~Database(){if(fd>=0)close(fd);}
    Stats readStats(uint64_t id) const {
        Stats stats;
        if(missing)return stats;
        off_t bytes=0;
        stats.ok=validSize(bytes) && scan(bytes,[&](const Record& r,off_t){
            if(r.valid()) {
                ++stats.total;
                if(id==r.game && stats.records.size()<perGame)stats.records.push_back(r);
            }
            return true;
        });
        stats.bytes=bytes;
        return stats;
    }
    bool add(const Record& sample) {
        off_t bytes=0;
        if(!validSize(bytes) || !limit || !sample.game || !sample.ctx)return false;
        uint64_t seq=0;
        Slot local,global;
        off_t same=-1,hole=-1;
        size_t count=0;
        Record next=sample;
        next.count=1;
        if(!scan(bytes,[&](const Record& r,off_t pos){
            if(!r.valid()){if(hole<0)hole=pos;return true;}
            // Aged, slower and less reliable combinations are displaced first.
            seq=max(seq,r.sequence);
            if(seq>=uint64_t(INT64_MAX/4))return false;
            int64_t priority=r.score()+r.confidence()*100+int64_t(r.sequence)*3;
            auto consider=[&](Slot& s){if(s.offset<0 || priority<s.priority)s={pos,priority};};
            consider(global);
            if(r.game==sample.game) {
                ++count;consider(local);
                if(r.ctx==sample.ctx && !memcmp(r.config,sample.config,sizeof r.config)) {
                    same=pos;next=r;next.merge(sample);
                }
            }
            return true;
        }))return false;
        off_t end=bytes-bytes%sizeof(Record);
        off_t pos=same>=0?same:count>=perGame?local.offset:hole>=0?hole:
            uint64_t(end)<limit?end:global.offset;
        next.sequence=seq+1;
        next.checksum=digest(&next,offsetof(Record,checksum));
        return pos>=0 && next.valid() && at(fd,next,pos) && !fsync(fd);
    }
    bool reset(uint64_t game,bool all) {
        off_t bytes=0;
        if(!validSize(bytes) || (!all && !game))return false;
        off_t end=0;
        if(!all && !scan(bytes,[&](const Record& r,off_t pos){
            if(r.valid() && r.game==game)return at(fd,Record{},pos);
            if(r.valid())end=pos+sizeof r;
            return true;
        }))return false;
        return !ftruncate(fd,end) && !fsync(fd);
    }
};
// Only these three options are eligible for recall. Fit, shader accuracy,
// controls, mods and all other settings stay as the player selected them.
inline constexpr int positions[]={0,2,6};
inline int optionAt(int pos){return pos==6?3:pos;}
inline bool undoable(const Preferences& p,int pos) {
    string code=lab::field(p.game,"advice.learned");
    if(code.size()!=7 || !lab::valid(code.substr(0,6)) || (code[6]!='0' && code[6]!='1'))return false;
    const auto& opt=options[optionAt(pos)];
    auto old=lab::field(p.game,"advice.prev."+to_string(pos));
    return lab::field(p.game,opt.key)==opt.choices[code[pos]-'0'].value &&
        (old=="-" || any_of(opt.choices.begin(),opt.choices.end(),[&](const auto& c){return c.value==old;}));
}
inline bool canUndo(const Preferences& p) {
    for(int pos:positions)if(undoable(p,pos))return true;
    return false;
}
inline bool commit(Preferences& p,Values next) {
    if(read(p.path)!=p.game || !save(p.path,next))return false;
    p.game.swap(next);
    return true;
}
inline bool undo(Preferences& p) {
    if(!canUndo(p))return false;
    auto next=p.game;
    for(int pos:positions)if(undoable(p,pos)) {
        auto key=options[optionAt(pos)].key;
        auto old=next.at("advice.prev."+to_string(pos));
        if(old=="-")next.erase(key);else next[key]=old;
    }
    lab::eraseGroup(next,"advice.");
    return commit(p,std::move(next));
}
inline bool apply(Preferences& p,const Record& r,uint64_t platform) {
    string current=lab::guideCode(p);
    if(lab::failures(p)>=2 || !r.valid() || !r.confidence() || r.game!=gameId(p.path) ||
       !r.matches(current,platform) || r.code()==current || lab::scaleMode(p))return false;
    auto next=p.game;
    lab::eraseGroup(next,"advice.");
    next["advice.learned"]=r.code();
    for(int pos:positions)if(current[pos]!=r.config[pos]) {
        const auto& opt=options[optionAt(pos)];
        next["advice.prev."+to_string(pos)]=next.count(opt.key)?next.at(opt.key):"-";
        next[opt.key]=opt.choices[r.config[pos]-'0'].value;
    }
    return commit(p,std::move(next));
}
}
