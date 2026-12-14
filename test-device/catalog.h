#pragma once
#include "search.h"
#include "updates.h"
#include "state/slots.h"
#include "library-tools.h"
#include "play-card/controls.h"
// Navigation and touch actions share one model. The three shelves are indexes
// into the same list, so changing a filter never changes a game's profile.
struct Catalog {
    static constexpr int columns=4, page=8;
    const vector<Item>& games;
    Updates updates;
    LibraryTools tools;
    bool package() const {return !empty() && packageFile(games[index()]);}
    void manage() {
        editing=false;
        tools.show(empty()?nullptr:&games[index()],slots);
    }
    slot_set slots{};
    int resume=-1;
    bool welcome=false, credits=false;
    long long lastFPS=-1;
    std::string played, lastPlayed;
    bool hasSlots() const { return !empty() && !package() && slots.latest>=0; }
    void showResume() {
        resume=slots.latest;
        if (resume>=0) fprintf(stderr,"Resume picker slot=%d\n",resume+1);
    }
    void closeWelcome() {
        welcome=false;
        history["welcome.015"]="1";
        if (!peel::save(state,history)) failed=true;
    }
    void resumeKey(Key k) {
        if (k==Key::B || k==Key::MENU) resume=-1;
        else if (k==Key::LEFT || k==Key::RIGHT)
            resume=(resume+(k==Key::LEFT?SLOT_COUNT-1:1))%SLOT_COUNT;
        else if (k==Key::A && slots.item[resume].bytes) {
            slot_picture pic{};
            if (slot_picture_read(&slots.item[resume],&pic) &&
                int(pic.mode)!=(peel::lab::scaleReady(prefs)?peel::lab::scaleMode(prefs):0)) return;
            launch=true;
        }
    }
    TitleSearch search;
    bool searching=false;
    string query, savedQuery;
    int savedCursor=0;
    peel::Preferences prefs;
    peel::lab::Controls lab;
    const fs::path state="/data/peel/library.conf";
    peel::Values history;
    vector<string> keys;
    vector<int> visible;
    int tab=0, cursor=0;
    bool cardOpen=false, editing=false, failed=false, launch=false, back=false;
    explicit Catalog(const vector<Item>& items) : games(items), search(items), history(peel::read(state)) {
        for (auto& game:games) keys.push_back(peel::profile(game.source).stem().string());
        filter(0);
    }
    bool empty() const { return visible.empty(); }
    int index() const { return empty() ? -1 : visible[cursor]; }
    bool star(int i) const { return i>=0 && history.count("fav."+keys[i]); }
    uint64_t number(const string& key) const {
        auto it=history.find(key);
        return it==history.end()?0:strtoull(it->second.c_str(),nullptr,10);
    }
    uint64_t recent(int i) const { return number("run."+keys[i]); }
    void select(int i) {
        cursor=empty()?0:std::clamp(i,0,int(visible.size())-1);
        if (!empty()) prefs.open(games[index()].source);
        else prefs.open("probe.3dsx");
        slots={}; slots.latest=-1; resume=-1; played.clear(); lastPlayed.clear(); lastFPS=-1;
        if (!empty() && !package()) {
            slot_scan(&slots,games[index()].file.c_str());
            auto path=prefs.path;
            card_record rec{};
            if (card_read(path.replace_extension(".play").c_str(),&rec)) {
                char buf[40];
                card_time(buf,sizeof buf,rec.seconds);
                played=buf;
                struct stat st{};
                struct tm local{};
                if (!stat(path.c_str(),&st) && localtime_r(&st.st_mtime,&local)) {
                    strftime(buf,sizeof buf,"%m/%d %H:%M",&local);
                    lastPlayed=buf;
                }
                lastFPS=peel::lab::number(peel::read(peel::lab::file(prefs.path)),"run.fps");
            }
        }
    }
    void filter(int value) {
        int previous=index();
        tab=(value+3)%3;
        visible.clear();
        auto needle=TitleSearch::normalize(query);
        for (int i=0;i<int(games.size());++i)
            if ((tab==0 || (tab==1 && recent(i)) || (tab==2 && star(i))) && search.match(i,needle)) visible.push_back(i);
        if (tab==1) std::stable_sort(visible.begin(),visible.end(),[&](int a,int b){return recent(a)>recent(b);});
        auto pos=std::find(visible.begin(),visible.end(),previous);
        select(pos==visible.end()?0:int(pos-visible.begin()));
    }
    void restore(int shelf,const string& id,const string& text) {
        if (shelf<0 || shelf>2) return;
        query=text;
        filter(shelf);
        auto it=std::find_if(visible.begin(),visible.end(),[&](int i){return keys[i]==id;});
        if (it!=visible.end()) select(int(it-visible.begin()));
        else { query.clear(); filter(0); }
    }
    void searchKey(Key k) {
        auto letters=rnds::utf8to32(query);
        switch(k) {
            case Key::A: if(letters.size()<32) letters+=search.alphabet[search.cursor]; break;
            case Key::X: if(!letters.empty()) letters.pop_back(); break;
            case Key::Y: letters.clear(); break;
            case Key::B:
                query=savedQuery; filter(tab); select(savedCursor); searching=false; return;
            case Key::SELECT: case Key::START:
                if (!empty() || query.empty()) searching=false;
                return;
            default: search.move(k); return;
        }
        query=TitleSearch::utf8(letters);
        filter(tab);
    }
    void favorite() {
        if (empty()) return;
        auto next=history;
        auto key="fav."+keys[index()];
        if (!next.erase(key)) next[key]="1";
        failed=!peel::save(state,next);
        if (!failed) {
            history.swap(next);
            if (tab==2) { filter(tab); if(empty()) { query.clear(); filter(tab); } }
        }
    }
    void markLaunch() {
        if (empty()) return;
        auto id=std::to_string(number("counter")+1);
        history["counter"]=id;
        history["run."+keys[index()]]=id;
        if (!peel::save(state,history)) std::perror("Peel history");
    }
    void key(Key k) {
        if (credits) {
            if (k==Key::B || k==Key::SELECT || k==Key::MENU) credits=false;
            return;
        }
        if (tools.open) {tools.press(k,prefs);return;}
        if (!welcome && !updates.open && !editing && !searching && !lab.open && resume<0 &&
            ((cardOpen && k==Key::UP) || (empty() && k==Key::MENU) ||
             (package() && (k==Key::A || k==Key::START || k==Key::MENU)))) {
            manage(); return;
        }
        if (welcome) {
            if (k==Key::A || k==Key::B || k==Key::START || k==Key::MENU) closeWelcome();
            return;
        }
        if (resume>=0) { resumeKey(k); return; }
        if (!editing && !updates.open && !searching && !lab.open && k==Key::START && hasSlots()) {
            showResume(); return;
        }
        if (updates.open) { updates.key(k); return; }
        if (launch || back) return;
        if (cardOpen) {
            if (lab.open) { lab.key(prefs,k); return; }
            if (k==Key::X || k==Key::Y || k==Key::SELECT) {
                lab.start(prefs,games[index()].file);
                lab.go(k==Key::Y?2:k==Key::SELECT?3:0,prefs);
                return;
            }
            const int n=int(visible.size());
            if (k==Key::B || k==Key::MENU) cardOpen=false;
            else if (k==Key::A || k==Key::START) launch=true;
            else if (k==Key::L || k==Key::LEFT) select((cursor+n-1)%n);
            else if (k==Key::R || k==Key::RIGHT) select((cursor+1)%n);
            return;
        }
        if (searching) { searchKey(k); return; }
        if (editing) {
            if (prefs.section()==3 && k==Key::SELECT) {
                editing=false;tools.show(nullptr,slots);tools.row=3;tools.cal.start();return;
            }
            if (prefs.section()==2 && k==Key::SELECT) {credits=true;return;}
            switch (k) {
                case Key::START:
                    if (prefs.section()==2) updates.show();
                    else if (prefs.section()==3) manage();
                    else if (!empty() && prefs.section()==0 && package()) manage();
                    else if (!empty() && prefs.section()==0) {
                        editing=false; cardOpen=true; key(Key::SELECT);
                    }
                    break;
                case Key::L: prefs.page(-1); break;
                case Key::R: prefs.page(1); break;
                case Key::UP: prefs.move(-1); break;
                case Key::DOWN: prefs.move(1); break;
                case Key::LEFT: prefs.change(-1); break;
                case Key::RIGHT: case Key::A: prefs.change(1); break;
                case Key::X: prefs.change(0); break;
                case Key::Y: if (!empty()) prefs.toggleScope(); break;
                case Key::B: editing=false; break;
                default: break;
            }
            return;
        }
        int n=int(visible.size());
        switch (k) {
            case Key::L: query.clear(); filter(tab-1); break;
            case Key::R: query.clear(); filter(tab+1); break;
            case Key::LEFT: if(n) select((cursor+n-1)%n); break;
            case Key::RIGHT: if(n) select((cursor+1)%n); break;
            case Key::UP: if(n) select(cursor>=columns ? cursor-columns :
                cursor+((n-1-cursor)/columns)*columns); break;
            case Key::DOWN: if(n) select(cursor+columns<n ? cursor+columns :
                ((cursor/columns+1)*columns<n ? n-1 : cursor%columns)); break;
            case Key::MENU: if (n) cardOpen=true; break;
            case Key::X: prefs.prepare(empty()?fs::path{}:games[index()].file); editing=true; break;
            case Key::SELECT:
                savedQuery=query; savedCursor=cursor; searching=true; search.cursor=0; break;
            case Key::Y: favorite(); break;
            case Key::A: case Key::START:
                if (empty() && tab!=0) filter(0);
                else launch=true;
                break;
            case Key::B:
                if (!query.empty()) { query.clear(); filter(tab); }
                else if (empty() && tab!=0) filter(0);
                else back=true;
                break;
            default: break;
        }
    }

    // Coordinates in the same 640 × 480 design space as the drawing routines.
    void tap(int x,int y) {
        if (credits) {
            if (y>=415 && y<472 && x>=22 && x<618) key(Key::B);
            return;
        }
        if (tools.open) {tools.tap(x,y,prefs);return;}
        if (welcome) { if (y>=383 && x>=22 && x<618) closeWelcome(); return; }
        if (resume>=0) {
            if (y>=385 && y<462) {
                if (x>=22 && x<220) key(Key::B);
                if (x>=238 && x<618) key(Key::A);
            } else if (y>=96 && y<176 && x>=22 && x<618) resume=std::min(4,(x-22)/120);
            return;
        }
        if (updates.open) { updates.tap(x,y); return; }
        if (launch || back) return;
        if (cardOpen) {
            if (lab.open) { lab.tap(prefs,x,y); return; }
            if(y>=12 && y<64 && x>=184 && x<319) {manage();return;}
            if (y>=330 && y<379 && x>=22 && x<618) {
                if (x<218) key(Key::X);
                else if (x>=226 && x<408) key(Key::Y);
                else if (x>=416) key(Key::SELECT);
                return;
            }
            if (y>=388 && y<456 && x>=22 && x<618) {
                if (x<226) key(Key::B);
                else if (x>=390 && hasSlots()) key(Key::START);
                else if (x>=238) key(Key::A);
            } else if (y>=12 && y<64 && x>=320 && x<618) key(x<470?Key::L:Key::R);
            return;
        }
        if (searching) {
            if (x<22 || x>=618) return;
            if (y>=18 && y<75 && x>460) key(Key::X);
            else if (y>=88 && y<136 && search.pages()>1) {
                if(x<108) key(Key::L); else if(x>=532) key(Key::R);
            } else if (y>=146 && y<378 && x>=25 && x<610) {
                int i=search.cursor/36*36+(y-146)/58*9+(x-25)/65;
                if(i<int(search.alphabet.size())) { search.cursor=i; key(Key::A); }
            } else if (y>=391 && y<456) key(x<188?Key::B:x<352?Key::Y:Key::START);
            return;
        }
        if (editing) {
            using S=peel::SettingsLayout;
            if (y<60 && x>=S::scope) key(Key::Y);
            else if (y<60 && x>=S::pager && x<640-S::pager) key(x<320?Key::L:Key::R);
            else if (y>=S::top && y<S::top+S::height) {
                if (S::hit(x,S::back,S::side)) key(Key::B);
                else if (S::hit(x,S::reset,S::side)) key(Key::X);
                else if ((prefs.section()==2 || prefs.section()==3) && S::hit(x,S::credits,S::half)) key(Key::SELECT);
                else if (S::hit(x,S::center,(prefs.section()==2 || prefs.section()==3)?S::half:S::span)) key(Key::START);
            }
            else if (y>=66 && y<426 && x>=22 && x<618 && (y-66)%prefs.pitch()<prefs.pitch()-8) {
                int section=prefs.section();
                int next=prefs.first(section)+(y-66)/prefs.pitch();
                if (next>=peel::sections[section+1]) return;
                prefs.row=next;
                if (x>=348) prefs.change(x<475?-1:1);
            }
            return;
        }
        if (y>=18 && y<78) {
            if (x<88) key(Key::LEFT);
            else if (x>552) key(Key::RIGHT);
            else { query.clear(); filter(std::clamp((x-88)/155,0,2)); }
        } else if (y>=90 && y<218 && x>=510) favorite();
        else if (y>=90 && y<218 && x>=22 && x<510 && !empty()) key(Key::MENU);
        else if (y>=235 && y<326 && x>=22 && x<618 && !empty()) {
            int col=x>=320;
            prefs.local=!empty();
            prefs.row=col;
            prefs.change(x < (col?474:166) ? -1 : 1);
        } else if (y>=344 && y<414 && x>=22 && x<618) {
            if (x<226) key(Key::X);
            else if (x>=390 && hasSlots()) key(Key::START);
            else if (x>=238) key(Key::A);
        } else if (y>=424 && x>=466 && updates.state==Updates::Available) updates.show();
        else if (y>=424 && x<155) key(Key::B);
        else if (y>=424 && x>=167 && x<465) key(Key::SELECT);
    }
};
