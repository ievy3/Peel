// SPDX-License-Identifier: GPL-3.0-or-later
// The RG DS has a second touchscreen over its upper panel. It drives the game only while the
// screens are swapped. Menus always use the lower one. The RG DS Plus has no upper touchscreen,
// so there the lower panel keeps working as a touchpad for the image shown above it.
#pragma once
static int menu_touch_block;
static struct {
    int fd,slot,down,x,y,minx,maxx,miny,maxy,block;
} top_touch={.fd=-1,.maxx=639,.maxy=479};
static int top_touch_active(void) { return screens_swapped && top_touch.fd>=0; }
static int game_touch(void) {
    return top_touch_active() ? top_touch.down && !top_touch.block : t_down && !menu_touch_block;
}
// A finger still down when a menu closes must be lifted before the game sees it.
static void touch_hold(void) {
    menu_touch_block=t_down;
    top_touch.block=top_touch.down;
}
// Built-in panels sit on an I2C bus. A gamepad touchpad on USB or Bluetooth never qualifies.
static int top_touch_open(int fd,const char *path) {
    if(top_touch.fd>=0 || !strstr(path,".i2c/")) return 0;
    struct input_absinfo ax={0},ay={0};
    ioctl(fd,EVIOCGABS(ABS_MT_POSITION_X),&ax); ioctl(fd,EVIOCGABS(ABS_MT_POSITION_Y),&ay);
    if(ax.maximum<=ax.minimum || ay.maximum<=ay.minimum) return 0;
    top_touch.minx=ax.minimum; top_touch.maxx=ax.maximum;
    top_touch.miny=ay.minimum; top_touch.maxy=ay.maximum;
    top_touch.fd=fd;
    return 1;
}
static void top_touch_event(const struct input_event *e) {
    if(e->type!=EV_ABS) return;
    if(e->code==ABS_MT_SLOT) top_touch.slot=e->value;
    else if(top_touch.slot) return;
    else if(e->code==ABS_MT_TRACKING_ID) { top_touch.down=e->value>=0; if(!top_touch.down) top_touch.block=0; }
    else if(e->code==ABS_MT_POSITION_X) top_touch.x=e->value;
    else if(e->code==ABS_MT_POSITION_Y) top_touch.y=e->value;
}
static void top_touch_poll(void) {
    struct input_event ev[32];
    ssize_t n;
    if(top_touch.fd>=0) while((n=read(top_touch.fd,ev,sizeof ev))>0)
        for(unsigned i=0;i<n/sizeof ev[0];i++) top_touch_event(&ev[i]);
}
