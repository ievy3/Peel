// SPDX-License-Identifier: GPL-3.0-or-later
SessionTools session;
void askLaunch() {
    if(!empty() && !package() && SessionTools::enabled(prefs) && session.findQuick(slots,prefs))
        session.show(SessionTools::Continue,session.compatible?0:1);
    else launch=true;
}
void sessionKey(Key k) {
    using S=SessionTools;
    auto& s=session;
    if(k==Key::B || k==Key::MENU) {
        if(s.armed)s.show(s.page,s.row);
        else if(s.page==S::Cache)s.show(S::Desk,1);
        else s.show(S::Closed);
        return;
    }
    if(s.armed && k!=Key::X)return;
    if(k==Key::UP || k==Key::DOWN) {
        s.show(s.page,(s.row+s.count()+(k==Key::DOWN?1:-1))%s.count());return;
    }
    if(k!=(s.armed?Key::X:Key::A))return;
    try {
        if(s.page==S::Desk) {
            if(!s.row)s.notice=S::toggle(prefs)?1:-1;
            else if(s.row==1) {
                prefs.prepare(games[index()].file);
                s.cache.scan(prefs.shared.titleId);
                s.show(S::Cache);
            } else if(s.row==3){
                if(empty() || package())return;
                keyboard_name_start(language(prefs.interfaceLanguage()).lang);
                renaming=true;s.notice=0;
            } else {
                lab.start(prefs,games[index()].file);
                lab.go(2,prefs);s.show(S::Closed);
            }
        } else if(s.page==S::Cache) {
            if(s.armed){s.armed=false;s.notice=s.cache.erase(s.row)?1:-1;}
            else {s.armed=s.cache.arm(s.row);s.notice=s.armed?0:-3;}
        } else if(s.page==S::Continue) {
            if(!s.row && (!s.findQuick(slots,prefs) || !s.compatible)){s.notice=-4;return;}
            s.load=!s.row;s.show(S::Closed);launch=true;
        } else if(s.page==S::Recovery) {
            if(s.row<2) {
                prefs.prepare(games[index()].file);
                if(!s.row && (prefs.shared.root.empty() || prefs.shared.profile==".off")){s.notice=-5;return;}
                s.retry=s.row+1;s.show(S::Closed);launch=true;
            } else if(s.row==2) {
                if(!LibraryTools::preset(prefs)){s.notice=-6;return;}
                s.notice=LibraryTools::profile(prefs)?1:-1;
            } else {
                if(s.row==3){tools.show(nullptr,slots);tools.run("export");}
                s.show(S::Closed);
            }
        }
    } catch(...) {s.notice=-1;s.armed=false;}
}
void sessionTap(int x,int y) {
    if(x<22 || x>=618)return;
    if(y>=397 && y<459)sessionKey(x<222?Key::B:session.armed?Key::X:Key::A);
    else if(!session.armed && y>=79 && y<79+session.count()*58) {
        int i=(y-79)/58;
        if(session.row==i)sessionKey(Key::A);
        else session.show(session.page,i);
    }
}
