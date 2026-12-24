// SPDX-License-Identifier: GPL-3.0-or-later
#include "r29/test-font.h"
static void test_game_fonts() {
    using F=peel::GameFonts;
    font_test::validate();
    vector<Item> items={{"First.3dsx","First","SD 1  /  Font.3dsx"},
                        {"Second.3dsx","Second","SD 2  /  Font.3dsx"}};
    Catalog c(items);
    auto selectFont=[&]{
        c.key(Key::X); c.key(Key::L); c.key(Key::L); c.key(Key::Y);c.key(Key::UP);c.key(Key::UP);
        assert(c.editing && c.prefs.local && c.appRow==1);
    };
    selectFont();
    auto root=c.fonts.root;
    assert(root.string().find(fs::current_path().string()+"/data/")==0);
    fs::create_directories(root/"fonts");
    font_test::write(root/"fonts/A broken.bin",{1,2,3});
    font_test::write(root/"fonts/B font.bin",font_test::fixture());
    font_test::write(root/"shared_font.bin",font_test::fixture(0x14000080));
    fs::create_symlink(root/"shared_font.bin",root/"fonts/alias.bin");
    vector<uint8_t> buffer(peel_font::limit);
    assert(!peel_font::load(root.string(),"fonts/alias.bin",buffer.data(),buffer.size()));
    assert(!peel_font::load(root.string(),"shared_font.bin",buffer.data(),120));
    assert(peel_font::load(root.string(),"shared_font.bin",buffer.data(),buffer.size()) && buffer[131]=='U');
    auto original=c.prefs.global;
    c.key(Key::RIGHT);
    assert(!c.fonts.rejected.empty() && F::selected(c.prefs).empty());
    c.key(Key::RIGHT);
    assert(c.fonts.rejected.empty() && F::selected(c.prefs)=="fonts/B font.bin");
    assert(peel::read(c.prefs.path).at(F::key)=="fonts/B font.bin");
    for(auto tag:{"en","ko","zh-cn","zh-hant"})for(int w:{640,1024}) {
        auto l=language(tag);
        View v(w,w*3/4,l.lang);
        v.settings(l,items[0],c.prefs,false,&c);
        if(w==640)for(int i=0;i<2;++i){
            std::ofstream out("font-"+string(tag)+std::to_string(i)+".rgb",std::ios::binary);
            out.write(reinterpret_cast<const char*>(v.panels[i].data()),w*w*3);
        }
    }
    c.key(Key::B);c.select(1);selectFont();
    assert(F::selected(c.prefs).empty());
    c.tap(365,peel::SettingsLayout::list+5*c.prefs.pitch()+10);
    assert(F::selected(c.prefs)=="shared_font.bin");
    c.key(Key::B);c.select(0);selectFont();
    assert(F::selected(c.prefs)=="fonts/B font.bin");
    fs::remove(root/"fonts/B font.bin");
    c.fonts.scan();assert(!c.fonts.found(c.prefs));
    c.key(Key::X);assert(F::selected(c.prefs).empty() && c.prefs.global==original);
    c.key(Key::B);c.select(1);c.showOverrides();
    assert(c.session.changes.size()==1 && c.session.changes[0].key==F::key);
    c.sessionKey(Key::A); c.sessionKey(Key::X);
    assert(F::selected(c.prefs).empty() && fs::exists(root/"shared_font.bin"));
    puts("PASS per-game fonts, two cards, relocated and relative pointers, bad data, missing files, symlinks, touch and reset");
}
