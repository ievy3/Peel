// SPDX-License-Identifier: GPL-3.0-or-later
#include "rooms.h"
#include <arpa/inet.h>
#include <json/json.hpp>
#include <cstdio>
using nlohmann::json;

// Only render the fields the menu needs. Never pass raw room announcements
// (including title metadata) to the renderer, log or diagnostics.
static std::string safe(const json& field,size_t limit) {
    if(!field.is_string()) return {};
    std::string s;
    for(unsigned char c:field.get_ref<const std::string&>()) {
        if(s.size()==limit) break;
        if(c>=32 && c<=126) s.push_back(c);
    }
    return s;
}
extern "C" void room_status_text(const char *text,room_summary *out) {
    *out={};
    auto j=json::parse(text,nullptr,false);
    if(!j.is_object()) return;
    auto ip=safe(j["address"],48);
    if(j["host"]==true) {
        // The host joins its own room via loopback. Other players need a LAN IP.
        ip.clear();
        if(j["my_ips"].is_array()) for(const auto& field:j["my_ips"]) {
            auto candidate=safe(field,16);
            struct in_addr addr;
            if(inet_pton(AF_INET,candidate.c_str(),&addr)==1 &&
               addr.s_addr && (ntohl(addr.s_addr)>>24)!=127) { ip=candidate;break; }
        }
    }
    if(!ip.empty() && j["port"].is_number_unsigned())
        snprintf(out->address,sizeof out->address,"%s:%u",ip.c_str(),j["port"].get<unsigned>());
    snprintf(out->error,sizeof out->error,"%s",safe(j["error"],39).c_str());
    std::string members;
    if(j["members"].is_array()) for(auto& player:j["members"]) {
        if(!player.is_object()) continue;
        auto name=safe(player["nick"],20);
        if(name.empty()) continue;
        if(!members.empty()) members+=" / ";
        members+=name;
        if(members.size()>=80) break;
    }
    snprintf(out->members,sizeof out->members,"%s",members.c_str());
}
extern "C" int room_search_text(const char *text,room_peer *out,int capacity) {
    auto j=json::parse(text,nullptr,false);
    if(!j.is_array()) return -1;
    int n=0;
    for(auto& entry:j) {
        if(n>=capacity) break;
        if(!entry.is_object() || !entry["port"].is_number_unsigned()) continue;
        const auto ip=safe(entry["address"],16);
        auto port=entry["port"].get<uint64_t>();
        struct in_addr addr;
        if(!port || port>65535 || inet_pton(AF_INET,ip.c_str(),&addr)!=1) continue;
        auto& peer=out[n++];
        snprintf(peer.address,sizeof peer.address,"%s",ip.c_str());
        peer.port=int(port);
        peer.players=entry["members"].is_number_unsigned()?entry["members"].get<unsigned>()%100:0;
        peer.locked=entry["password"]==true;
    }
    return n;
}
