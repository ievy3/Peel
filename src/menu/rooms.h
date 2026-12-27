// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
struct room_summary { char error[40],address[64],names[4][21]; int count,hosting; };
struct room_peer { char address[16]; int port,players,locked; };
void room_status_text(const char *text,struct room_summary *summary);
int room_search_text(const char *text,struct room_peer *rooms,int capacity);
#ifdef __cplusplus
}
#endif
