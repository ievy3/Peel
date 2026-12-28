// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <math.h>
#include <string.h>
#define MAP_R2_BIT (1u << 13)

// The first two entries are axis pairs. Others are libretro joypad bits.
// Store a fresh sample for all callbacks, including the combined bitmask.
enum { MAP_STICK=16, MAP_DPAD, MAP_OFF, MAP_RIGHT, MAP_CSTICK, MAP_CAMERA, MAP_L3_ROW=12, MAP_R3_ROW=13, MAP_ROWS=14,
       MAP_L2_ROW=8, MAP_R2_ROW=9 };
static const uint8_t map_sources[MAP_ROWS]={MAP_STICK,MAP_DPAD,8,0,9,1,10,11,12,13,3,2,14,15};
struct button_map { uint8_t target[MAP_ROWS]; };
// L2 or R2 can be a modifier: while it is held, the face buttons move the C-Stick (#57).
enum { MAP_FACE=1|2|256|512 }; // physical B, Y, A, X
static inline int map_virtual_cstick(const struct button_map *m) {
    return m->target[1]==MAP_CSTICK || m->target[MAP_L2_ROW]==MAP_CAMERA || m->target[MAP_R2_ROW]==MAP_CAMERA;
}
struct mapped_input { uint16_t buttons; int16_t x,y,rx,ry; };
// Direct touch owns the pointer until a previously held stick is released
// or pushed deliberately in a new direction. The core otherwise adds the
// same RX/RY offset to every frame, even on the frame of the tap.
struct pointer_guard { int enabled, x, y, held_r3; };
static inline const char *pointer_role(struct pointer_guard *g,const char *role,int disabled,int off) {
    int cstick=role && (!strcmp(role,"c_stick") || !strcmp(role,"C-Stick"));
    g->enabled=!disabled && !cstick;
    g->x=g->y=g->held_r3=0;
    if(disabled)return off?"off":"unavailable";
    if(cstick)return "c_stick";
    return role && (!strcmp(role,"touchscreen_pointer") || !strcmp(role,"Touchscreen Pointer"))
           ? "pointer":"both";
}
static inline int pointer_push(int v,int held) {
    // Ignore small fluctuations and the return stroke towards center.
    return v>(held>0?held:0)+4096 || v<(held<0?held:0)-4096;
}
static inline void pointer_touch(struct pointer_guard *g,struct mapped_input *out,int down) {
    if(!g->enabled || (!down && !g->x && !g->y && !g->held_r3))return;
    int r3=out->buttons & (1u<<15);
    if(down) {
        g->x=out->rx;g->y=out->ry;g->held_r3=r3;
    } else {
        if(!r3)g->held_r3=0;
        if((!out->rx && !out->ry) || pointer_push(out->rx,g->x) || pointer_push(out->ry,g->y))
            g->x=g->y=0;
    }
    if(down || g->x || g->y)out->rx=out->ry=0;
    if(g->held_r3)out->buttons&=~(1u<<15);
}
struct map_state {
    struct button_map config;
    int8_t dx,dy,rdx,rdy;
    uint16_t camera; // face buttons pressed with the modifier, kept from the game until released
    int wait_neutral, right_disabled, deadzone_pct;
    struct pointer_guard pointer;
};
static inline int map_axis(int v,int held) {
    if(v>=15000)return 1;
    if(v<=-15000)return -1;
    if((held>0 && v>10000)||(held<0 && v<-10000))return held;
    return 0;
}
// Match the core's pointer threshold. Preserve speed and sign outside the
// dead zone, and filter physical axes before any digital assignments.
static inline int map_filter_axis(int value,int percent) {
    int limit=32767*percent;
    return value*100>-limit && value*100<limit ? 0 : value;
}
// The 3DS Circle Pad accepts a unit disk. Per-axis calibration can
// saturate both axes, and the libretro core only divides them by 32767.
// Preserve the angle and every in-range value, including full cardinals.
static inline void map_circle_pad(struct mapped_input *out) {
    int x=out->x,y=out->y;
    int64_t r2=(int64_t)x*x+(int64_t)y*y;
    if(r2<=32767*32767)return;
    double scale=32767.0/sqrt((double)r2);
    out->x=(int16_t)(x*scale);
    out->y=(int16_t)(y*scale);
}
static inline struct mapped_input map_sticks(struct map_state *s,uint16_t raw,int x,int y,unsigned tilted,int rx,int ry) {
    x=map_filter_axis(x,s->deadzone_pct);y=map_filter_axis(y,s->deadzone_pct);
    rx=map_filter_axis(rx,s->deadzone_pct);ry=map_filter_axis(ry,s->deadzone_pct);
    struct mapped_input out={0,0,0,(int16_t)rx,(int16_t)ry};
    if(s->wait_neutral) {
        // Only the physical stick needs to recenter after editing its mapping.
        // A drifting axis must not disable the D-pad and every face button.
        if(x*x+(int64_t)y*y<=4900*4900) s->wait_neutral=0;
        x=y=0;
    }
    const uint8_t *dst=s->config.target;
    int dx=((raw>>7)&1)-((raw>>6)&1),dy=((raw>>5)&1)-((raw>>4)&1);
    if(tilted) {x=y=0;raw&=~tilted;} // the held trigger that tilts; the other keeps its assignment
    if(dst[0]==MAP_STICK) {
        out.x=x;out.y=y;
        map_circle_pad(&out);
    }
    s->dx=map_axis(x,s->dx); s->dy=map_axis(y,s->dy);
    if(dst[0]==MAP_DPAD)out.buttons=(s->dx<0?64:s->dx>0?128:0)|(s->dy<0?16:s->dy>0?32:0);
    int dpad=dst[1];
    if(s->right_disabled) {
        out.rx=out.ry=0;
        raw&=~(1u<<15);
        if(dpad==MAP_RIGHT)dpad=MAP_DPAD;
    }
    int mag=dx&&dy?23169:32767; // floor(32767 / sqrt(2))
    if(dpad==MAP_CSTICK || dpad==MAP_RIGHT) {
        // Own the right axes even at rest. Keep the original swap's rounding.
        int strength=dpad==MAP_RIGHT && dx && dy?23170:mag;
        out.rx=dx*strength;out.ry=dy*strength;
    }
    if(dpad==MAP_RIGHT) {
        s->rdx=map_axis(rx,s->rdx);s->rdy=map_axis(ry,s->rdy);
        out.buttons|=(s->rdx<0?64:s->rdx>0?128:0)|(s->rdy<0?16:s->rdy>0?32:0);
    }else s->rdx=s->rdy=0;
    if(dpad==MAP_STICK && (dx||dy)) {
        out.x=dx*mag; out.y=dy*mag;
    } else if(dpad==MAP_DPAD)out.buttons|=raw&240;
    int modifier=(dst[MAP_L2_ROW]==MAP_CAMERA && (raw&(1u<<12))) || (dst[MAP_R2_ROW]==MAP_CAMERA && (raw&MAP_R2_BIT));
    s->camera=raw&MAP_FACE&(modifier?(uint16_t)MAP_FACE:s->camera);
    if(modifier) {
        int cx=((raw>>8)&1)-((raw>>1)&1),cy=(raw&1)-((raw>>9)&1); // A/Y and B/X
        int strength=cx&&cy?23169:32767;
        if(cx||cy) {out.rx=cx*strength;out.ry=cy*strength;}
    }
    raw&=~s->camera;
    for(int i=2;i<MAP_ROWS;i++)if((raw&(1u<<map_sources[i])) && dst[i]<16)
        out.buttons|=1u<<dst[i];
    if((out.buttons&48)==48)out.buttons&=~48;
    if((out.buttons&192)==192)out.buttons&=~192;
    return out;
}
struct map_painter {
    void *ctx;
    void (*box)(void*,int,int,int,int,int,int,uint32_t);
    void (*text)(void*,int,int,int,int,int,uint32_t,const char*,int);
    int panel_width;
};
#ifdef __cplusplus
extern "C" {
#endif
void map_read_profile(const char*,struct button_map*);
void map_open_game(void);
int map_game_event(uint16_t,int,int,struct button_map*);
void map_game_draw(struct map_painter,int,uint16_t,const int16_t axes[4]);
#ifdef __cplusplus
}
#endif
