// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
static inline int stick_board(void) {
    char id[32]={0};
    FILE *fp=fopen("/etc/banana/board","r");
    if (!fp) return STICK_UNKNOWN;
    int ok=fscanf(fp,"%31s",id)==1;
    fclose(fp);
    if (ok && !strcmp(id,"rgds-plus")) return STICK_SINGLE;
    if (ok && !strcmp(id,"rgds")) return STICK_DUAL;
    return STICK_UNKNOWN;
}
