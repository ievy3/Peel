// SPDX-License-Identifier: GPL-3.0-or-later
// Loader checks only. No games, device files or graphics context needed.
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <libretro.h>
int main(int argc,char **argv) {
    if(argc!=2)return 2;
    void *core=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!core){fprintf(stderr,"%s\n",dlerror());return 1;}
    const char* required[]={"retro_set_environment","retro_set_audio_sample_batch",
        "retro_set_audio_sample","retro_set_video_refresh","retro_set_input_poll",
        "retro_set_input_state","retro_init","retro_get_system_av_info","retro_load_game",
        "retro_run","retro_unload_game","retro_deinit","retro_serialize_size","peel_state_v1"};
    for(unsigned i=0;i<sizeof required/sizeof *required;i++)
        if(!dlsym(core,required[i])){fprintf(stderr,"Missing %s\n",required[i]);return 1;}
    unsigned (*version)(void)=dlsym(core,"retro_api_version");
    void (*info)(struct retro_system_info*)=dlsym(core,"retro_get_system_info");
    if(!version || version()!=RETRO_API_VERSION || !info)return 1;
    struct retro_system_info r={0};
    info(&r);
    if(!r.library_name || !r.valid_extensions || !strstr(r.valid_extensions,"3dsx"))return 1;
    printf("PASS %s: %s %s, ABI %u, 3dsx and save state entry point\n",
        argv[1],r.library_name,r.library_version,version());
    dlclose(core);
    return 0;
}
