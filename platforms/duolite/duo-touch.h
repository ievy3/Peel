// SPDX-License-Identifier: GPL-3.0-or-later
static int touch_frame(double *fx, double *fy) {
    struct duo_rect from,to;
    duo_source_rect(1,1^screens_swapped,&from,&to);
    int sx=from.x,sy=from.y,sw=from.w,sh=from.h,dx=to.x,dy=to.y,dw=to.w,dh=to.h;
    double px=(double)(t_x-t_minx)/(t_maxx-t_minx)*(duo_width(1^screens_swapped)-1);
    double py=(double)(t_y-t_miny)/(t_maxy-t_miny)*(duo_height(1^screens_swapped)-1);
    if(top_touch_active()){
        px=(double)(top_touch.maxy-top_touch.y)/(top_touch.maxy-top_touch.miny)*(duo_width(0)-1);
        py=(double)(top_touch.x-top_touch.minx)/(top_touch.maxx-top_touch.minx)*(duo_height(0)-1);
    }
    *fx = sx + (px - dx) / dw * sw; *fy = sy + (py - dy) / dh * sh;
    *fx = *fx < sx ? sx : *fx > sx + sw - 1 ? sx + sw - 1 : *fx; *fy = *fy < sy ? sy : *fy > sy + sh - 1 ? sy + sh - 1 : *fy;
    return 1;
}
