// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "include/peel_paths.h"
#include <spawn.h>
#include <sys/wait.h>
#include <sstream>
#include <signal.h>
#include "release-notes.h"

// Update channel words for updates-view.h (which is included inside View), shared with the
// host tests that check their width at both sizes.
namespace channel_text {
inline const peel::Text row{"Update channel","업데이트 채널","更新通道","更新通道"};
inline const peel::Text stable{"Stable","안정판","稳定版","穩定版"};
inline const peel::Text beta{"Beta","베타","测试版","測試版"};
inline const peel::Text aboutStable{"Stable: full releases only.","안정판: 정식 버전만 받습니다.",
    "稳定版：仅接收正式版。","穩定版：僅接收正式版。"};
inline const peel::Text aboutBeta{"Beta: also pre-releases, which may contain experimental features.",
    "베타: 실험 기능이 포함될 수 있는 프리릴리즈도 받습니다.",
    "测试版：也接收可能包含实验性功能的预发布版。","測試版：也接收可能包含實驗性功能的預發佈版。"};
inline const peel::Text noStable{"No stable release yet","아직 정식 버전이 없습니다","尚无稳定版","尚無穩定版"};
inline const peel::Text noStableNote{"Choose Beta to receive pre-releases.",
    "프리릴리즈를 받으려면 베타를 선택하세요.",
    "如需接收预发布版，请选择测试版。","如需接收預發佈版，請選擇測試版。"};
inline const peel::Text unavailable{"No usable update ZIP","사용 가능한 설치 ZIP이 없습니다",
    "没有可用的更新包","沒有可用的更新套件"};
inline const peel::Text retry{"The release files are missing or invalid. Check again later.",
    "배포 파일이 없거나 올바르지 않습니다. 나중에 다시 확인하세요.",
    "发布文件缺失或无效，请稍后重试。","發佈檔案缺失或無效，請稍後重試。"};
inline const peel::Text unsignedZip{"This release is not signed","서명이 없는 배포 파일입니다","此版本没有签名","此版本沒有簽章"};
inline const peel::Text unsignedNote{"Nothing was installed. Check again later.","설치하지 않았습니다. 나중에 다시 확인하세요.","未安装任何内容，请稍后重试。","未安裝任何內容，請稍後重試。"};
inline const peel::Text badSignature{"Signature does not match","서명이 올바르지 않습니다","签名不匹配","簽章不符"};
inline const peel::Text badSignatureNote{"Nothing was installed. Your current version is unchanged.","설치하지 않았습니다. 지금 버전은 그대로입니다.","未安装任何内容，当前版本保持不变。","未安裝任何內容，目前版本保持不變。"};
inline const peel::Text noCrypto{"Cannot check the signature","서명을 확인할 수 없습니다","无法验证签名","無法驗證簽章"};
inline const peel::Text noCryptoNote{"Nothing was installed. See the Peel page on GitHub.","설치하지 않았습니다. GitHub의 Peel 페이지를 확인하세요.","未安装任何内容，请查看 GitHub 上的 Peel 页面。","未安裝任何內容，請查看 GitHub 上的 Peel 頁面。"};
inline const peel::Text oldBackup{"That version does not check update signatures.","복구할 버전은 업데이트 서명을 확인하지 않습니다.","该版本不验证更新签名。","該版本不驗證更新簽章。"};
inline const peel::Text noNewerStable{"No newer stable release","더 새로운 안정판이 없습니다",
    "没有更新的稳定版","沒有更新的穩定版"};
inline const peel::Text keepNote{"This version stays installed until a newer stable release.",
    "더 새로운 안정판이 나올 때까지 지금 버전을 유지합니다.",
    "在推出更新的稳定版前保留当前版本。","在推出更新的穩定版前保留目前版本。"};
inline const peel::Text latestStable{"Latest stable","최신 안정판","最新稳定版","最新穩定版"};
inline const peel::Text latestBeta{"Latest beta","최신 베타","最新测试版","最新測試版"};
}

// The child owns HTTPS, ZIP validation and the filesystem transaction. The picker
// keeps both displays and polls the child's short status lines alongside input.
struct Updates {
    const fs::path config;
    enum State { Idle, Checking, Latest, Available, Download, Verify, Install, Restart, Error };
    State state=Idle;
    // previews is the update channel: true is Beta (full releases and pre-releases), false is
    // Stable (full releases only). Automatic, manual and pre-install checks all pass it on.
    bool open=false, startup=true, previews=true, confirm=false;
    // False when updates.conf exists but cannot be read. Its fallback values are never written.
    bool readable=true;
    int row=0, percent=0, revision=0, fd=-1;
    pid_t worker=-1;
    // False when the backup predates signed updates. Its own updater will not check signatures.
    bool previousVerifies=false;
    // reason is the last word of a "current" check result: none, older or same.
    string current, previous, latest, bytes, digest, error, buffer, reason;

    enum NotesPage { Closed, Installed, Preview };
    NotesPage notesPage=Closed;
    ReleaseNotes localNotes, remoteNotes;
    bool fetchingNotes=false;
    bool reading() const { return notesPage!=Closed; }
    const ReleaseNotes& notes() const { return notesPage==Preview?remoteNotes:localNotes; }
    bool canRead() const {return !localNotes.items.empty() && !busy() && !confirm;}
#ifdef PEEL_UPDATE_PAGE // only the handhelds' updater can fetch the notes
    bool canPreview() const {return false;}
#else
    bool canPreview() const {return state==Available && !confirm && (worker<0 || fetchingNotes);}
#endif
    void readInstalled() { localNotes.selected=0; notesPage=Installed; }
    void readPreview() {
        notesPage=Preview;
        remoteNotes.selected=0;
        if (remoteNotes.tag!=latest && !fetchingNotes) {
            remoteNotes={};
            start("notes");
        }
    }

    static string release(const fs::path& dir) {
        std::ifstream f(dir/"runtime/peel-runtime.json");
        string line;
        while (std::getline(f,line)) {
            auto key=line.find("\"release\"");
            if (key==string::npos) continue;
            auto a=line.find('"',key+9);
            if (a==string::npos) break;
            auto b=line.find('"',a+1);
            if (b!=string::npos && b-a<=32) return line.substr(a+1,b-a-1);
        }
#ifdef PEEL_UPDATE_PAGE // an app that is installed as a whole
        std::ifstream version(dir/"VERSION");
        if (version>>line) return "v"+line;
#endif
        return {};
    }
    static bool verifies(const fs::path& dir) {
        std::ifstream f(dir/"update.py",std::ios::binary);
        string text{std::istreambuf_iterator<char>(f),{}};
        return text.find("peel3ds-release-v1")!=string::npos;
    }
    // Read both together: the first frame can bring a backup back after this was first read.
    void loadBackup() {
        const fs::path dir=PEEL_DATA_ROOT "/updates/previous";
        previous=release(dir);
        previousVerifies=verifies(dir);
    }
    // Files an earlier Peel run leaves in /data/peel. The tile creates /data/peel and
    // standalone.log on every launch, a fresh install included, so neither counts.
    static bool earlierRun(const fs::path& root) {
        static const char* const traces[]={"updates","library.conf","settings.conf","games",
            "names.conf","last.log","last.1.log","save","states","vault","installed","stick.conf",
            "keyboard-language.cfg","learning-v1.bin","guard.log","diagnostics","cheats","amiibo",
            "camera","core-options.cfg","background.png"};
        for (auto name:traces) {
            std::error_code ec;
            auto type=fs::symlink_status(root/name,ec).type();
            // libstdc++ also sets ec for a missing path, so test the type first. A trace that
            // cannot be examined keeps the existing behavior.
            if (type==fs::file_type::not_found) continue;
            if (ec || type!=fs::file_type::none) return true;
        }
        return false;
    }
    // A failed first save must not turn this session's library.conf, etc. into evidence
    // of a pre-channel install. An empty marker needs no data blocks or rename.
    fs::path pendingStable() const { return config.string()+".stable-pending"; }
    void markStable() const {
        int f=::open(pendingStable().c_str(),O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);
        if (f>=0) { ::fsync(f); ::close(f); }
    }
    // Every version since v0.1.4 reads check_on_start and prereleases, and rewrites the whole
    // file with only those two keys. prereleases therefore stays the deciding key, so a restore
    // to an older version and back keeps the channel. channel is written beside it for people.
    bool persist(bool start,bool beta) const {
        if (!readable) return false;
        peel::Values values;
        try { values=peel::read(config); } catch (...) { return false; }
#ifdef PEEL_UPDATE_PAGE
        // Not check_on_start: the builds that had no check wrote "off" there by themselves.
        values["android_check"]=start?"on":"off";
#else
        values["check_on_start"]=start?"on":"off";
#endif
        values["prereleases"]=beta?"on":"off";
        values["channel"]=beta?"beta":"stable";
        if (!peel::save(config,values)) return false;
        // A saved choice (including an explicit switch to Beta) supersedes the marker.
        ::unlink(pendingStable().c_str());
        return true;
    }
    explicit Updates(fs::path file=PEEL_DATA_ROOT "/updates.conf") : config(std::move(file)) {
        current=release(".");
        localNotes=ReleaseNotes::installed(current);
        loadBackup();
        peel::Values cfg;
        try { cfg=peel::read(config); }
        catch (...) { startup=false; readable=false; return; }
#ifdef PEEL_UPDATE_PAGE
        startup=cfg["android_check"]!="off";
#elif !PEEL_UPDATES
        startup=false;
#else
        startup=cfg["check_on_start"]!="off";
#endif
        auto pre=cfg.find("prereleases"), channel=cfg.find("channel");
        std::error_code ec;
        if (pre!=cfg.end()) previews=pre->second!="off";
        else if (channel!=cfg.end()) previews=channel->second!="stable";
        // A file without the key keeps today's default. Without the file, only a card with no
        // trace of an earlier run is a new installation, which starts on Stable.
        else if (fs::exists(config,ec) || ec) previews=true;
        else previews=!fs::exists(pendingStable(),ec) && !ec && earlierRun(config.parent_path());
        if (channel==cfg.end() || channel->second!=(previews?"beta":"stable") || pre==cfg.end()) {
            if (!persist(startup,previews) && !previews && pre==cfg.end() && channel==cfg.end()) {
                markStable();
                fail("storage");
            }
        }
    }
    ~Updates() {
        if (fd>=0) close(fd);
        if (worker>0 && (state==Checking || fetchingNotes)) kill(worker,SIGTERM);
        if (worker>0) waitpid(worker,nullptr,WNOHANG);
    }
    bool busy() const { return state>=Download && state<=Restart; }
    void fail(string why) { state=Error; error=why; confirm=false; }
    void start(const string& action) {
#ifdef PEEL_UPDATE_PAGE // the app around this program asks, and no worker is needed
        if (action!="check" || fd>=0) return;
        buffer.clear(); error.clear(); latest.clear(); bytes.clear(); digest.clear(); reason.clear();
        fd=PEEL_UPDATE_CHECK();
        if (fd<0) fail("network"); else state=Checking;
        return;
#elif !PEEL_UPDATES
        fail("unavailable");
        return;
#endif
        if (worker>0) return;
        bool preview=action=="notes";
        auto startFailed=[&]() { if (!preview) fail("storage"); };
        int p[2];
        if (pipe2(p,O_CLOEXEC)<0) { startFailed(); return; }
        vector<string> args={"/usr/bin/python3","-IB","./update.py",action};
        if (preview) args.push_back(latest);
        else if (action=="restore") args.push_back(previous);
        else {
            args.push_back(previews?"1":"0");
            if (action=="install") args.insert(args.end(),{latest,bytes,digest});
        }
        vector<char*> argv;
        for (auto& a:args) argv.push_back(a.data());
        argv.push_back(nullptr);
        posix_spawn_file_actions_t io;
        posix_spawn_file_actions_init(&io);
        posix_spawn_file_actions_adddup2(&io,p[1],STDOUT_FILENO);
        pid_t pid;
        int rc=posix_spawn(&pid,argv[0],&io,nullptr,argv.data(),environ);
        posix_spawn_file_actions_destroy(&io);
        close(p[1]);
        if (rc) { close(p[0]); startFailed(); return; }
        worker=pid; fd=p[0]; fcntl(fd,F_SETFL,O_NONBLOCK);
        buffer.clear();
        fetchingNotes=preview;
        if (preview) return;
        error.clear(); percent=0; confirm=false;
        if (action=="check") {
            state=Checking; remoteNotes={}; latest.clear(); bytes.clear(); digest.clear(); reason.clear();
        } else state=action=="restore"?Verify:Download;
    }
#ifdef PEEL_UPDATE_PAGE
    // The library runs anew after each game. The app keeps its last answer until the app itself starts again.
    void resume(const fs::path& answer) {
        std::ifstream in(answer);
        string line;
        if (std::getline(in,line)) { if (!line.compare(0,10,"available ")) message(line); }
        else if (startup) start("check"); // the library was gone before the first answer
    }
#endif
    void message(const string& line) {
        std::istringstream fields(line);
        string cmd;
        fields>>cmd;
        if (cmd=="available" && fields>>latest>>bytes>>digest) state=Available;
        else if (cmd=="current" && fields>>latest) {
            if (!(fields>>reason)) reason.clear();
            if (latest=="-") latest.clear();
            state=Latest;
        }
        else if (cmd=="progress" && fields>>percent) state=Download;
        else if (cmd=="verify") state=Verify;
        else if (cmd=="install") state=Install;
        else if (cmd=="restart") state=Restart;
        else if (cmd=="error" && fields>>error) fail(error);
        else fail("invalid");
    }
    void drain() {
        char data[512];
        for (;;) {
            ssize_t n=::read(fd,data,sizeof data);
            if (n<0 && errno==EINTR) continue;
            if (n<0 && errno==EAGAIN) break;
            if (n<=0) {
                close(fd); fd=-1;
#ifdef PEEL_UPDATE_PAGE
                if (state==Checking) fail("network");
                break;
#endif
                int status=0;
                while (waitpid(worker,&status,0)<0 && errno==EINTR) {}
                worker=-1;
                if (fetchingNotes) {
                    fetchingNotes=false;
                    if (WIFEXITED(status) && WEXITSTATUS(status)==0)
                        remoteNotes=ReleaseNotes::parse(buffer,latest);
                    buffer.clear();
                    break;
                }
                if (state==Checking || (busy() && state!=Restart)) fail("storage");
                break;
            }
            // Never pass preview data to the update command parser.
            if (fetchingNotes) {
                if (buffer.size()<=ReleaseNotes::maxBytes) buffer.append(data,n);
                continue;
            }
            buffer.append(data,n);
            size_t pos;
            while ((pos=buffer.find('\n'))!=string::npos) {
                message(buffer.substr(0,pos));
                buffer.erase(0,pos+1);
            }
        }
    }
    void show() {
        open=true; row=0; confirm=false; ++revision;
#ifdef PEEL_UPDATE_PAGE
        if (state==Error) state=Idle; // of the check at the start, which nobody asked for
#endif
    }
    void key(Key k) {
        if (busy()) return;
        ++revision;
        if (k==Key::X && canRead()) {readInstalled();return;}
        if (k==Key::Y && canPreview()) {readPreview();return;}
        if (k==Key::B || k==Key::MENU) {
            if (confirm) confirm=false; else open=false;
            return;
        }
#ifdef PEEL_UPDATE_PAGE
        if (k==Key::UP || k==Key::DOWN) row^=1;
        else if (row==1 && (k==Key::A || k==Key::LEFT || k==Key::RIGHT)) {
            if (persist(!startup,previews)) startup=!startup;
            else if (state!=Available) fail("storage");
        } else if (row==0 && k==Key::A) {
            if (state==Available) PEEL_UPDATE_OPEN(); else start("check");
        }
        return;
#endif
        if (k==Key::UP || k==Key::DOWN) {
            row=(row+(k==Key::UP?4:1))%5; confirm=false;
            return;
        }
        if (worker>0) return;
        if (row==1 || row==2) {
            if (k!=Key::A && k!=Key::RIGHT && k!=Key::LEFT) return;
            bool first=row==1;
            bool a=first?!startup:startup, b=first?previews:!previews;
            // The channel and the startup check are separate settings in one file.
            if (!persist(a,b)) { fail("storage"); return; }
            startup=a; previews=b;
            if (!first) start("check");
        } else if (k==Key::A) {
            if (row==0) start("check");
            else if ((row==3 && state==Available) || (row==4 && !previous.empty())) {
                if (confirm) start(row==3?"install":"restore");
                else confirm=true;
            }
        }
    }
    void tap(int x,int y) {
        if (busy() || x<22 || x>=618) return;
        if (y>=415 && y<470) {
            if (x<146) key(Key::B);
            else if (x>=154 && x<320 && canRead()) key(Key::X);
            else if (x>=328 && x<476 && canPreview()) key(Key::Y);
            else if (x>=484) key(Key::A);
        } else if (y>=72 && y<397 && (y-72)%65<56) {
            int i=(y-72)/65;
#ifdef PEEL_UPDATE_PAGE
            if (i>1) return;
#endif
            if (row!=i) confirm=false;
            row=i; key(Key::A);
        }
    }
};
