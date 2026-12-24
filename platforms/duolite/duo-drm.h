// SPDX-License-Identifier: GPL-3.0-or-later
#define PEEL_TOP_CONNECTOR "DSI-1"

static int platform_card(void) {
    for(int k=0;k<16;k++) {
        char path[48]; snprintf(path,sizeof path,"/dev/dri/card%d",k);
        int fd=open(path,O_RDWR|O_CLOEXEC);
        if(fd<0)continue;
        drmModeRes *r=drmModeGetResources(fd);
        unsigned found=0;
        for(int i=0;r && i<r->count_connectors;i++) {
            drmModeConnector *c=drmModeGetConnector(fd,r->connectors[i]);
            if(!c)continue;
            if(c->connection==DRM_MODE_CONNECTED && c->count_modes && c->connector_type_id==1){
                if(c->connector_type==DRM_MODE_CONNECTOR_DSI)found|=1;
                if(c->connector_type==DRM_MODE_CONNECTOR_DisplayPort)found|=2;
            }
            drmModeFreeConnector(c);
        }
        if(r)drmModeFreeResources(r);
        if(found==3)return fd;
        close(fd);
    }
    errno=ENODEV;return -1;
}
static int platform_panel(const drmModeConnector *c) {
    return c->connector_type_id==1 && (c->connector_type==DRM_MODE_CONNECTOR_DSI ||
                                       c->connector_type==DRM_MODE_CONNECTOR_DisplayPort);
}
static void platform_dimensions(void) {
    if (strcmp(scr[0].name,"DSI-1") || strcmp(scr[1].name,"DP-1")) die("Duo display order");
    PW = scr[1].mode.hdisplay; PH = scr[1].mode.vdisplay;
    if (PW!=1280 || PH!=960 || scr[0].mode.hdisplay!=1080 || scr[0].mode.vdisplay!=1920)
        die("Unexpected Duo Lite modes, expected 1080x1920 and 1280x960");
}
static void platform_plane(drmModePlaneRes *pr, struct screen *s, int k) {
    uint32_t spare = 0;
    for (uint32_t i = 0; pr && i < pr->count_planes && !s->plane; i++) {
        drmModePlane *p = drmModeGetPlane(drm_fd, pr->planes[i]);
        if (!p) continue;
        if ((!k || p->plane_id != scr[0].plane) && (p->possible_crtcs & s->crtc_mask) &&
            prop_val(p->plane_id, DRM_MODE_OBJECT_PLANE, "type") == DRM_PLANE_TYPE_PRIMARY) {
            if (p->crtc_id == s->crtc) s->plane = p->plane_id;
            else if (!p->crtc_id && !spare) spare = p->plane_id;
        }
        drmModeFreePlane(p);
    }
    if (!s->plane) s->plane = spare;
}
