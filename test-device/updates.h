// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <spawn.h>
#include <sys/wait.h>
#include <sstream>
#include <signal.h>
#include "release-notes.h"

// The child owns HTTPS, ZIP validation and the filesystem transaction. The picker
// keeps both displays and polls the child's short status lines alongside input.
struct Updates {
    const fs::path config="/data/peel/updates.conf";
    enum State { Idle, Checking, Latest, Available, Download, Verify, Install, Restart, Error };
    State state=Idle;
    bool open=false, startup=true, previews=true, confirm=false;
    int row=0, percent=0, revision=0, fd=-1;
    pid_t worker=-1;
    string current, previous, latest, bytes, digest, error, buffer;

    enum NotesPage { Closed, Installed, Preview };
    NotesPage notesPage=Closed;
    ReleaseNotes localNotes, remoteNotes;
    bool fetchingNotes=false;
    bool reading() const { return notesPage!=Closed; }
    const ReleaseNotes& notes() const { return notesPage==Preview?remoteNotes:localNotes; }
    bool canRead() const {return !localNotes.items.empty() && !busy() && !confirm;}
    bool canPreview() const {return state==Available && !confirm && (worker<0 || fetchingNotes);}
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
        return {};
    }
    Updates() {
        current=release(".");
        localNotes=ReleaseNotes::installed(current);
        previous=release("/data/peel/updates/previous");
        try {
            auto cfg=peel::read(config);
            startup=cfg["check_on_start"]!="off";
            previews=cfg["prereleases"]!="off";
        } catch (...) { startup=false; }
    }
    ~Updates() {
        if (fd>=0) close(fd);
        if (worker>0 && (state==Checking || fetchingNotes)) kill(worker,SIGTERM);
        if (worker>0) waitpid(worker,nullptr,WNOHANG);
    }
    bool busy() const { return state>=Download && state<=Restart; }
    void fail(string why) { state=Error; error=why; confirm=false; }
    void start(const string& action) {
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
            state=Checking; remoteNotes={}; latest.clear(); bytes.clear(); digest.clear();
        } else state=action=="restore"?Verify:Download;
    }
    void message(const string& line) {
        std::istringstream fields(line);
        string cmd;
        fields>>cmd;
        if (cmd=="available" && fields>>latest>>bytes>>digest) state=Available;
        else if (cmd=="current" && fields>>latest) state=Latest;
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
    void show() { open=true; row=0; confirm=false; ++revision; }
    void key(Key k) {
        if (busy()) return;
        ++revision;
        if (k==Key::X && canRead()) {readInstalled();return;}
        if (k==Key::Y && canPreview()) {readPreview();return;}
        if (k==Key::B || k==Key::MENU) {
            if (confirm) confirm=false; else open=false;
            return;
        }
        if (k==Key::UP || k==Key::DOWN) {
            row=(row+(k==Key::UP?4:1))%5; confirm=false;
            return;
        }
        if (worker>0) return;
        if (row==1 || row==2) {
            if (k!=Key::A && k!=Key::RIGHT && k!=Key::LEFT) return;
            bool first=row==1;
            bool a=first?!startup:startup, b=first?previews:!previews;
            if (!peel::save(config,{{"check_on_start",a?"on":"off"},{"prereleases",b?"on":"off"}})) {
                fail("storage"); return;
            }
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
            if (row!=i) confirm=false;
            row=i; key(Key::A);
        }
    }
};
