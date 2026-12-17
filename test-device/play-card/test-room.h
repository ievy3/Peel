// SPDX-License-Identifier: GPL-3.0-or-later
static int mock_state;
static int mock_available(void) { return 1; }
static void mock_leave(void) { mock_state=0; }
static int mock_status(char *text,int size) {
    if(!text) { assert(size==0);return mock_state; }
    snprintf(text,size,"{\"host\":true,\"my_ips\":[\"192.0.2.45\"],\"port\":24872,"
        "\"members\":[{\"nick\":\"Player1\",\"game\":\"private\"},{\"nick\":\"Player2\"}]}");
    return mock_state;
}
static int mock_scan(char *text,int size,int wait) {
    assert(wait>0 && wait<1000);
    snprintf(text,size,"[{\"address\":\"192.0.2.1\",\"port\":321,\"members\":2,\"password\":true}]");
    return 1;
}
static int mock_host(const char *nick,int port,const char *pw) {
    assert(!strcmp(nick,"1234") && port==24872 && !*pw);
    mock_state=1;return 0;
}
static int mock_join(const char *ip,int port,const char *nick,const char *pw) {
    assert(!strcmp(ip,"192.0.2.1") && port==321 && !strcmp(nick,"1234") && !strcmp(pw,"1"));
    mock_state=2;return 0;
}
static void test_rooms(void) {
    char ip[16];
    assert(room_endpoint("192.0.2.1",ip)==24872 && !strcmp(ip,"192.0.2.1"));
    assert(!room_endpoint("1.2.3.4:0",ip) && !room_endpoint("1.2.3.4:65536",ip));
    assert(!room_endpoint("127.0.0.999",ip) && !room_endpoint("1.2.3.4:2xy",ip));
    assert(room_search_text("[",lobby.peers,12)==-1);
    struct tool_view t={.page=1};
    tools_event(&t,2048,-1,-1);
    assert(t.page==2 && lobby.state==-1);
    assert(!room_blocks_load());
    net.available=mock_available; net.host=mock_host;net.join=mock_join;
    net.leave=mock_leave; net.status=mock_status;net.scan=mock_scan;
    for(mock_state=-1;mock_state<=3;mock_state++) {
        assert(room_blocks_load()==(mock_state==1 || mock_state==2));
        assert(!block_room_restore(M_SAVE));
    }
    mock_state=0;
    room_refresh();
    tools_event(&t,256,-1,-1);
    assert(lobby.field==1);
    for(int i=0;i<4;i++) tools_event(&t,0,40+i*59,173);
    tools_event(&t,8,-1,-1);
    assert(!strcmp(lobby.name,"1234"));
    tools_event(&t,0,240,192);
    assert(lobby.state==1 && room_active());
    mock_state=2; room_refresh();
    assert(!strcmp(lobby.info.address,"192.0.2.45:24872"));
    assert(!strcmp(lobby.info.members,"Player1 / Player2"));
    tools_event(&t,256,-1,-1);
    assert(!room_active());
    tools_event(&t,512,-1,-1);
    assert(scanning);
    room_scan_finish();
    assert(lobby.found==1 && lobby.peers[0].locked && t.row==3);
    tools_event(&t,256,-1,-1);
    assert(!strcmp(lobby.address,"192.0.2.1:321") && !room_active());
    t.row=1;tools_event(&t,256,-1,-1);
    tools_event(&t,256,-1,-1);tools_event(&t,8,-1,-1);
    assert(!strcmp(lobby.password,"1") && !lobby.edit[0]);
    t.row=5;tools_event(&t,256,-1,-1);
    assert(lobby.state==2 && !lobby.password[0]);
    tools_event(&t,256,-1,-1);
    assert(lobby.state==0);
    room_close();
    puts("PASS offline fallback, room keyboard, host, discovery, explicit join, participants, secret cleanup and leave");
}
