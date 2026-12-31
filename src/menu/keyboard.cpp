// SPDX-License-Identifier: GPL-3.0-or-later
// Compiled against the same Azahar applet header as the bundled r29 cores.
// SWKBD invokes Execute during retro_run. The menu runs between frames.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <dlfcn.h>
#include <memory>
#include <string>
#include "core/frontend/applets/swkbd.h"
#include "compose.h"
#include "pinyin.h"
#include "kana.h"
#include "keyboard.h"
#include "mii-profiles.h"
#include "mii-register.h"

extern "C" int mii_choose(void* record,unsigned size,int cancel,unsigned initial,mii_prompt prompt) {
    using namespace peel::mii;
    if(!record || size!=sizeof(Record))return 0;
    Record standard;
    memcpy(standard.data(),record,size);
    if(auto name=getenv("PEEL_MII_NAME"))setName(standard,name);
    const char* setting=getenv("PEEL_MII");
    if(!setting || !*setting || !strcmp(setting,"auto")){
        auto local=saved();
        if(!local.empty())standard=local.front().bytes;
    }else if(strcmp(setting,"default")){
        auto list=profiles();
        if(!strcmp(setting,"ask") && prompt){
            auto builtIn=label(standard);
            std::vector<const char*> names{builtIn.c_str()};
            for(auto& p:list)names.push_back(p.name.c_str());
            int i=prompt(names.data(),int(names.size()),cancel,initial);
            if(i<0 && cancel)return 1;
            if(i>0 && size_t(i)<=list.size())standard=list[i-1].bytes;
        }else for(auto& p:list)if(p.id==setting){standard=p.bytes;break;}
    }
    memcpy(record,standard.data(),size);
    return 0;
}

extern "C" int mii_register(const char* save,const char** note) {
    auto done=peel::mii::registerBuiltIn(save,getenv("PEEL_MII_NAME"));
    *note=done.note;
    return done.added;
}

namespace {
using namespace Frontend;
using namespace peel::typing;
using std::string;
using Submit=ValidationError (*)(SoftwareKeyboard*,const string&,uint8_t);
using Validate=ValidationError (*)(const SoftwareKeyboard*,const string&);
using Register=void (*)(Core::System*,std::shared_ptr<SoftwareKeyboard>);
static_assert(sizeof(KeyboardConfig)==88 && sizeof(SoftwareKeyboard)==144);

class GameKeyboard final : public SoftwareKeyboard {
public:
    Submit finish=nullptr;
    Validate check=nullptr;
    std::atomic<bool> pending{false};
    Editor edit;
    keyboard_view view{};
    int lang=0,mode=KB_LATIN;
    bool retry=false;
    struct Language {int mode;const char* code;const char* name;};
    static constexpr Language languages[KB_LANG_COUNT]={
        {KB_LATIN,"en","English"},{KB_HANGUL,"ko","한국어"},
        {KB_HANS,"zh-cn","简体中文"},{KB_HANT,"zh-hant","繁體中文"},
        {KB_KANA,"ja","日本語"},{KB_ACCENTS,"latin","Latin (Áé)"}
    };
    int base_mode=KB_LATIN,base_shift=0;
    using Clock=std::chrono::steady_clock;
    static constexpr auto double_tap=std::chrono::milliseconds(350);
    Clock::time_point shift_deadline{};
    bool latin() const {return mode==KB_LATIN || mode==KB_ACCENTS;}
    int current_language() const {
        int active=mode==KB_SYMBOLS?base_mode:mode;
        for(int i=0;i<KB_LANG_COUNT;i++)if(active==languages[i].mode)return i;
        return 0;
    }
    static int preferred_language() {
        const char* path=getenv("PEEL_KEYBOARD_PREF");
        if(!path || !*path)return KB_LATIN;
        int fd=open(path,O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
        if(fd<0)return KB_LATIN;
        char code[16];
        auto n=read(fd,code,sizeof code);
        close(fd);
        if(n<=0 || n>=(ssize_t)sizeof code)return KB_LATIN;
        std::string_view value(code,n);
        if(value.back()=='\n')value.remove_suffix(1);
        for(auto& l:languages)if(value==l.code)return l.mode;
        return KB_LATIN;
    }
    void remember() {
        const char* path=getenv("PEEL_KEYBOARD_PREF");
        if(!path || !*path || mode==KB_SYMBOLS || view.numeric)return;
        string temp=string(path)+".XXXXXX";
        int fd=mkstemp(temp.data());
        if(fd<0)return;
        string code=string(languages[current_language()].code)+"\n";
        bool saved=write(fd,code.data(),code.size())==(ssize_t)code.size();
        if(close(fd) || !saved || rename(temp.c_str(),path))unlink(temp.c_str());
    }
    void symbols(){
        if(mode==KB_SYMBOLS) {
            select_mode(base_mode);
            if(mode==base_mode)view.shift=base_shift;
            return;
        }
        base_mode=mode;base_shift=view.shift;
        select_mode(KB_SYMBOLS);
    }
    void open_languages(){
        view.cursor=current_language();
        view.picker=1;
    }
    void choose(int index){
        view.picker=0;view.error[0]=0;
        int next=languages[index].mode;
        if(next==mode)return;
        if(mode==KB_SYMBOLS && next==base_mode)symbols();
        else select_mode(next);
        if(mode==next)remember();
    }
    int picker_input(uint16_t down,int tx,int ty){
        if(tx>=0) {
            for(int i=0;i<KB_LANG_COUNT;i++){
                auto& k=view.languages[i];
                if(tx>=k.x && tx<k.x+k.w && ty>=k.y && ty<k.y+k.h) {
                    choose(i);return 1;
                }
            }
            if(tx<132 || tx>=508 || ty<26 || ty>=454)view.picker=0;
        } else if(down&(1|2|4))view.picker=0;
        else if(down&16)view.cursor=(view.cursor+KB_LANG_COUNT-1)%KB_LANG_COUNT;
        else if(down&32)view.cursor=(view.cursor+1)%KB_LANG_COUNT;
        else if(down&256)choose(view.cursor);
        else return 0;
        return 1;
    }

    Pinyin dict;
    string raw;
    int page=0;
    bool chinese() const {return mode==KB_HANS || mode==KB_HANT;}
    void message(const char* msg){snprintf(view.error,sizeof view.error,"%s",msg);}
    void reset_composition(){
        dict.release();raw.clear();page=0;
    }
    void erase(){
        if(raw.empty())edit.erase();else raw.pop_back();
        page=0;
    }
    // A long reading can span several syllables. Offer one character for
    // the longest matching prefix, retaining the rest for the next choice.
    Pinyin::Results choices(size_t& matched) const {
        for(matched=std::min<size_t>(7,raw.size());matched;--matched) {
            auto list=dict.lookup(std::string_view(raw).substr(0,matched),mode==KB_HANT,page);
            if(list.count)return list;
        }
        return {};
    }
    void pick(int i){
        size_t consumed=0;
        auto list=choices(consumed);
        if(i<0 || i>=8 || !list.chars[i]) {
            message(tr("Check the pinyin.","병음을 확인하세요.","请检查拼音。","請檢查拼音。"));return;
        }
        if(!edit.add(list.chars[i],view.limit)){warn(ValidationError::MaxLengthExceeded);return;}
        raw.erase(0,consumed);page=0;
    }
    void turn(int step){
        size_t consumed=0;
        int pages=(choices(consumed).count+7)/8;
        if(pages)page=(page+step+pages)%pages;
    }
    bool commit_reading(){
        if(raw.empty())return true;
        if(chinese()){
            message(tr("Choose a character first.","먼저 한자를 선택하세요.","请先选字。","請先選字。"));return false;
        }
        auto kana=convert_kana(raw,view.shift);
        if(!kana.complete){
            message(tr("Finish the romaji syllable.","로마자 입력을 완성하세요.","请补全罗马音。","請補全羅馬字。"));return false;
        }
        if(edit.text.size()+kana.text.size()>config.max_text_length){
            warn(ValidationError::MaxLengthExceeded);return false;
        }
        for(auto c:kana.text)edit.add(c,view.limit);
        raw.clear();return true;
    }
    void select_mode(int next) {
        if(next==mode)return;
        bool next_cn=next==KB_HANS || next==KB_HANT;
        if(!(next_cn && chinese()) && !commit_reading())return;
        if(next_cn && !dict.load("runtime/pinyin.bin")){
            message(tr("Pinyin dictionary unavailable.","병음 사전을 열 수 없습니다.","无法打开拼音词典。","無法開啟拼音詞典。"));return;
        }
        if(!next_cn)dict.release();
        page=0;mode=next;view.shift=KB_LOWER;shift_deadline={};
    }
    void shift(Clock::time_point at=Clock::now()){
        if(latin()) {
            if(view.shift==KB_LOWER){
                view.shift=KB_ONCE;
                shift_deadline=at+double_tap;
            } else {
                view.shift=view.shift==KB_ONCE && at<=shift_deadline ? KB_LOCKED : KB_LOWER;
                shift_deadline={};
            }
        } else if(chinese()) {
            if(!raw.empty())pick(0);
            else choose(mode==KB_HANS?3:2);
        }
        else if(mode!=KB_SYMBOLS)view.shift=!view.shift;
    }
    void letter(char32_t c){
        bool jp=mode==KB_KANA;
        if(((chinese() || jp) && c>='a' && c<='z') || (jp && (c=='-' || c=='\''))) {
            if(jp && c==39 && !raw.ends_with("n")) {
                message(tr("Use n' for ん.","ん은 n'로 입력하세요.","输入 n' 表示 ん。","輸入 n' 表示 ん。"));return;
            }
            if(raw.size()>=(jp?96u:16u)) {
                message(tr("Confirm this part first.","먼저 입력을 확정하세요.","请先确认输入。","請先確認輸入。"));return;
            }
            if(chinese() && edit.text.size()>=config.max_text_length) {
                warn(ValidationError::MaxLengthExceeded);return;
            }
            raw+=char(c);page=0;
            if(jp) {
                auto kana=convert_kana(raw,view.shift);
                if(kana.complete && edit.text.size()+kana.text.size()>config.max_text_length) {
                    raw.pop_back();warn(ValidationError::MaxLengthExceeded);
                }
            }
        } else if(commit_reading())insert(c);
    }
    void candidate_row() {
        size_t matched=0;
        auto list=choices(matched);
        int pages=(list.count+7)/8;
        snprintf(view.reading,sizeof view.reading,"%s",raw.c_str());
        if(pages && matched==raw.size())snprintf(view.page,sizeof view.page,"%d/%d",page+1,pages);
        else if(pages)snprintf(view.page,sizeof view.page,"%.*s   %d/%d",int(matched),raw.c_str(),page+1,pages);
        key(0,20,102,55,49,KB_PAGE,"<",-1);
        for(int i=0;i<8;i++){
            string label;
            if(list.chars[i])utf8(label,list.chars[i]);
            key(0,80+60*i,102,55,49,KB_CANDIDATE,label,i);
        }
        key(0,560,102,55,49,KB_PAGE,">",1);
    }

    int ok() const {
        return config.button_config==ButtonConfig::Dual?1:config.button_config==ButtonConfig::Triple?2:0;
    }
    const char* tr(const char* en,const char* ko,const char* cn,const char* tw) const {
        return lang==1?ko:lang==2?cn:lang==3?tw:en;
    }
    void Execute(const KeyboardConfig& request) override {
        SoftwareKeyboard::Execute(request);
        shift_deadline={};
        data_ready=false;
        data={};
        reset_composition();
        if(!retry) {
            view={};edit={};mode=base_mode=KB_LATIN;base_shift=0;
            if(request.type!=KeyboardType::NumPad)select_mode(preferred_language());
        } else if(chinese()){
            int previous=mode;mode=KB_LATIN;select_mode(previous);
        }
        view.picker=0;
        retry=false;
        view.error_only=0;
        view.limit=config.max_text_length;
        view.numeric=config.type==KeyboardType::NumPad;
        view.buttons=ok()+1;
        if(edit.text.size()>config.max_text_length)edit={};
        snprintf(view.hint,sizeof view.hint,"%s",config.hint_text.c_str());
        for(char* p=view.hint;*p;p++)if(*p=='\n'||*p=='\r')*p=' ';
        pending=true;
    }
    void ShowError(const string& message) override {
        // The core immediately calls Execute again for retryable errors.
        // For a terminal error show just the message and acknowledge it.
        snprintf(view.error,sizeof view.error,"%s",message.c_str());
        retry=true;view.error_only=1;
        pending=true;
    }
    void warn(ValidationError error) {
        const char* why=tr("Check the input.","입력 내용을 확인하세요.","请检查输入。","請檢查輸入。");
        switch(error) {
        case ValidationError::MaxLengthExceeded:
            why=tr("Character limit reached.","더 입력할 수 없습니다.","字数已达上限。","字數已達上限。");break;
        case ValidationError::FixedLengthRequired:
            why=tr("Fill all positions.","지정된 글자 수를 채우세요.","请输入指定长度。","請輸入指定長度。");break;
        case ValidationError::EmptyInputNotAllowed:
        case ValidationError::BlankInputNotAllowed:
            why=tr("Enter some text.","내용을 입력하세요.","请输入内容。","請輸入內容。");break;
        case ValidationError::MaxDigitsExceeded:
            why=tr("Too many digits.","숫자 입력 한도를 초과했습니다.","数字过多。","數字過多。");break;
        case ValidationError::AtSignNotAllowed:
        case ValidationError::PercentNotAllowed:
        case ValidationError::BackslashNotAllowed:
            why=tr("This character is not allowed.","사용할 수 없는 문자입니다.","此字符不可用。","此字元不可用。");break;
        default:break;
        }
        snprintf(view.error,sizeof view.error,"%s",why);
    }
    void insert(char32_t c) {
        if(view.numeric && (c<U'0'||c>U'9'))return;
        if(c=='\n'&&!config.multiline_mode)return;
        auto& f=config.filters;
        if(f.prevent_at && c=='@'){warn(ValidationError::AtSignNotAllowed);return;}
        if(f.prevent_percent && c=='%'){warn(ValidationError::PercentNotAllowed);return;}
        if(f.prevent_backslash && c=='\\'){warn(ValidationError::BackslashNotAllowed);return;}
        if(f.prevent_digit && c>='0' && c<='9' &&
           std::count_if(edit.text.begin(),edit.text.end(),[](char32_t x){return x>='0'&&x<='9';})>=config.max_digits) {
            warn(ValidationError::MaxDigitsExceeded);return;
        }
        if(!edit.add(c,config.max_text_length)){warn(ValidationError::MaxLengthExceeded);return;}
        // A digit, space or rejected key does not consume a pending capital.
        bool capital=(c>=U'A' && c<=U'Z') || (c>=U'À' && c!=U'ß');
        if(mode==KB_HANGUL || (latin() && view.shift==KB_ONCE && capital))view.shift=KB_LOWER;
    }
    bool submit(int button) {
        if(view.error_only){reset_composition();retry=false;edit={};view={};pending=false;return true;}
        if(button<0 || button>ok())return false;
        if(button==ok() && !commit_reading())return false;
        string answer=button==ok()?encode(edit.text):"";
        if(button==ok()) {
            if(config.accept_mode<AcceptedInput::Anything || config.accept_mode>AcceptedInput::FixedLength) {
                warn(ValidationError::CallbackFailed);return false;
            }
            // NoButton bypasses validation in the bundled Finalize implementation.
            if(config.button_config==ButtonConfig::None) {
                auto err=check(this,answer);
                if(err!=ValidationError::None){warn(err);return false;}
            }
        }
        auto err=finish(this,answer,uint8_t(button));
        if(err!=ValidationError::None){warn(err);return false;}
        reset_composition();pending=false;
        return true;
    }
    void key(int row,int x,int y,int w,int h,int action,const string& label,int value=0) {
        if(view.count>=int(std::size(view.keys)))return;
        auto& k=view.keys[view.count++];
        k={x,y,w,h,row,action,value,{}};
        snprintf(k.label,sizeof k.label,"%s",label.c_str());
    }
    void layout(int language) {
        lang=language;view.count=0;view.mode=mode;
        view.used=int(edit.text.size());
        view.reading[0]=view.page[0]=0;
        string tail;
        size_t start=edit.text.size()>56?edit.text.size()-56:0;
        for(size_t i=start;i<edit.text.size();i++)
            if(edit.text[i]=='\n')tail+=" / ";else utf8(tail,edit.text[i]);
        if(mode==KB_KANA && !raw.empty()) {
            auto kana=convert_kana(raw,view.shift);
            tail+=encode(kana.text);
            if(kana.complete)view.used+=int(kana.text.size());
        }
        snprintf(view.tail,sizeof view.tail,"%s",tail.c_str());
        auto erase=tr("Del","지움","删除","刪除");
        if(view.error_only) {
            key(0,20,384,600,55,KB_BUTTON,tr("OK","확인","确认","確認"));
            view.focus=0;return;
        }
        if(view.numeric) {
            for(int i=0;i<9;i++)
                key(i/3,20+(i%3)*202,102+(i/3)*69,196,62,KB_LETTER,std::to_string(i+1),'1'+i);
            key(3,20,309,398,62,KB_LETTER,"0",'0');
            key(3,424,309,196,62,KB_ERASE,erase);
        } else {
            view.current=current_language();
            for(int i=0;i<KB_LANG_COUNT;i++){
                auto& k=view.languages[i];
                k={148,86+52*i,344,48,i,KB_LANGUAGE,i,{}};
                snprintf(k.label,sizeof k.label,"%s",languages[i].name);
            }
            const bool upper=view.shift && mode!=KB_KANA;
            std::u32string_view rows[]={U"1234567890",upper?U"QWERTYUIOP":U"qwertyuiop",
                upper?U"ASDFGHJKL":U"asdfghjkl",upper?U"ZXCVBNM":U"zxcvbnm"};
            if(mode==KB_HANGUL) {
                rows[1]=upper?U"ㅃㅉㄸㄲㅆㅛㅕㅑㅒㅖ":U"ㅂㅈㄷㄱㅅㅛㅕㅑㅐㅔ";
                rows[2]=U"ㅁㄴㅇㄹㅎㅗㅓㅏㅣ";rows[3]=U"ㅋㅌㅊㅍㅠㅜㅡ";
            } else if(mode==KB_SYMBOLS) {
                rows[0]=U"!@#$%^&*()";rows[1]=U"-_=+[]{}\\|";
                rows[2]=U";:'\",.<>?";rows[3]=U"/~\x60¡¿·…";
            } else if(mode==KB_ACCENTS) {
                rows[0]=upper?U"ÁÉÍÓÚÑÜÇÀÈ":U"áéíóúñüçàè";
                rows[1]=upper?U"ÂÊÎÔÛÄËÏÖŸ":U"âêîôûäëïöÿ";
                rows[2]=upper?U"ÌÒÙÃÕÅÆØŒ":U"ìòùãõåæøœ";
                rows[3]=U"ß¡¿ªº.-";
            }
            if(mode==KB_KANA)rows[0]=U"12345678-'";
            for(int r=0;r<4;r++) {
                if(r==0 && chinese() && !raw.empty()){candidate_row();continue;}
                int y=102+r*55;
                if(r==3 && mode==KB_SYMBOLS)key(r,20,y,86,49,KB_LETTER,"•",0x2022);
                else if(r==3)key(r,20,y,86,49,KB_SHIFT,
                              mode==KB_KANA?(view.shift?"かな":"カナ"):
                              chinese()?(raw.empty()?(mode==KB_HANS?"繁":"简"):tr("Pick","선택","选字","選字")):
                              view.shift==KB_LOCKED?tr("Caps","고정","锁定","鎖定"):
                              tr("Shift","시프트","切换","切換"));
                int x=r==3?110:r==2?50:20;
                for(char32_t c:rows[r]) {
                    string label;utf8(label,c);
                    if(mode==KB_KANA && c=='-')label="ー";
                    key(r,x,y,55,49,KB_LETTER,label,int(c));x+=60;
                }
                if(r==3)key(r,532,y,88,49,KB_ERASE,erase);
            }
            key(4,20,322,172,49,KB_LANGUAGE,languages[view.current].name);
            key(4,198,322,80,49,KB_SYMBOLS,mode==KB_SYMBOLS?"ABC":"!?#");
            const char* space=chinese() && !raw.empty()?tr("Pick","선택","选字","選字"):
                              mode==KB_KANA && !raw.empty()?tr("Set","확정","确定","確定"):
                              tr("Space","공백","空格","空格");
            key(4,284,322,config.multiline_mode?238:336,49,KB_SPACE,space);
            if(config.multiline_mode)key(4,528,322,92,49,KB_ENTER,tr("Enter","줄바꿈","换行","換行"));
        }
        int step=608/view.buttons;
        for(int i=0;i<view.buttons;i++) {
            const int index=i==ok()?2:i;
            string title=index==2?tr("OK","확인","确认","確認"):index==1?tr("I forgot","잊어버림","忘记了","忘記了"):
                         tr("Cancel","취소","取消","取消");
            if(size_t(index)<config.button_text.size() && !config.button_text[index].empty())
                title=config.button_text[index];
            key(view.numeric?4:5,20+i*step,384,step-8,55,KB_BUTTON,title,i);
        }
        view.focus=std::clamp(view.focus,0,view.count-1);
    }

    void activate(const keyboard_key& k) {
        if(k.action!=KB_SHIFT)shift_deadline={};
        view.error[0]=0;
        switch(k.action) {
        case KB_BUTTON:submit(k.value);break;
        case KB_LETTER:letter(k.value);break;
        case KB_SPACE:
            if(raw.empty())insert(' ');
            else if(chinese())pick(0);
            else commit_reading();
            break;
        case KB_ENTER:if(commit_reading())insert('\n');break;
        case KB_ERASE:erase();break;
        case KB_SHIFT:shift();break;
        case KB_CANDIDATE:pick(k.value);break;
        case KB_PAGE:turn(k.value);break;
        case KB_SYMBOLS:symbols();break;
        case KB_LANGUAGE:open_languages();break;
        default:break;
        }
    }
    void move(int dx,int dy) {
        auto& cur=view.keys[view.focus];
        int rows=view.keys[view.count-1].row+1;
        int target=(cur.row+dy+rows)%rows;
        int best=2000;
        for(int i=0;i<view.count;i++) {
            auto& k=view.keys[i];
            if(k.row!=target)continue;
            int delta=k.x+k.w/2-cur.x-cur.w/2;
            int dist=dx?(delta*dx+639)%640+1:std::abs(delta);
            if(dist<best){best=dist;view.focus=i;}
        }
    }
};
std::shared_ptr<GameKeyboard> board;
int name_button,name_save;
string name_text;
}

// The library is a separate process. Use the same layout, composition and
// dictionary as the game keyboard without loading an emulator core.
extern "C" void keyboard_name_start(int lang) {keyboard_text_start(lang,56,0);}
// Text has Cancel, Restore and Save. A number has Cancel and Save, so Save is button 1 there.
extern "C" void keyboard_text_start(int lang,int limit,int numeric) {
    name_button=-1;
    name_text.clear();
    board=std::make_shared<GameKeyboard>();
    board->lang=lang;
    name_save=numeric?1:2;
    board->finish=[](SoftwareKeyboard*,const string& s,uint8_t b){
        if(b==name_save && s.find_first_not_of(" \t\r\n")==string::npos)
            return ValidationError::BlankInputNotAllowed;
        name_button=b;name_text=s;
        return ValidationError::None;
    };
    KeyboardConfig c{};
    c.max_text_length=limit;
    c.accept_mode=AcceptedInput::Anything;
    if(numeric)c.type=KeyboardType::NumPad;
    c.button_config=numeric?ButtonConfig::Dual:ButtonConfig::Triple;
    board->Execute(c);
}
extern "C" int keyboard_name_result(const char** text){
    *text=name_text.c_str();
    return name_button;
}

extern "C" int keyboard_install(void* core) {
    auto system=reinterpret_cast<Core::System*>(dlsym(core,"_ZN4Core6System10s_instanceE"));
    auto install=reinterpret_cast<Register>(dlsym(core,"_ZN4Core6System24RegisterSoftwareKeyboardESt10shared_ptrIN8Frontend16SoftwareKeyboardEE"));
    auto finish=reinterpret_cast<Submit>(dlsym(core,"_ZN8Frontend16SoftwareKeyboard8FinalizeERKNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEEh"));
    auto check=reinterpret_cast<Validate>(dlsym(core,"_ZNK8Frontend16SoftwareKeyboard13ValidateInputERKNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEE"));
    if(!system||!install||!finish||!check)return 0;
    board=std::make_shared<GameKeyboard>();
    board->finish=finish;board->check=check;
    install(system,board);
    return 1;
}
extern "C" int keyboard_pending(){return board && board->pending;}
extern "C" const keyboard_view* keyboard_display(int language) {
    if(!keyboard_pending())return nullptr;
    board->layout(language);
    return &board->view;
}
extern "C" int keyboard_cancel() {
    if(keyboard_pending() && board->view.picker){board->view.picker=0;return 1;}
    return keyboard_pending() && (board->view.error_only || board->ok()>0) && board->submit(0);
}
extern "C" int keyboard_input(uint16_t down,int tx,int ty) {
    if(!keyboard_pending())return 0;
    auto& v=board->view;
    if(!v.count)board->layout(board->lang);
    if(v.picker)return board->picker_input(down,tx,ty);
    if(tx>=0) {
        for(int i=0;i<v.count;i++) {
            auto& k=v.keys[i];
            if(tx>=k.x && tx<k.x+k.w && ty>=k.y && ty<k.y+k.h) {
                v.focus=i;
                board->activate(k);
                return 1;
            }
        }
        return 0;
    }
    // A activates the focused key, including Shift. X has the same timing.
    if(down && !(down&(256|512)))board->shift_deadline={};
    if(down&4)return keyboard_cancel();
    if(down&8)board->submit(board->ok());
    else if(down&256)board->activate(v.keys[v.focus]);
    else if(down&1) {
        if(v.error_only)return keyboard_cancel();
        v.error[0]=0;board->erase();
    } else if(down&16)board->move(0,-1);
    else if(down&32)board->move(0,1);
    else if(down&64)board->move(-1,0);
    else if(down&128)board->move(1,0);
    else if(!v.numeric && !v.error_only && (down&2)){
        board->open_languages();
    } else if(!v.numeric && !v.error_only && (down&512)) {
        v.error[0]=0;board->shift();
    } else if(board->chinese() && !board->raw.empty() && (down&3072)) {
        v.error[0]=0;board->turn((down&1024)?-1:1);
    }
    else return 0;
    return 1;
}
