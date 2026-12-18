// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "rooms.h"
#include <stdatomic.h>
#include <arpa/inet.h>
static struct {
    int (*available)(void),(*host)(const char*,int,const char*),
        (*join)(const char*,int,const char*,const char*),
        (*status)(char*,int),(*scan)(char*,int,int);
    void (*leave)(void);
} net;
// Only the opt-out is persistent. Core networking is initialized at launch.
#define ROOM_OFF PEEL_LAYOUT_ROOT "/wireless.off"
static int room_off;
static double room_closing_until;
static void rooms_startup(void) {
    room_off=access(ROOM_OFF,F_OK)==0;
    if(room_off) setenv("PEEL_NET","0",1);
}
static int rooms_toggle(void) {
    if(room_off) {
        if(unlink(ROOM_OFF) && errno!=ENOENT) return 0;
    } else {
        int fd=open(ROOM_OFF,O_CREAT|O_EXCL|O_WRONLY|O_CLOEXEC,0600);
        if(fd<0) return 0;
        close(fd);
    }
    room_off=!room_off;
    return 1;
}
static void rooms_bind(void *core) {
    net.available=dlsym(core,"peel_net_available");
    net.host=dlsym(core,"peel_net_host");
    net.join=dlsym(core,"peel_net_join");
    net.leave=dlsym(core,"peel_net_leave");
    net.status=dlsym(core,"peel_net_status");
    net.scan=dlsym(core,"peel_net_scan");
}
static int rooms_supported(void) {
    return net.available && net.host && net.join && net.leave && net.status && net.scan;
}
static int rooms_ready(void) {
    return !room_off && rooms_supported() && net.available();
}
static struct {
    char name[18],address[24],password[33],edit[33];
    int field,key,shift,state,problem,found,pick;
    struct room_summary info;
    struct room_peer peers[12];
} lobby;
static pthread_t scan_thread;
static int scanning,scan_result;
static atomic_int scan_done;
static char scan_text[4096];
static void *room_scan_worker(void *unused) {
    (void)unused;
    scan_result=net.scan(scan_text,sizeof scan_text,1000);
    atomic_store(&scan_done,1);
    return NULL;
}
static void room_scan_finish(void) {
    if(!scanning) return;
    pthread_join(scan_thread,NULL);
    scanning=0;
    lobby.found=scan_result<0?-1:room_search_text(scan_text,lobby.peers,12);
    lobby.pick=0;
    if(lobby.found<=0) lobby.problem=lobby.found?2:3;
}
static void room_reset_edit(void) {
    lobby.field=0;
    explicit_bzero(lobby.edit,sizeof lobby.edit);
}
static void room_close(void) {
    room_scan_finish();
    room_reset_edit();
    explicit_bzero(lobby.password,sizeof lobby.password);
}
static void room_refresh(void) {
    if(scanning && atomic_load(&scan_done)) room_scan_finish();
    if(!rooms_ready()) { lobby.state=-1;return; }
    char text[4096]={0};
    lobby.state=net.status(text,sizeof text);
    room_status_text(text,&lobby.info);
}
static int room_connected_or_joining(int state) { return state==1 || state==2; }
static int room_active(void) { return room_connected_or_joining(lobby.state); }
// A hotkey can run long after the room tab closed. Query only the live phase.
static int room_load_warning(void) {
    if(net.status && room_connected_or_joining(net.status(NULL,0))) return STATE_IN_ROOM;
    // r35net reports Off before the worker finishes a pending join (up to 5 s).
    return now()<room_closing_until ? STATE_ROOM_CLOSING : 0;
}
static int room_endpoint(const char *input,char ip[16]) {
    size_t len=strcspn(input,":");
    if(len==0 || len>15) return 0;
    memcpy(ip,input,len); ip[len]=0;
    struct in_addr a;
    if(inet_pton(AF_INET,ip,&a)!=1) return 0;
    if(!input[len]) return 24872;
    const char *s=input+len+1;
    if(!*s || strlen(s)>5 || strspn(s,"0123456789")!=strlen(s)) return 0;
    long port=strtol(s,NULL,10);
    return port<=65535?(int)port:0;
}
static void room_connect(int host) {
    char ip[16];
    int port=host?24872:room_endpoint(lobby.address,ip);
    if(!port) { lobby.problem=1;return; }
    int rc=host?net.host(lobby.name,port,lobby.password):
        net.join(ip,port,lobby.name,lobby.password);
    explicit_bzero(lobby.password,sizeof lobby.password);
    lobby.problem=rc==-2?6:rc?2:0;
    room_refresh();
}
