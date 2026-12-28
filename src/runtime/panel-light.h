// SPDX-License-Identifier: GPL-3.0-or-later
// Same panel order, steps and rounding as BananaOS Settings. Keep the system
// pair untouched. The supervisor can restore changes even after a core crash.
#ifndef PEEL_BL_ROOT
#define PEEL_BL_ROOT "/sys/class/backlight"
#endif
#ifndef PEEL_TOP_LIGHT
#define PEEL_TOP_LIGHT "backlight1"
#define PEEL_BOTTOM_LIGHT "backlight0"
#endif
static const char *light_name[2]={PEEL_TOP_LIGHT,PEEL_BOTTOM_LIGHT};
static int light_old[2],light_last[2];

static int light_get(int panel,const char *field) {
    char path[256];
    snprintf(path,sizeof path,PEEL_BL_ROOT "/%s/%s",light_name[panel],field);
    FILE *f=fopen(path,"r");
    int v=0;
    if(f) { if(fscanf(f,"%d",&v)!=1) v=0; fclose(f); }
    return v;
}

static int light_change(int panel,int step) {
    int max=light_get(panel,"max_brightness"),v=light_get(panel,"brightness");
    if(max<=0 || v<=0 || v>max) return -1;
    if(!step) return (100LL*v+max/2)/max;
    int level=(10LL*v+max/2)/max+step;
    level=level<1?1:level>10?10:level;
    int target=(max*100LL*level+500)/1000;
    if(!target) target=1;
    if(v==target) return level*10;
    const char *file=getenv("PEEL_LIGHT_RESTORE");
    if(!file || !*file) return -1;
    // If a system hotkey changed the level, restore to that newer value.
    int orig=v==light_last[panel]?light_old[panel]:v;
    FILE *journal=fopen(file,"a");
    if(!journal) return -1;
    int ok=fprintf(journal,"%s %d %d\n",light_name[panel],orig,target)>0;
    if(fclose(journal) || !ok) return -1;
    char path[256];
    snprintf(path,sizeof path,PEEL_BL_ROOT "/%s/brightness",light_name[panel]);
    FILE *f=fopen(path,"w");
    if(!f) return -1;
    ok=fprintf(f,"%d\n",target)>0;
    if(fclose(f) || !ok) return -1;
    light_old[panel]=orig; light_last[panel]=target;
    return level*10;
}

static int bright(int dir) {
    if(dir) light_change(1,dir);
    return light_change(0,dir);
}
