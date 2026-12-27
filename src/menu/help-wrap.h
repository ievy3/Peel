// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <string.h>
#include <stdlib.h>

// Both menus measure in their own font and physical pixels. Offsets below are
// UTF-8 byte boundaries. A normal break never splits a Korean or Latin word.
typedef int (*help_width_fn)(const char*,void*);
enum { HELP_BYTES=384 };
static inline unsigned help_next(const char **p) {
    unsigned c=(unsigned char)*(*p)++;
    if(c<128)return c;
    int n=c<224?1:c<240?2:3;
    c&=(1u<<(6-n))-1;
    while(n-- && ((unsigned char)**p&192)==128)c=(c<<6)|((unsigned char)*(*p)++&63);
    return c;
}
static inline int help_han(unsigned c) {
    return (c>=0x3400 && c<=0x9fff) || (c>=0xf900 && c<=0xfaff);
}
static inline int help_break(unsigned prev,unsigned next,int space) {
    if(prev=='+' || next=='+' || prev=='/' || next=='/' || prev=='(' || prev==0xff08 ||
       prev==0x201c || prev==0x300c || prev==0x300e || next==0x3001 || next==0x3002 ||
       next==0xff0c || next==0xff01 || next==0xff1f || next==0xff1a || next==0xff1b ||
       next==0xff09 || next==0x201d || next==0x300d || next==0x300f ||
       (next<128 && strchr(".,:;?!%)",next)))return 0;
    return space || help_han(prev) || help_han(next) || prev==0x3002 || prev==0xff0c;
}
// Keep short labels and values with their unit, e.g. SD card and 30 FPS.
static inline int help_join(const char *start,const char *end,const char *next) {
    if(end-start>=2 && end[-2]=='S' && end[-1]=='D' && (end-start==2 || end[-3]==' '))return 1;
    if(end[-1]<'0' || end[-1]>'9')return 0;
    return !strncmp(next,"FPS",3) || !strncmp(next,"GB",2) || !strncmp(next,"MB",2) ||
           !strncmp(next,"Hz",2) || !strncmp(next,"ms",2);
}
static inline int help_wrap(const char *s,int width,char lines[][HELP_BYTES],int limit,
                            help_width_fn measure,void *ctx) {
    int n=0;
    while(*s && n<limit) {
        while(*s==' ' || *s=='\n')++s;
        if(!*s)break;
        char *buf=lines[n++];
        if(!strchr(s,'\n') && strlen(s)<HELP_BYTES && measure(s,ctx)<=width) {
            strcpy(buf,s);
            break;
        }
        const char *p=s,*best=NULL,*resume=NULL;
        int score=0;
        while(*p && *p!='\n') {
            unsigned prev=help_next(&p);
            const char *after=p;
            while(*after==' ')++after;
            const char *peek=after;
            int end=!*peek || *peek=='\n';
            if(!end && ((!help_break(prev,help_next(&peek),after!=p)) ||
                         (after!=p && help_join(s,p,after)))) {p=after;continue;}
            size_t len=(size_t)(p-s);
            if(len>=HELP_BYTES)break;
            memcpy(buf,s,len);buf[len]=0;
            int w=measure(buf,ctx);
            if(w>width)break;
            if(end){best=p;resume=after;break;}
            // Balance the final two lines. Favor a sentence boundary over
            // a slightly more symmetric split in the middle of a sentence.
            if(n<limit && w>=width/3) {
                int rest=measure(after,ctx);
                if(rest<=width && !strchr(after,'\n')) {
                    int cost=abs(w-rest)+((prev=='.'||prev==0x3002||prev=='!'||prev=='?')?0:width/4);
                    if(!score || cost+1<score){score=cost+1;best=p;resume=after;}
                    if(w>=rest && score<=width/4)break;
                }
            }
            if(!score){best=p;resume=after;}
            p=after;
        }
        if(!best) {
            // A single token exceeded the available width.
            p=s;
            while(*p && *p!='\n') {
                help_next(&p);
                size_t len=(size_t)(p-s);
                if(len>=HELP_BYTES)break;
                memcpy(buf,s,len);buf[len]=0;
                if(best && measure(buf,ctx)>width)break;
                best=resume=p;
            }
        }
        size_t len=(size_t)(best-s);
        memcpy(buf,s,len);buf[len]=0;
        s=resume;
        while(*s==' ' || *s=='\n')++s;
        if(n==limit && *s) {
            while(len) {
                if(len+4<=HELP_BYTES) {
                    memcpy(buf+len,"…",4);
                    if(measure(buf,ctx)<=width)break;
                }
                do --len;while(len && ((unsigned char)buf[len]&192)==128);
            }
            if(!len)buf[0]=0;
        }
    }
    return n;
}
