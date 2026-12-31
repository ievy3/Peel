// SPDX-License-Identifier: GPL-3.0-or-later
// Dim the bottom panel after a while without input. The top picture stays as it is.
// Every change goes to the PEEL_LIGHT_RESTORE journal, so the launcher undoes it after a crash too.
struct idle_dim {
    double since;      // last input
    int seconds;       // 0 = off
    int old,level;     // brightness before and while dimmed, level 0 = not dimmed
    int tried;         // one attempt per idle period
};
static int idle_write(int value) {
    char path[256];
    snprintf(path,sizeof path,PEEL_BL_ROOT "/%s/brightness",light_name[1]);
    FILE *f=fopen(path,"w");
    if(!f) return 0;
    int ok=fprintf(f,"%d\n",value)>0;
    return !fclose(f) && ok;
}
static int idle_note(int original,int last) {
    const char *file=getenv("PEEL_LIGHT_RESTORE");
    FILE *f=file && *file ? fopen(file,"a") : 0;
    if(!f) return 0;
    int ok=fprintf(f,"%s %d %d\n",light_name[1],original,last)>0;
    return !fclose(f) && ok;
}
static void idle_wake(struct idle_dim *d) {
    if(!d->level) return;
    // A system hotkey may have chosen another level meanwhile. Keep that one.
    if(light_get(1,"brightness")==d->level && idle_write(d->old) && light_last[1]==d->old)
        idle_note(light_old[1],d->old);
    d->level=0;
}
static void idle_update(struct idle_dim *d,int active,double t) {
    if(active || !d->since) { idle_wake(d); d->since=t; d->tried=0; return; }
    if(d->seconds<=0 || d->tried || t-d->since<d->seconds) return;
    d->tried=1;
    int v=light_get(1,"brightness"),low=v/4;
    if(low<1) low=1;
    if(v<=low) return;
    // After an adjustment in Peel the launcher must still go back to the level before it.
    if(!idle_note(v==light_last[1]?light_old[1]:v,low) || !idle_write(low)) return;
    d->old=v; d->level=low;
}
