// SPDX-License-Identifier: GPL-3.0-or-later
// Never paint the panel buffer still being scanned out. Blocking commits
// retire the previous slot. A failed commit must keep both indices unchanged.
static unsigned duo_menu_front[2];
static int platform_menu_present(int hires,int shown,int cursor_only) {
    uint32_t id[2]={0,0};
    int first=hires && shown && cursor_only && modeset_done ? 1 : 0;
    for(int s=first;s<2;s++){
        struct duo_surface *next=&duo_menu[s][duo_menu_front[s]^1u];
        duo_allocate(next,s,1);
        struct buf *b=&next->gl;
        id[s]=b->fb;
        if(hires && s==1) {
            // The lower panel already has the menu's exact dimensions.
            for(int y=0;y<PH;y++)
                memcpy((uint8_t*)b->map+(size_t)y*b->stride,
                       m_px+(size_t)(y+PH)*m_pitch,(size_t)PW*sizeof(*m_px));
            continue;
        }
        struct duo_rect from={0,s*PH,PW,PH};
        if(!hires)screen_rect(s,&from.x,&from.y,&from.w,&from.h);
        int flip=!hires && !vk_direct;
        int w=duo_width(s),h=duo_height(s);
        if(hires && menu_scene.plain) {
            // The page is 4:3 and this panel is not: the paused game stays where it was, and
            // the text of the page goes over it.
            struct duo_rect to=duo_fit(w,h,from.w,from.h,0,0);
            uint32_t *map=(uint32_t*)b->map;
            if(menu_scene.frame) {
                struct duo_rect game,at;
                duo_source_rect(0,s,&game,&at);
                duo_copy(map,b->stride/4,w,h,1,
                         (const uint32_t*)menu_scene.frame+(size_t)(FH-1)*FW,-FW,
                         game,at,1,duo_background(0));
                duo_overlay(map,b->stride/4,w,m_px,m_pitch,menu_scene.plain,PW,from,to);
            } else {
                duo_copy(map,b->stride/4,w,h,1,m_px,m_pitch,from,to,0,0);
                duo_sides(map,b->stride/4,w,h,m_px,m_pitch,from,to);
            }
            continue;
        }
        duo_copy((uint32_t*)b->map,b->stride/4,w,h,!s,
                 flip?m_px+(size_t)(FH-1)*m_pitch:m_px,flip?-m_pitch:m_pitch,
                 from,duo_fit(w,h,from.w,from.h,0,0),0,0);
    }
    int rc=duo_pair(id[0],id[1],0);
    if(rc) {
        say("Duo menu flip failed: %d",rc);
        return rc;
    }
    for(int s=first;s<2;s++)duo_menu_front[s]^=1u;
    return 0;
}
