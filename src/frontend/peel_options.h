// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
static int (*mod_select)(int, char*, size_t, uint64_t*);
static uint64_t mod_id;
static int mod_count = -1, option_error;
static char mod_name[100], mod_info[280], mod_launched[100];
static const char *const gl_names[] = {"PEEL_GL_REACHABLE_VS", "PEEL_GL_VERTEX_W",
    "PEEL_BOTTOM_SCALE", "PEEL_GL_BOTTOM_REUSE", "PEEL_GL_METRICS", "AZAHAR_GL_HALF_SCALE_TARGETS"};
// Preserve v1 IDs 0..4 on disk. Insert 0.75x before 1x only in menu order.
static const char *const scales[] = {"0", "1", "1.25", "1.5", "2", "0.75"};
static const int scale_order[] = {0, 5, 1, 2, 3, 4};
enum { SCALE_COUNT = sizeof scales / sizeof scales[0] };
_Static_assert(sizeof scale_order / sizeof scale_order[0] == SCALE_COUNT, "Scale order");
enum { GFX_HALF=5, GFX_GPU, GFX_MODS, GFX_BACK, GFX_ROWS };
_Static_assert(sizeof gl_names / sizeof gl_names[0] == GFX_GPU, "Graphics options");
static int picks[GFX_GPU] = {1,1,0,1,0,0};
static char settings_file[384];
static int gfx_unreadable; // The file exists but could not be read. Leave it alone.

static void gl_options_load(const char *dir) {
    snprintf(settings_file, sizeof settings_file, "%s/peel-gles.cfg", dir);
    picks[GFX_HALF]=0; // The sixth field is optional in v1 files.
    FILE *f = fopen(settings_file, "r");
    gfx_unreadable = !f && errno != ENOENT && errno != ENOTDIR;
    if (f) {
        int tmp[GFX_GPU];
        int n=fscanf(f, "v1 %1d %1d %1d %1d %1d %1d", tmp,tmp+1,tmp+2,tmp+3,tmp+4,tmp+5);
        if (n >= 5) {
            for (int i=0; i<n; ++i)
                if (tmp[i] >= 0 && tmp[i] <= (i==2 ? SCALE_COUNT-1 : 1)) picks[i]=tmp[i];
        }
        if (ferror(f)) gfx_unreadable = 1;
        fclose(f);
    }
    for (int i=0; i<GFX_GPU; ++i) {
        const char *s = getenv(gl_names[i]);
        // Do not copy a per-game choice into the shared picks when saving other rows.
        int local=i==GFX_HALF ? card_half_override(getenv("PEEL_GAME_SETTINGS")) : -1;
        if (i==GFX_HALF && local<0 && card_half_default()) local=1;
        if (!s && local>=0) setenv(gl_names[i],local?"1":"0",0);
        else if (!s) setenv(gl_names[i], i==2 ? scales[picks[i]] : picks[i] ? "1" : "0", 0);
        else if (i==2) {
            for (int j=0; j<SCALE_COUNT; ++j) if (!strcmp(s, scales[j])) picks[i]=j;
        } else picks[i]=!strcmp(s,"1");
    }
}
static int gl_adjust(int i, int delta) {
    if (i==GFX_MODS) {
        if (!mod_select) return -1;
        mod_count=mod_select(delta,mod_name,sizeof mod_name,&mod_id);
        // Reading the choice comes before any change to it.
        if(mod_count>=0 && !delta && !mod_launched[0])snprintf(mod_launched,sizeof mod_launched,"%s",mod_name);
        return mod_count<0 ? -1 : 0;
    }
    if (i<0 || i>=GFX_GPU || gfx_unreadable) return -1;
    char tmp[400];
    snprintf(tmp,sizeof tmp,"%s.XXXXXX",settings_file);
    int fd=mkstemp(tmp);
    if (fd<0) return -1;
    int before=picks[i];
    if (i==2) {
        int pos=0;
        while (pos<SCALE_COUNT && scale_order[pos]!=before) ++pos;
        picks[i]=scale_order[(pos+SCALE_COUNT+delta)%SCALE_COUNT];
    } else {
        picks[i]=(before+2+delta)%2;
    }
    int ok=dprintf(fd,"v1 %d %d %d %d %d %d\n",picks[0],picks[1],picks[2],picks[3],picks[4],picks[5])>0;
    if (close(fd) || !ok || rename(tmp,settings_file)) {
        unlink(tmp);
        picks[i]=before;
        return -1;
    }
    return 0;
}
static void gl_options_view(struct pm_view *v, int lang, int hires) {
    const struct card_text back={
        pm_pick(lang,"Back","돌아가기","返回","返回"),
        pm_pick(lang,"Return to the pause menu. Changes apply on relaunch.",
            "일시정지 메뉴로 돌아갑니다. 변경한 설정은 게임을 다시 실행하면 적용됩니다.",
            "返回暂停菜单。重新启动游戏后生效。","返回暫停選單。重新啟動遊戲後生效。")};
    const char *error=pm_pick(lang,"Save failed. Check storage.","저장 실패. 저장 공간을 확인하세요.","保存失败","儲存失敗");
    const char *off=pm_pick(lang,"Off","끔","关","關");
    const char *def=pm_pick(lang,"Default","기본","默认","預設");
    v->n=GFX_ROWS;
    v->options=1;
    v->keys=pm_pick(lang,"X / B  Back    ·    Changes apply on relaunch","X / B 돌아가기    ·    게임 재실행 시 적용","X / B 返回    ·    重启后应用","X / B 返回    ·    重啟後套用");
    for (int i=0;i<GFX_ROWS;++i) {
        struct card_text text=i==GFX_BACK ? back : card_graphics_text(i,lang);
        v->label[i]=text.label;
        v->help[i]=option_error ? error : text.help;
        v->stepper[i]=i<GFX_BACK;
        v->value[i][0]=0;
        if (i<GFX_GPU) snprintf(v->value[i],48,"%s",picks[i]?pm_pick(lang,"On","켬","开","開"):off);
    }
    int inherited, gpu=card_gpu_mode(&inherited);
    v->stepper[GFX_GPU]=v->profile;
    snprintf(v->value[GFX_GPU],48,"%s%s",inherited==2?pm_pick(lang,"Default · ","기본 · ","默认 · ","預設 · "):
             inherited?pm_pick(lang,"Global · ","전체 · ","全局 · ","全域 · "):"",
             gpu?pm_pick(lang,"On","켬","开","開"):off);
    if (v->profile) {
        int mode=card_half_override(NULL);
        int tuned=mode<0 && card_half_default();
        const char* state=(tuned || (mode<0?picks[GFX_HALF]:mode))?pm_pick(lang,"On","켬","开","開"):off;
        snprintf(v->value[GFX_HALF],48,"%s%s",tuned?pm_pick(lang,"Default · ","기본 · ","默认 · ","預設 · "):mode<0?pm_pick(lang,"Global · ","전체 · ","全局 · ","全域 · "):"",state);
    }
    if (picks[2]) snprintf(v->value[2],48,"%s×",scales[picks[2]]);
    else snprintf(v->value[2],48,"%s",def);
    const char *legacy=pm_pick(lang,"Legacy","기존 모드","旧版模组","舊版模組");
    const char *name=mod_count<0 ? "-" : !strcmp(mod_name,".default") ? legacy :
                     !strcmp(mod_name,".off") ? off : mod_name;
    char short_name[104];
    snprintf(short_name,sizeof short_name,"%s",name);
    if (hires) pm_fit(short_name,17,0,120);
    size_t len=strlen(short_name);
    if (len>44) {
        len=44;
        while (len && ((unsigned char)short_name[len]&0xc0)==0x80) --len;
        strcpy(short_name+len,"…");
    }
    snprintf(v->value[GFX_MODS],48,"%.47s",short_name);
    if (!option_error && mod_count>=0) {
        // Leave two lines for help even when a profile name is long.
        char title[128];
        snprintf(title,sizeof title,"%016llX  ·  %s",(unsigned long long)mod_id,name);
        if (hires) pm_fit(title,18,0,544);
        snprintf(mod_info,sizeof mod_info,"%s\n%s",title,v->help[GFX_MODS]);
        v->help[GFX_MODS]=mod_info;
    }
}
