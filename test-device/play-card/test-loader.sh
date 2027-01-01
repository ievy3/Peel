#!/usr/bin/env bash
# Compile the selection block from the game frontend against tiny OpenGL and Vulkan fixtures.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
mkdir "$tmp/front"
. "$here/../sources.sh"
cp "$app_frontend"/*.{c,h} "$tmp/front"
cd "$tmp"
# Startup status is not authoritative before the hardware context has run.
awk '/retro_run_p\(\);/{ran=1} /plugin_rc=plugin_start_status\(\)/{if(!ran)exit 1;seen=1} END{if(!seen)exit 1}' front/peel.c
echo 'unsigned fixed(void) { return 0; } unsigned peel_dynamic_status(void) { return 42; }' | cc -x c - -fPIC -shared -o opengl.so
echo 'unsigned fixed(void) { return 0; }' | cc -x c - -fPIC -shared -o fixed.so
echo 'unsigned fixed(void) { return 1; } unsigned peel_dynamic_status(void) { return 43; }' | cc -x c - -fPIC -shared -o vulkan.so
cat >check.c <<'C'
#include <assert.h>
#include <dlfcn.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#define leave _exit // the frontend writes its log first
// The copied block also starts local wireless, which is not under test here.
static void rooms_startup(void) {}
static void memory_sample(const char *phase) { (void)phase; }
static void say(const char *msg) {}
static const char *envs(const char *key, const char *fallback) {
    const char *value = getenv(key);
    return value && *value ? value : fallback;
}
int main(int argc, char **argv) {
    assert(argc == 4 || argc == 5);
    int restore_mode = argc == 5 ? atoi(argv[4]) : -1;
    int resume_slot = 0;
C
# Keep automatic resume failures distinct from user-selected restores.
awk '/^enum .*EXIT_AUTO_FAILED=/ || /int quick_restore=/ || /const int automatic=/ || /const int restore_error=/' front/peel.c >> check.c
cat >>check.c <<'C'
    unsigned (*scale_status)(void) = NULL;
    struct { int scale_mode; } meter = {atoi(argv[2])};
C
awk '/setenv\("PEEL_DYNAMIC_SCALE",meter.scale_mode/{printing=1} /if \(!core\) die\("dlopen core:/{exit} printing' front/peel.c >> check.c
cat >>check.c <<'C'
    assert(core && meter.scale_mode == atoi(argv[3]));
    assert(!strcmp(getenv("PEEL_DYNAMIC_SCALE"),argv[3]));
    if (meter.scale_mode) assert(scale_status && scale_status() == (!strcmp(argv[1],"./vulkan.so") ? 43 : 42));
    else assert(!scale_status && dlsym(core,"fixed"));
    dlclose(core);
}
C
cc -Wall -Werror check.c -ldl -o check
unset PEEL_AUTO_RESUME PEEL_QUICK_LOAD
for mode in 0 1 2; do
    # Ignore a stale library override from a previous launch script.
    PEEL_DYNAMIC_CORE=./vulkan.so ./check ./opengl.so "$mode" "$mode"
    PEEL_DYNAMIC_CORE=./opengl.so ./check ./vulkan.so "$mode" "$mode"
    ./check ./fixed.so "$mode" 0
    ./check ./opengl.so "$mode" "$mode" "$mode"
    ./check ./vulkan.so "$mode" "$mode" "$mode"
    # An automatic state cannot be redirected into the fixed stream.
    rc=0
    ./check ./fixed.so "$mode" 0 "$mode" || rc=$?
    if (( mode )); then test "$rc" -eq 74; else test "$rc" -eq 0; fi
    rc=0
    PEEL_AUTO_RESUME=load PEEL_QUICK_LOAD=1 ./check ./fixed.so "$mode" 0 "$mode" || rc=$?
    if (( mode )); then test "$rc" -eq 88; else test "$rc" -eq 0; fi
    rc=0
    PEEL_AUTO_RESUME=load PEEL_QUICK_LOAD=rescue ./check ./fixed.so "$mode" 0 "$mode" || rc=$?
    if (( mode )); then test "$rc" -eq 74; else test "$rc" -eq 0; fi
done
echo 'PASS OpenGL and Vulkan fixed, bottom, dual and legacy fixed-only fallback'

# Keep a small sample of the high-volume notices. Do not suppress
# different arguments, errors, other warnings, or verbose sessions.
cat >log.c <<'C'
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
enum retro_log_level { RETRO_LOG_DEBUG, RETRO_LOG_INFO, RETRO_LOG_WARN, RETRO_LOG_ERROR };
static FILE *logf_;
static int log_min=RETRO_LOG_WARN;
C
sed -n '/^static unsigned long apt_notices/,/^static void core_log(/p' front/peel.c >> log.c
sed -n '/^static void core_log(/,/^}/p' front/peel.c | tail -n +2 >> log.c
cat >>log.c <<'C'
#define SRV(id,flags) "[   1.234567] Service.SRV <Warning> core/hle/service/sm/srv.cpp:PublishToSubscriber:255: (STUBBED) called, notification_id=" id ", flags=" flags "\n"
#define APT "[   1.234567] Service.APT <Warning> core/hle/service/apt/apt.cpp:AppletUtility:99: (STUBBED) called command=0X000000"
#define NOTICE(a,b) APT a ", input_size=0X0000000" b ", output_size=0X00000001\n"
int main(void) {
    logf_=tmpfile();
    assert(logf_);
    for (int i=0; i<20; ++i) {
        core_log(RETRO_LOG_WARN,SRV("0x216","0"));
        core_log(RETRO_LOG_WARN,NOTICE("04","1"));
        core_log(RETRO_LOG_WARN,NOTICE("07","4"));
    }
    assert(apt_notices[0]==20 && apt_notices[1]==20);
    core_log(RETRO_LOG_WARN,NOTICE("04","2"));
    core_log(RETRO_LOG_WARN,"other %d\n",42);
    core_log(RETRO_LOG_ERROR,NOTICE("04","1"));
    core_log(RETRO_LOG_WARN,SRV("0x215","0"));
    core_log(RETRO_LOG_WARN,SRV("0x216","1"));
    core_log(RETRO_LOG_ERROR,SRV("0x216","0"));
    core_log(RETRO_LOG_ERROR,"[   1.234567] Test <Error> progress 100% done\n");
    log_min=RETRO_LOG_DEBUG;
    core_log(RETRO_LOG_WARN,SRV("0x216","0"));
    assert(srv_notices==20);
    core_log(RETRO_LOG_WARN,NOTICE("07","4"));
    rewind(logf_);
    int lines=0;
    char buf[512];
    int literal=0,formatted=0;
    while (fgets(buf,sizeof buf,logf_)) {
        ++lines;
        if (strstr(buf,"100% done")) ++literal;
        if (strstr(buf,"other 42")) ++formatted;
    }
    assert(lines==21 && literal==1 && formatted==1);
    fclose(logf_);
}
C
cc -Wall -Werror log.c -o log
./log
echo 'PASS repeated notice counts, distinct messages and verbose logging'

# Exercise the actual wait gate and budget without a display or a real clock.
cat >pace.c <<'C'
#include <assert.h>
static double limit, elapsed;
static int vk_direct,top_fg;
static double now(void) { return elapsed; }
static void wait_taken(double seconds) { limit = seconds; }
static void ff_wait(double until) { limit = -2; }
static double budget(int mode, double dt, double lag_after_run, double composition,
                     int ff_active, int clock_pacing, int full_wait, int nodrop) {
    struct { int scale_mode; } meter = {mode};
    const double period = 1.0 / 64, t_prev = 0, d = lag_after_run * period;
    dt *= period;
    double debt = d + period - dt;
    elapsed = dt + composition * period;
    int waited = 0;
    limit = -1;
C
sed -n '/if (!ff_active && clock_pacing) ff_wait/,/^            }$/p' front/peel.c >> pace.c
cat >>pace.c <<'C'
    return waited ? limit / period : limit;
}
C
sed -n '/^static double audio_drift(/,/^}/p' front/peel.c >> pace.c
sed -n '/^static double poll_phase(/,/^}/p; /^static double repeat_slack(/,/^}/p' front/peel.c >> pace.c
cat >>pace.c <<'C'
int main(void) {
    assert(repeat_slack(16,15,12)==2);
    assert(repeat_slack(16,12,1)==0); // no spare time
    assert(repeat_slack(16,17,4)==0); // already passed
    assert(repeat_slack(16,2,20)==0); // too early to wait
    vk_direct=1;
    assert(budget(2,0.75,0,0,0,0,0,0)==0.5);
    vk_direct=0;
    double phase=poll_phase(1,0.1,0.25,0.25);
    assert(phase>0.669 && phase<0.671);
    assert(poll_phase(1,0.1,0.01,0.05)==0.72);
    assert(poll_phase(1,0.1,0.54,0.10)==0.42);
    double drift=0;
    for (int i=0;i<200;i++) {
        drift=audio_drift(drift, i%2?3360:4320,3840,2496,480);
        assert(drift<0.022 && drift>-0.022);
    }
    assert(audio_drift(drift,0,3840,2496,1)==-1);
    assert(audio_drift(drift,8000,3840,2496,1)==1);
    assert(audio_drift(drift,0,0,0,480)==0);
    assert(audio_drift(drift,5376,3840,2496,480)>0.59);
    assert(audio_drift(drift,4000,3840,2496,0)==drift);
    // No abrupt pitch step across the backlog threshold. A backlog
    // drains faster without changing the rate limit or the steady target.
    for (int mode=0;mode<3;mode++) {
        int target=(int[]){80,64,48}[mode]*48;
        int low=(int[]){52,42,32}[mode]*48;
        int high=target+(target-low);
        double last=0;
        for(int fill=target;fill<=target*3;fill++){
            double next=audio_drift(0,fill,target,low,480);
            assert(next>=last && next<=1 && next-last<.005);
            last=next;
        }
        double rate=0,fill=high;
        for (int i=0;i<3000;i++){
            rate=audio_drift(rate,(long)fill,target,low,480);
            fill+=480/(1+.01*rate)-480;
        }
        assert(fill>=target-2 && fill<target+48);
    }
    assert(poll_phase(1,0.45,0.25,0.25)==0);
    assert(poll_phase(1,0.1,0.55,0.25)==0);
    assert(poll_phase(1,0.1,0.25,0.55)==0);
    assert(budget(0,1,0,0,0,0,0,0)==0.5);
    assert(budget(0,0.25,-0.25,0.125,0,0,0,0)==0.925);
    top_fg=1;
    assert(budget(0,0.25,-0.25,0.125,0,0,0,0)==0.625);
    top_fg=0;
    assert(budget(0,0.25,0.125,0,0,0,0,0)==0.375);
    assert(budget(1,1,0,0,0,0,0,0)==1);
    assert(budget(2,0.5,0.5,0.125,0,0,0,0)==0.375);
    assert(budget(2,1.25,0.25,0,0,0,0,0)==0.25);
    assert(budget(2,1,0.75,0,0,0,0,0)==-1);
    assert(budget(2,1,0,0,1,0,0,0)==-1);
    assert(budget(2,1,0,0,0,1,0,0)==-2);
    assert(budget(2,1,0,0,0,0,1,0)==64);
    assert(budget(2,1,0.75,0,0,0,0,1)==64);
}
C
cc -Wall -Werror -include "$here/../include/peel_paths.h" pace.c -o pace
./pace
echo 'PASS input polling phase, presentation wait budgets, late frames, fast-forward and overrides'

# Replace only hardware and time. Run the real publication path with a
# pending flip completing, timing out or never being eligible for a wait.
cat >ready.c <<'C'
#include <assert.h>
#include <stdint.h>
#include <time.h>
#include <errno.h>
#include <pthread.h>
#include <sys/eventfd.h>
#include <unistd.h>
enum { NBUF=4 };
static int vk_spare=-1, cur=3, b_front=0, b_queued=1, b_ready=2, wake_fd;
static long dropped, ready_frame;
static double period=.016, ready_t0, ready_pub;
static int gpu_behind, ff_active;
static pthread_mutex_t mx=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv=PTHREAD_COND_INITIALIZER;
static int waits,timeout;
static double now(void) { return 1.0; }
static int flip(pthread_cond_t *c,pthread_mutex_t *m,const struct timespec *ts) {
    assert(c==&cv && m==&mx && ts->tv_nsec>=0 && ts->tv_nsec<1000000000);
    ++waits;
    if (timeout) return ETIMEDOUT;
    b_front=b_queued;
    b_queued=b_ready;
    b_ready=-1;
    return 0;
}
#define pthread_cond_timedwait flip
C
sed -n '/^static void wait_taken_locked(/,/^static void publish(/p' front/peel.c >> ready.c
sed -n '/^static void publish(/,/^}/p' front/peel.c | tail -n +2 >> ready.c
cat >>ready.c <<'C'
int main(void) {
    wake_fd=eventfd(0,EFD_NONBLOCK);
    assert(wake_fd>=0);
    assert(ready_budget(1,-1)==0 && ready_budget(1,0)==0);
    assert(ready_budget(1,.2)==.2 && ready_budget(1,.8)==.45);
    pub_frame=17;
    publish(.9,1.01);
    assert(waits==1 && !dropped && ready_taken==1 && ready_attempts==1);
    assert(b_ready==3 && b_queued==2 && b_front==1 && cur==0 && ready_frame==17 && ready_t0==.9);
    timeout=1;
    publish(.95,1.002);
    assert(waits==2 && dropped==1 && ready_taken==1 && ready_attempts==2);
    publish(.98,0);
    publish(.99,.999);
    assert(waits==2 && dropped==3);
    b_ready=-1;
    publish(1,1.002);
    assert(waits==2 && dropped==3);
    wait_taken(.01);
    assert(waits==3 && b_ready>=0);
    // A GPU that is behind: the waiting image is shown before the next one takes its place.
    timeout=0; gpu_behind=1;
    publish(1.02,0);
    assert(waits==4 && dropped==3 && b_ready>=0 && ready_pub==1);
    ff_active=1;
    publish(1.03,0);
    assert(waits==4 && dropped==4);
    ff_active=0; timeout=1;
    publish(1.04,0);
    assert(waits==5 && dropped==5);
    close(wake_fd);
}
C
cc -Wall -Werror ready.c -pthread -o ready
./ready
echo 'PASS pending flip, deadline, overwrite, timeout and buffer ownership'

# Exercise both ALSA attempts, accounting for exactly what the device took.
cat >audio.c <<'C'
#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <string.h>
typedef long snd_pcm_sframes_t;
enum { AH=2048 };
static int16_t a_hist[2*AH];
static int a_hn,a_fill,a_since,a_drop,pcm;
static int calls,waits,frames,second,restarts;
static double now(void) { return 2.0; }
static long snd_pcm_writei(int p,const int16_t *s,int n) {
    assert(!p && n==232 && s[0]==123);
    return (++calls%2) ? -EAGAIN : second;
}
static int snd_pcm_wait(int p,int ms) { ++waits; assert(!p && ms>=1 && ms<=5); return 0; }
static void audio_restart(int e) { assert(e==-EPIPE); ++restarts; }
static void rec_audio(const int16_t *s,int n) { assert(s[0]==123); frames+=n; }
C
sed -n '/^static double audio_deadline;/,/^static void a_write(/p' front/peel.c >> audio.c
sed -n '/^static void a_write(/,/^}/p' front/peel.c | tail -n +2 >> audio.c
cat >>audio.c <<'C'
int main(void) {
    const int16_t data[464]={123};
    assert(retry_ms(.1,1,240,-EAGAIN)==5 && retry_ms(.001,1,240,-EAGAIN)==0);
    assert(!retry_ms(.1,0,240,-EAGAIN) && !retry_ms(.1,1,241,-EAGAIN));
    assert(!retry_ms(.1,1,240,-EPIPE) && !retry_ms(.1,1,240,0));
    audio_deadline=2.01; second=232; a_write(data,232,1);
    assert(frames==232 && !a_drop && !audio_deadline && waits==1 && audio_recovered==232);
    a_write(data,232,1);
    assert(a_drop==232 && waits==1 && calls==3);
    calls=0; audio_deadline=2.005; second=100; a_write(data,232,1);
    assert(a_drop==364 && a_fill==332 && a_hn==332 && a_since==332 && audio_recovered==332);
    audio_deadline=2.005; second=-EAGAIN; a_write(data,232,1);
    assert(a_drop==596 && frames==332 && waits==3);
    audio_deadline=2.005; second=-EPIPE; a_write(data,232,1);
    assert(restarts==1 && waits==4 && audio_retries==4 && a_drop==828);
}
C
cc -Wall -Werror audio.c -o audio
./audio
echo 'PASS ALSA retry budget, partial write, repeated EAGAIN, underrun and sample totals'

cat >recovery.c <<'C'
#include <stddef.h>
#include <assert.h>
static long a_target, a_low;
static unsigned long a_buf=8160;
static double a_in_rate=32728, a_drift;
static int ff_active;
static long video_start_samples, primed;
static void audio_prime(int err,long fill) { primed=fill; }
C
sed -n '/^static long audio_entry_low(/,/^}/p' front/peel.c >> recovery.c
sed -n '/^static int a_short, a_strikes;/,/^static void audio_advance(/p' front/peel.c >> recovery.c
sed -n '/^static void audio_advance(/,/^}/p' front/peel.c | tail -n +2 >> recovery.c
cat >>recovery.c <<'C'
int main(void) {
    audio_window(80);
    audio_restart(-1);
    assert(primed==a_low);
    video_start_samples=32728;
    audio_restart(-1);
    assert(primed==(long)a_buf/2);
    video_start_samples/=2;
    audio_restart(-1);
    assert(primed==a_low+((long)a_buf/2-a_low)/2);
    ff_active=1;
    audio_restart(-1);
    assert(primed==a_low);
    ff_active=0;
    video_start_samples=0;
    for(int i=0;i<4;i++) audio_restart(-1);
    assert(!a_quiet && !a_strikes && a_target==80*48);
    a_short=1;
    audio_window(48);
    audio_restart(-1);
    audio_advance(3*32728);
    audio_restart(-1); audio_restart(-1);
    assert(a_target==48*48);
    audio_restart(-1);
    assert(a_target==80*48 && a_quiet);
    ff_active=1;
    audio_advance(20*32728);
    ff_active=0;
    audio_advance(10*32728-1);
    assert(a_target==80*48);
    a_drift=.25;
    audio_advance(1);
    assert(a_target==64*48 && a_drift==0);
    audio_restart(-1);
    assert(a_target==80*48);
    audio_advance(10*32728);
    assert(a_target==64*48);
    audio_advance(3*32728);
    assert(a_target==48*48 && !a_quiet);
}
C
cc -Wall -Werror recovery.c -o recovery
./recovery
echo 'PASS low-latency recovery, fast-forward exclusion and renewed underrun'

cat >scanout.c <<'C'
#include <assert.h>
#include <errno.h>
#include <poll.h>
#include <string.h>
#include <unistd.h>
typedef void drmModeAtomicReq;
static int vk_direct=1, nearest[2];
static struct { int panel[2][8]; int active; } pixels[1];
static void panel_box(int s,int *box){ for(int i=0;i<8;++i)box[i]=8*s+i; }
static void nearest_rects(void *r,int b,int s){nearest[s]=1;}
static void game_rects(void *r,int s,int rows){nearest[s]=0;}
C
sed -n '/^static void scanout_rects(/,/^}/p; /^static int fence_ready(/,/^}/p' "$here/../../platforms/rgds/rgds-present.h" >> scanout.c
cat >>scanout.c <<'C'
int main(void) {
    int p[2];
    assert(pipe(p)==0);
    assert(fence_ready(p[0])==-EBUSY);
    assert(write(p[1],"x",1)==1 && fence_ready(p[0])==0);
    close(p[1]);
    assert(fence_ready(p[0])==-EIO);
    close(p[0]);
    assert(fence_ready(p[0])==-EIO);
    pixels[0].active=1;
    for(int s=0;s<2;++s) {
        panel_box(s,pixels[0].panel[s]);
        scanout_rects(NULL,0,s,0);
        assert(nearest[s]);
    }
    pixels[0].panel[0][0]+=40;
    for(int s=0;s<2;++s)scanout_rects(NULL,0,s,0);
    assert(!nearest[0] && nearest[1]);
    pixels[0].active=0;
    scanout_rects(NULL,0,1,0);
    assert(!nearest[1]);
}
C
cc -Wall -Werror scanout.c -o scanout
./scanout
echo 'PASS scanout readiness and independent panel layouts on resume'

cat >sleep.c <<'C'
#include <assert.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <time.h>
static volatile sig_atomic_t quit_req, shot_req;
C
sed -n '/^static volatile sig_atomic_t continued_at, term_received;/,/^static int sleep_poweroff(/p' front/peel.c >> sleep.c
sed -n '/^static int sleep_poweroff(/,/^}/p' front/peel.c | tail -n +2 >> sleep.c
cat >>sleep.c <<'C'
static void marker(const char *value) {
    FILE *f=fopen("away","w");
    assert(f && fputs(value,f)>=0 && fclose(f)==0);
}
int main(void) {
    marker("0.0 1.0\n");
    on_sig(SIGTERM);
    assert(quit_req && !sleep_poweroff("away"));
    term_received=quit_req=0;
    on_sig(SIGCONT);
    assert(!quit_req && !sleep_poweroff("away"));
    on_sig(SIGUSR1);
    assert(!sleep_poweroff("away"));
    on_sig(SIGTERM);
    on_sig(SIGTERM);
    assert(sleep_poweroff("away"));
    assert(!sleep_poweroff("missing"));
    marker("1.0 0.0\n");
    assert(!sleep_poweroff("away"));
    marker("0.0 1.0 extra");
    assert(!sleep_poweroff("away"));
    marker("0.0 1.0\n");
    continued_at-=4;
    assert(!sleep_poweroff("away"));
    // The signal pair was timely but the frame was blocked on storage.
    term_received-=4;
    assert(sleep_poweroff("away"));
    on_sig(SIGTERM);
    assert(sleep_poweroff("away"));
    term_received=continued_at+3;
    assert(!sleep_poweroff("away"));
    term_received=continued_at-1;
    assert(!sleep_poweroff("away"));
}
C
cc -Wall -Werror sleep.c -o sleep-test
./sleep-test
echo 'PASS sleep shutdown, wake, stale marker, duplicate signals and unrelated exits'

# Run the same read-ahead selection on a sparse mock core without doing I/O hints.
cat >hint.c <<'C'
#include <assert.h>
#include <elf.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static double now(void) { return 0; }
static size_t hinted;
static int hint(int fd,off_t off,off_t bytes,int advice) {
    assert(fd>=0 && advice==POSIX_FADV_WILLNEED);
    assert(off==(off_t)(4096+hinted) && bytes>0 && bytes<=256*1024);
    hinted+=bytes;
    return 0;
}
#define posix_fadvise hint
C
sed -n '/^enum { CORE_HINT_BYTES=/,/^}/p' front/peel.c >> hint.c
cat >>hint.c <<'C'
int main(void) {
    Elf64_Ehdr h={.e_machine=EM_AARCH64,.e_shoff=sizeof h,.e_shnum=5,.e_shentsize=sizeof(Elf64_Shdr)};
    memcpy(h.e_ident,ELFMAG,SELFMAG);
    h.e_ident[EI_CLASS]=ELFCLASS64;
    Elf64_Shdr s[]={
        {.sh_offset=1024,.sh_type=SHT_PROGBITS,.sh_size=64},
        {.sh_offset=UINT64_MAX,.sh_type=SHT_PROGBITS,.sh_flags=SHF_ALLOC,.sh_size=64},
        {.sh_offset=2048,.sh_type=SHT_PROGBITS,.sh_flags=SHF_ALLOC|SHF_WRITE,.sh_size=128},
        {.sh_offset=4096,.sh_type=SHT_PROGBITS,.sh_flags=SHF_ALLOC|SHF_EXECINSTR,.sh_size=512},
        {.sh_offset=4608,.sh_type=SHT_PROGBITS,.sh_flags=SHF_ALLOC,.sh_size=CORE_HINT_BYTES-511}
    };
    int fd=open("mock.so",O_RDWR|O_CREAT|O_TRUNC,0600);
    assert(fd>=0 && write(fd,&h,sizeof h)==sizeof h && write(fd,s,sizeof s)==sizeof s);
    prefetch_core("mock.so");
    assert(hinted==0);
    assert(!ftruncate(fd,4096+CORE_HINT_BYTES+1));
    prefetch_core("mock.so");
    assert(hinted==CORE_HINT_BYTES);
    close(fd);
}
C
cc -Wall -Werror hint.c -o hint
./hint
echo 'PASS code and constants, truncated core, invalid range and read-ahead budget'
