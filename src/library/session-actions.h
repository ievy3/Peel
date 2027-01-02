// SPDX-License-Identifier: GPL-3.0-or-later
SessionTools session;
void askLaunch() {
#ifdef PEEL_BACKGROUND_SAVE
    if(!empty() && !package())session.checkSaves(games[index()].file);
#endif
    if(!empty() && !package() && session.offerResume(slots,prefs))return;
    launch=true;
}
// Only explicit, different values. Never rewrite a whole profile to reset one row.
void showOverrides(int selected=0) {
    using namespace peel;
    auto& s=session;
    s.review=false;
    auto& list=s.changes;
    list.clear();
    auto lang=language(prefs.interfaceLanguage()).lang;
    prefs.prepare(games[index()].file);
    for(int i=0;i<int(options.size());++i){
        const auto& opt=options[i];
        if(globalOnly(i) || sharedGraphics(i) || !prefs.game.count(opt.key))continue;
        int own=prefs.index(i,true),base=prefs.index(i,false);
        if(own!=base)list.push_back({opt.key,opt.name.get(lang),opt.choices[own].title.get(lang),opt.choices[base].title.get(lang)});
    }
    if(plugin::selected(prefs)!=".off")list.push_back({plugin::key,"3GX",plugin::selected(prefs),off.title.get(lang)});
    if(!GameFonts::selected(prefs).empty())
        list.push_back({GameFonts::key,GameFonts::label.get(lang),GameFonts::title(prefs,lang),GameFonts::normal.get(lang)});
    if(int mode=lab::scaleMode(prefs))list.push_back({"peel_dynamic_scale",
        Text{"Auto scale","자동 배율","动态分辨率","動態解析度"}.get(lang),lab::modeTitles[mode].get(lang),lab::modeTitles[0].get(lang)});
    if(int floor=lab::topMinimum(prefs);floor!=lab::defaultTopMinimum)
        list.push_back({"peel_top_min",lab::topMinimumLabel.get(lang),options[0].choices[floor].title.get(lang),
                        options[0].choices[lab::defaultTopMinimum].title.get(lang)});
    if(int floor=lab::bottomMinimum(prefs);floor!=lab::defaultBottomMinimum)
        list.push_back({"peel_bottom_min",lab::bottomMinimumLabel.get(lang),options[0].choices[floor].title.get(lang),
                        options[0].choices[lab::defaultBottomMinimum].title.get(lang)});
    if(SessionTools::enabled(prefs))list.push_back({"peel_quick_resume",
        Text{"Quick resume","빠른 이어하기","快速继续","快速繼續"}.get(lang),SessionTools::policyName(prefs,lang),off.title.get(lang)});
    auto base=resolveMap(prefs.global),own=resolveMap(prefs.global,prefs.game);
    const char* physical[]={"Stick","D-pad","A","B","X","Y","L1","R1","L2","R2","START","SELECT"};
    const char* target[]={"B","Y","SELECT","START","↑","↓","←","→","A","X","L","R","ZL","ZR","","","Circle Pad","D-pad",off.title.get(lang),Text{"Swap with right stick","오른쪽 스틱과 교환","与右摇杆互换","與右搖桿互換"}.get(lang)};
    for(int i=0;i<MAP_ROWS;i++)if(own.target[i]!=base.target[i])
        list.push_back({mapKey(i),string(buttonTitle(lang))+" · "+physical[i],target[own.target[i]],target[base.target[i]]});
    s.show(SessionTools::Overrides,std::max(0,std::min(selected,int(list.size())-1)));
}
void sessionKey(Key k) {
    using S=SessionTools;
    auto& s=session;
    if(k==Key::B || k==Key::MENU) {
        if(s.armed)s.show(s.page,s.row);
        else if(s.page==S::Cache)s.show(S::Desk,1);
        else if(s.page==S::Overrides && s.review) {
            s.review=false;
            if(s.successfulTrial)s.show(S::Closed);
            else s.show(S::Recovery,4);
        }
        else if(s.page==S::Overrides)s.show(S::Desk,4);
        else s.show(S::Closed);
        return;
    }
    if(s.page==S::Overrides){
        int n=s.count();
        if(!n)return;
        if(s.armed){
            if(k!=Key::X)return;
            s.armed=false;
            try {
                if(s.review) {
                    if(peel::read(prefs.path)!=prefs.game || peel::read(prefs.defaults)!=prefs.global) {
                        s.notice=-1;return;
                    }
                    if(s.successfulTrial) {
                        if(!S::write(prefs,s.recovered)){s.notice=-1;return;}
                        s.review=false;s.show(S::Closed);
                    }else {
                        if(!peel::save(prefs.path.string()+".trial",s.recovered)){s.notice=-1;return;}
                        s.retry=3;s.show(S::Closed);launch=true;
                    }
                    return;
                }
                auto next=prefs.game;
                const auto& key=s.changes[s.row].key;
                next.erase(key);
                if(key.find("peel_map_")==0){
                    bool any=false;
                    for(int i=0;i<MAP_ROWS;i++)any|=next.count(peel::mapKey(i))!=0;
                    if(!any)next.erase("peel_map_title");
                }
                if(peel::read(prefs.defaults)!=prefs.global || !S::write(prefs,next)){s.notice=-1;return;}
                showOverrides(s.row);s.notice=1;
            }catch(...){s.notice=-1;}
        }else if(k==Key::A){s.notice=0;s.armed=true;}
        else if(k==Key::UP || k==Key::DOWN || k==Key::LEFT || k==Key::RIGHT){
            int step=k==Key::LEFT?-5:k==Key::RIGHT?5:k==Key::UP?-1:1;
            s.show(S::Overrides,std::abs(step)==5?std::clamp(s.row+step,0,n-1):(s.row+n+step)%n);
        }
        return;
    }
    if(s.armed && k!=Key::X)return;
    if(k==Key::UP || k==Key::DOWN) {
        int next=s.row;
        do next=(next+s.count()+(k==Key::DOWN?1:-1))%s.count(); while(s.hidden(next));
        s.show(s.page,next);return;
    }
    if(k!=(s.armed?Key::X:Key::A))return;
    try {
        if(s.page==S::Desk) {
            if(!s.row)s.notice=S::toggle(prefs)?1:-1;
            else if(s.row==1) {
                prefs.prepare(games[index()].file);
                s.cache.scan(prefs.shared.titleId);
                s.show(S::Cache);
            } else if(s.row==4){showOverrides();
            } else if(s.row==3){
                if(empty() || package())return;
                keyboard_name_start(language(prefs.interfaceLanguage()).lang);
                typing=0;renaming=true;s.notice=0;
            } else {
                lab.start(prefs,games[index()].file);
                lab.go(2,prefs);s.show(S::Closed);
            }
        } else if(s.page==S::Cache) {
            if(s.armed){s.armed=false;s.notice=s.cache.erase(s.row)?1:-1;}
            else {s.armed=s.cache.arm(s.row);s.notice=s.armed?0:-3;}
        } else if(s.page==S::Continue) {
            const bool recover=s.emergency && s.row==0;
            const bool quick=s.row==int(s.emergency) && (!s.emergency || s.alsoQuick);
            if((recover || quick) && !s.unchangedState(slots,recover)){s.notice=-4;return;}
            s.restoreMode=recover?s.rescueMode:quick?s.quickMode:-1;
            s.rescueLoad=recover;s.load=quick;
            s.show(S::Closed);launch=true;
        } else if(s.page==S::Recovery) {
            if(s.row<2) {
                prefs.prepare(games[index()].file);
                if(!s.row && peel::plugin::selected(prefs)==".off" && (prefs.shared.root.empty() || prefs.shared.profile==".off")){s.notice=-5;return;}
                s.retry=s.row+1;s.show(S::Closed);launch=true;
            } else if(s.row==2 && !LibraryTools::preset(prefs)) {
                prefs.prepare(games[index()].file);
                std::error_code ec;
                // One try for one launch. Settings and states stay as they are.
                if(s.rendererTried || (S::otherRenderer(prefs)==1 && fs::exists(peel::rendererMark,ec))){s.notice=-6;return;}
                s.retry=4;s.show(S::Closed);launch=true;
            } else if(s.row==2) {
                s.notice=LibraryTools::profile(prefs)?1:-1;
            } else {
                if(s.row==4 && s.previous){s.review=true;s.show(S::Overrides);return;}
                if(s.row==3){tools.show(nullptr,slots);tools.run("export");}
                s.show(S::Closed);
            }
        }
    } catch(...) {s.notice=-1;s.armed=false;}
}
void sessionTap(int x,int y) {
    if(x<22 || x>=618)return;
    if(y>=397 && y<459)sessionKey(x<222?Key::B:session.armed?Key::X:Key::A);
    else if(session.page==SessionTools::Overrides){
        if(session.armed)return;
        if(y>=12 && y<68 && x>=432){sessionKey(x<530?Key::LEFT:Key::RIGHT);return;}
        if(y>=79 && y<369 && (y-79)%58<51){
            int i=session.row/5*5+(y-79)/58;
            if(i<session.count()) {
                if(i==session.row)sessionKey(Key::A);else session.show(session.page,i);
            }
        }
    }
    else if(!session.armed && y>=79 && y<79+session.count()*58) {
        int i=0;
        while(i<session.count() && (session.hidden(i) || session.line(i)!=(y-79)/58))i++;
        if(i==session.count())return;
        if(session.row==i)sessionKey(Key::A);
        else session.show(session.page,i);
    }
}
