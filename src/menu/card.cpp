// SPDX-License-Identifier: GPL-3.0-or-later
// Use the library's setting names, layer precedence and atomic writer inside the running game.
#include <memory>
#include <stdexcept>
#include "../settings.h"
#include "../sound.h"
#include "card.h"
#include "learning.h"
#include "../button-view.h"

namespace {
std::unique_ptr<peel::Preferences> menu;
static_assert(peel::sections[1]==QUICK_SCALE && peel::interfaceRow==11 &&
              peel::sections[3]==18 && peel::graphicsRow==CONTROL_TILT+2 && peel::rendererRow==CARD_API+1, "Check shared menu mapping");
}

// The pause menu borrows the game PCM. Its worker stops before the game
// prepares the same handle again, even if the most recent cue is unfinished.
static std::unique_ptr<peel::MenuAudio> pauseAudio;
extern "C" int card_animations_enabled() {
    try {return !menu || menu->animations();}
    catch(...) {return 1;}
}
extern "C" int card_sounds_enabled() {
    try {return menu && peel::lab::field(menu->system,"sounds")!="off";}
    catch(...) {return 0;}
}
extern "C" void card_cue(struct _snd_pcm* handle,int cue) {
    static_assert(int(peel::Cue::Unavailable)==CARD_ERROR);
    if(!handle || cue<CARD_MOVE || cue>CARD_ERROR || !card_sounds_enabled())return;
    try {
        if(!pauseAudio)pauseAudio=std::make_unique<peel::MenuAudio>(true,handle);
        pauseAudio->play(static_cast<peel::Cue>(cue),menu->menuVolume());
    }catch(...) {}
}

// The library passes this on for a game that starts with half-scale targets on.
extern "C" int card_half_default() {
    auto flag=getenv("PEEL_GAME_HALF");
    return flag && strcmp(flag,"1")==0;
}

// What the running game was started with. The first menu of a game opens before any change.
namespace {
std::string launchedPath;
std::vector<int> launched;
int launchedScale=0;
bool appliesLive(int i) {
    return i==1 || i==4 || i==card_option_index(CONTROL_FF_LIMIT) || i==card_option_index(CONTROL_TILT);
}
}
// Half-scale targets and the rows before it live in the frontend, which also knows the global picks.
extern "C" int card_changed(int id) {
    if(!menu || launched.size()!=peel::options.size())return 0;
    if(id==CHANGED_SCALE)return peel::lab::scaleMode(*menu)!=launchedScale;
    if(id==CHANGED_ALL) {
        int n=card_changed(CHANGED_SCALE);
        for(int i=0;i<int(launched.size());i++)n+=card_changed(i);
        return n;
    }
    if(id<0 || id>=int(launched.size()) || id==peel::halfRow || appliesLive(id))return 0;
    return menu->index(id,true)!=launched[id];
}
extern "C" int card_blocked(int id) {
    return menu && id>=0 && id<int(peel::options.size())?menu->blocked(id):0;
}

extern "C" int card_open(const char* profile) {
    pauseAudio.reset();
    menu.reset();
    if (!profile || !*profile) return 0;
    try {
        auto p=std::make_unique<peel::Preferences>();
        p->path=profile;
        p->game=peel::read(p->path);
        p->local=true;
        p->gameHalf=card_half_default();
        p->preset=peel::presetRead(getenv("PEEL_GAME_PRESET"));
        const char* cpu=getenv("PEEL_GAME_CPU_GS");
        p->gameCpuGeometry=cpu && !strcmp(cpu,"1");
        const char* ahead=getenv("PEEL_GAME_LOOKAHEAD");
        p->gameLookahead=ahead && !strcmp(ahead,"1");
        menu=std::move(p);
        if(launchedPath!=profile) {
            launched.clear();
            for(int i=0;i<int(peel::options.size());i++)launched.push_back(menu->index(i,true));
            launchedScale=peel::lab::scaleMode(*menu);
            launchedPath=profile;
        }
        return 1;
    } catch (...) { return 0; }
}
extern "C" void card_close() { pauseAudio.reset();menu.reset(); }

extern "C" int card_scale_ready() {
    return menu && peel::lab::scaleReady(*menu);
}
// With a path, read before core startup. While paused, use the live profile.
extern "C" int card_half_override(const char* profile) {
    try {
        if (profile && *profile) return peel::graphicsOverride(peel::read(profile),peel::halfRow);
        return menu?peel::graphicsOverride(menu->game,peel::halfRow):-1;
    } catch (...) {return -1;}
}
extern "C" int card_graphics_change(int row,int step) {
    if(!menu)return -1;
    try {
        if(!peel::gameGraphics(peel::graphicsRow+row))return -1;
        menu->row=peel::graphicsRow+row;
        menu->change(step);
        return menu->failed?-1:0;
    } catch (...) {return -1;}
}

extern "C" int card_gpu_mode(int *inherited) {
    *inherited=0;
    if(!menu) {
        auto flag=getenv("PEEL_GL_GPU_GS");
        return !flag || strcmp(flag,"0")!=0;
    }
    *inherited=peel::graphicsOverride(menu->game,peel::gpuRow)<0;
    if(*inherited && menu->gameDefault(peel::gpuRow))*inherited=2;
    return menu->index(peel::gpuRow,true);
}

// Graphics and mods also work on direct launches without a play card.
extern "C" card_text card_graphics_text(int i,int lang) {
    if (i<0 || i>peel::modRow-peel::graphicsRow) return {};
    const auto& opt=peel::options[peel::graphicsRow+i];
    auto locale=static_cast<peel::Language>(lang);
    return {opt.name.get(locale),opt.help.get(locale)};
}

extern "C" int card_get(int i,int lang,card_row* row) {
    if(menu && row && i==CARD_MENU_VOLUME) {
        static char level[8];
        int n=menu->menuVolume();
        snprintf(level,sizeof level,"%d%%",n);
        auto l=static_cast<peel::Language>(lang);
        *row={peel::menuVolumeLabel.get(l),peel::menuVolumeHelp.get(l),level,n,0};
        return 1;
    }
    if (!menu || !row || i<0 || (i>CONTROL_TILT && i!=CARD_API && !presentation_row(i))) return 0;
    auto locale=static_cast<peel::Language>(lang);
    if (i==QUICK_SCALE) {
        static constexpr peel::Text title{"Auto scale","자동 배율","动态分辨率","動態解析度"};
        static constexpr peel::Text help{"Set the top minimum in the library with F → Select.",
            "상단 최소 배율은 게임 목록에서 F → Select로 설정하세요.",
            "在游戏列表按 F → Select 设置上屏最低倍率。","在遊戲清單按 F → Select 設定上螢幕最低倍率。"};
        static constexpr peel::Text need{"Choose 1× or higher. 0.75× is the minimum.",
            "0.75배는 최저 배율입니다. 내부 해상도를 1배 이상으로 설정하세요.",
            "0.75× 已是最低值，请选择 1× 或更高。","0.75× 已是最低值，請選擇 1× 或更高。"};
        int mode=peel::lab::scaleMode(*menu);
        *row={title.get(locale),(card_scale_ready()?help:need).get(locale),
              peel::lab::modeTitles[mode].get(locale),mode,int(mode!=0)};
        return 1;
    }
    i=card_option_index(i);
    const auto& o=peel::options[i];
    const int idx=menu->index(i,true);
    *row={o.name.get(locale),o.help.get(locale),o.choices[idx].title.get(locale),
          idx,int(menu->game.count(o.key))};
    return 1;
}
extern "C" int card_asks_vulkan(int step) {
    return menu && menu->asksVulkan(step);
}
extern "C" int card_change(int i,int step,int live) {
    if (!menu || i<0 || (i>CONTROL_TILT && i!=CARD_MENU_VOLUME && i!=CARD_API && !presentation_row(i)) || step < -1 || step > 1) return 0;
    try {
        if(i==CARD_MENU_VOLUME)return menu->changeApp(peel::AppVolume,step);
        if (i==QUICK_SCALE) {
            int mode=peel::lab::scaleMode(*menu);
            if (step && !card_scale_ready()) return 0;
            return peel::lab::setScale(*menu,step?(mode+step+3)%3:0);
        }
        i=card_option_index(i);
        menu->row=i;
        const auto& opt=peel::options[i];
        if (step && live>=0 && live!=menu->index(i,true)) {
            // Fit and FPS can have a temporary hotkey override. Step from the visible value.
            if (live>=int(opt.choices.size())) return 0;
            auto next=menu->game;
            int n=int(opt.choices.size());
            next[opt.key]=opt.choices[(live+n+step)%n].value;
            if (!peel::save(menu->path,next)) return 0;
            menu->game.swap(next);
            return 1;
        }
        menu->change(step);
        return !menu->failed;
    } catch (...) { return 0; }
}
extern "C" const char* card_live_value(int i,int idx,int lang) {
    if(i==CONTROL_TILT)i=card_option_index(i);
    else if(i<0 || i>=peel::sections[1])return "";
    if(idx<0 || idx>=int(peel::options[i].choices.size()))return "";
    return peel::options[i].choices[idx].title.get(static_cast<peel::Language>(lang));
}
extern "C" int card_commit(const char* profile,unsigned long long seconds) {
    if (!seconds || !profile || !*profile) return 0;
    try {
        auto path=std::filesystem::path(profile).replace_extension(".play");
        card_record r{};
        if (std::filesystem::exists(path) && !card_read(path.c_str(),&r)) return 0;
        std::filesystem::create_directories(path.parent_path());
        auto tmp=path.string()+".XXXXXX";
        int fd=mkstemp(tmp.data());
        if (fd<0) return 0;
        bool ok=dprintf(fd,"play1 %llu %llu %llu\n",r.seconds+seconds,seconds,r.sessions+1)>0 &&
                fsync(fd)==0;
        ok=close(fd)==0 && ok;
        if (ok && rename(tmp.c_str(),path.c_str())==0) return 1;
        unlink(tmp.c_str());
    } catch (...) {}
    return 0;
}

extern "C" int card_restore_mode(void) {
    const char* value=std::getenv("PEEL_RESTORE_MODE");
    return value && value[0]>='0' && value[0]<='2' && !value[1]?value[0]-'0':-1;
}

namespace {
std::string reportPath, launchCode, launchContext, measuredCode;
bool guidedTrial=false;
bool comparable=false, logRequired=false;
bool specified[std::size(peel::lab::rows)];
}
extern "C" int card_scale_profile(const char* path,const char** top_min,const char** bottom_min) {
    if (top_min) *top_min="1";
    if (bottom_min) *bottom_min="0.75";
    if (!path || !*path) return 0;
    try {
        peel::Preferences p;
        p.game=peel::read(path);
        // Mirror the launcher's temporary 1x ceiling in this in-memory copy.
        const int saved=card_restore_mode();
        if(saved>=0) {
            p.game["peel_dynamic_scale"]=saved==2?"dual":saved==1?"bottom":"off";
            if(saved && !peel::lab::scaleReady(p))p.game["peel_resolution"]="1";
        }
        const int mode=peel::lab::scaleReady(p)?peel::lab::scaleMode(p):0;
        if (mode && bottom_min)
            *bottom_min=peel::options[0].choices[peel::lab::bottomMinimum(p)].value.c_str();
        if (mode==2 && top_min)
            *top_min=peel::options[0].choices[peel::lab::topMinimum(p)].value.c_str();
        return mode;
    } catch (...) { return 0; }
}
extern "C" int lab_begin(const char* path,const char* ctx) {
    using namespace peel::lab;
    reportPath.clear();
    comparable=false;launchCode.clear();launchContext.clear();measuredCode.clear();
    if (!path || !*path) return 0;
    try {
        peel::Preferences p;
        p.path=path;
        p.game=peel::read(p.path);
        const char* base=getenv("PEEL_ADVICE_ORIGINAL");
        guidedTrial=base && *base;
        reportPath=guidedTrial?file(base):file(p.path);
        // gl_options_load has already resolved the game, global and external values.
        const char* half=getenv("AZAHAR_GL_HALF_SCALE_TARGETS");
        if(half) p.shared.picks[peel::graphics::Shared::halfScale]=!strcmp(half,"1");
        launchCode=snapshot(p);
        measuredCode=guideCode(p);
        if(half && launchCode.back()!=(*half=='1'?'1':'0'))return 0;
        for (size_t i=0;i<size(rows);++i) {
            const auto& key=peel::options[rows[i]].key;
            specified[i]=p.game.count(key) || p.global.count(key) || p.system.count(key);
        }
        launchContext=ctx?ctx:"";
        auto d=peel::read(reportPath);
        auto mode=getenv("AZAHAR_GL_ASYNC_SHADERS");
        auto logging=getenv("PEEL_GL_METRICS");
        logRequired=(mode && string(mode)!="2") || (logging && string(logging)=="1");
        comparable=!guidedTrial && !scaleMode(p) && !launchContext.empty() && field(d,"context")==launchContext &&
                   slot(d,launchCode)>=0 && !d.count("defect") && pending(d)<0;
        return comparable;
    } catch (...) { return 0; }
}
// Read the completed baseline only. Trials, writes and undo stay in the
// library, where the original profile can be checked before relaunch.
extern "C" card_report card_advice(int lang) {
    using namespace peel;
    using namespace peel::lab;
    auto l=static_cast<Language>(lang);
    card_report result{};
    result.summary=Text{"Play normally at fixed resolution for 60 s, then quit.",
        "고정 배율로 60초 이상 일반 속도로 플레이한 뒤 종료하세요.",
        "请用固定倍率正常游玩 60 秒后退出。","請用固定倍率正常遊玩 60 秒後退出。"}.get(l);
    try {
        if(!menu || guidedTrial || launchContext.empty() || file(menu->path)!=reportPath)return result;
        auto p=*menu;
        if(auto half=getenv("AZAHAR_GL_HALF_SCALE_TARGETS"))
            p.shared.picks[graphics::Shared::halfScale]=!strcmp(half,"1");
        if(scaleMode(p)) {
            result.summary=Text{"Switch to fixed resolution to collect advice.",
                "추천을 받으려면 고정 배율로 측정하세요.",
                "请切换到固定倍率以获取建议。","請切換到固定倍率以取得建議。"}.get(l);
            return result;
        }
        auto data=peel::read(reportPath);
        if(pending(data)>=0 || guideCode(p)!=measuredCode) {
            result.summary=Text{"Review the test or changed settings in the library.",
                "게임 목록에서 측정 결과와 변경한 설정을 확인하세요.",
                "请在游戏库查看测试或设置更改。","請在遊戲庫查看測試或設定變更。"}.get(l);
            return result;
        }
        auto plan=advise(data,launchContext,p);
        result.summary=adviceHeadline(data,p,plan,l);
        if(plan.available() && (plan.result==UNTRIED || plan.result==IMPROVED)) {
            auto& opt=options[plan.row];
            result.setting=opt.name.get(l);
            result.before=opt.choices[plan.from].title.get(l);
            result.after=opt.choices[plan.to].title.get(l);
        }
    } catch(...) {}
    return result;
}
// Reject tests when the launcher failed to supply a requested override.
extern "C" int lab_matches(int position,const char* loaded) {
    using namespace peel::lab;
    if(position==6 && measuredCode.size()==7 && loaded)
        return peel::options[3].choices[measuredCode.back()-'0'].value==loaded;
    if (!valid(launchCode) || position<0 || position>=int(size(rows))) return 0;
    if (!loaded) return !specified[position];
    return peel::options[rows[position]].choices[launchCode[position]-'0'].value==loaded;
}
extern "C" const char* lab_finish(const display_meter* m,shader_report shader) {
    using namespace peel::lab;
    if (reportPath.empty() || !m) return 0;
    try {
        auto d=peel::read(reportPath);
        auto prefix=string(guidedTrial?"try.":"run.");
        eraseGroup(d,"try.");
        if(!guidedTrial) {
            eraseGroup(d,"prev.");
            for(auto& kv:d)if(kv.first.find("run.")==0)d["prev."+kv.first.substr(4)]=kv.second;
            eraseGroup(d,"run.");
        }
        d[prefix+"code"]=measuredCode;
        d[prefix+"context"]=launchContext;
        bool clean=!m->external_stop && !m->invalid && !m->scale_mode && !m->panels.defects &&
            (shader.skipped==0 || (!logRequired && shader.skipped<0)) && !launchContext.empty();
        put(d,prefix+"clean",clean);
        put(d,prefix+"bottomtime",m->panels.us);
        put(d,prefix+"samples",std::min(m->panels.core_samples,m->panels.render_samples));
        if(m->sampled_us && m->sampled_us>=m->run.us*8/10 && m->sampled_us<=m->run.us*12/10)
            put(d,prefix+"thread",std::min<uint64_t>(1000,m->thread_us*1000/m->sampled_us));
        if (m->scale_mode) {
            put(d,prefix+"auto",m->scale_mode);
            put(d,prefix+"scale",m->scale_status);
        }
        if (m->startup) put(d,prefix+"load",m->startup);
        put(d,prefix+"skipped",shader.skipped);
        if(m->audio_measured) {
            put(d,prefix+"recoveries",m->audio_recoveries);
            put(d,prefix+"dropped_ms",m->audio_drop_ms);
            put(d,prefix+"stretched_ms",m->audio_stretch_ms);
        }
        record(d,prefix,m->run,m->hz);
        panelRecord(d,prefix,m->panels);
        if(shader.blocked>=0)put(d,prefix+"shader",shader.blocked);
        if (comparable && m->phase!=TR_IDLE && pending(d)<0 &&
            field(d,"context")==launchContext && slot(d,launchCode)>=0) {
            eraseGroup(d,"test.");
            record(d,"test.",m->trial,m->hz);
            panelRecord(d,"test.",m->test_panels);
            if (m->phase==TR_DONE && !m->test_panels.defects && !m->invalid && complete(d,"test.") &&
                (shader.skipped==0 || (!logRequired && shader.skipped<0))) {
                d["test.code"]=launchCode;
            } else {
                eraseGroup(d,"test.");
                d["run.rejected"]=m->test_panels.defects?"quality":shader.skipped>0?"skip":logRequired && shader.skipped<0?"log":"interrupted";
                if (shader.skipped>0 || m->test_panels.defects) d["defect"]="1";
            }
        }
        if(!peel::save(reportPath,d))return 0;
        // A learning-store failure must never invalidate play history or save data.
        const char* platform=getenv("PEEL_LEARN_CONTEXT");
        if(platform && *platform && clean && !m->scale_mode && m->phase==TR_IDLE) {
            peel::learning::Record sample{};
            if(peel::learning::observation(sample,d,prefix,launchContext,measuredCode,reportPath,platform) &&
               !peel::learning::Database(true).add(sample))
                fprintf(stderr,"Peel: performance learning skipped (storage unavailable)\n");
        }
        return findingCode(playbackFinding(d,prefix,launchContext,measuredCode,m->audio_measured));
    } catch (...) { return nullptr; }
}

namespace {
peel::ButtonEditor mapper;
std::unique_ptr<peel::Preferences> originalMap;
}
extern "C" void map_read_profile(const char* profile,button_map *out) {
    *out=peel::resolveMap({});
    try {
        auto global=peel::Preferences{}.global;
        *out=peel::resolveMap(global);
        if(profile && *profile)*out=peel::resolveMap(global,peel::read(profile));
    } catch(...) {}
}
extern "C" void map_open_game() {
    if(!menu)return;
    const char* title=getenv("PEEL_MAP_TITLE");
    originalMap.reset();
    // Safe launch and advice use disposable settings. Save only explicit
    // mapping edits to the original profile, never the temporary settings.
    try {
        if(auto path=getenv("PEEL_MAP_PROFILE"); path && *path){
            originalMap=std::make_unique<peel::Preferences>();
            originalMap->path=path;
            originalMap->game=peel::read(path);
            originalMap->local=true;
        }
        auto& p=originalMap?*originalMap:*menu;
        mapper.start(p,title?title:"");
    }catch(...){originalMap.reset();mapper.open=false;}
}
extern "C" int map_game_event(uint16_t down,int x,int y,button_map *out) {
    if(!menu || !mapper.open)return 2;
    try {
        int result=mapper.event(originalMap?*originalMap:*menu,down,x,y);
        if(mapper.open)return 0;
        originalMap.reset();
        if(result!=3)return 2;
        *out=mapper.draft;
        return 3;
    } catch(...){mapper.failed=true;return 0;}
}
extern "C" void map_game_draw(map_painter paint,int lang,uint16_t raw,const int16_t axes[4]) {
    mapper.live=raw; mapper.sx=axes[0]; mapper.sy=axes[1]; mapper.rx=axes[2]; mapper.ry=axes[3];
    mapper.draw(paint,static_cast<peel::Language>(lang));
}
