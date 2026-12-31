// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <new>
#include <system_error>
#include <chrono>
#include <thread>
#include <vector>
#include <alsa/asoundlib.h>
#include <sys/stat.h>

namespace peel {
enum class Cue { Silent, Move, Select, Back, Saved, Unavailable };
using Samples = std::vector<int16_t>;

// Original 48 kHz tones. Each note has a soft attack and a short, damped overtone.
// Both menus share the same level. A short upper partial keeps navigation
// audible on the handheld's tuned speaker EQ without raising game volume.
inline Samples synth(Cue cue) {
    Samples out;
    auto note=[&](int start,int duration,double hz,double gain) {
        out.resize(std::max(out.size(),size_t((start+duration)*48)));
        for (int i=0;i<duration*48;++i) {
            double t=i/48000., u=double(i)/(duration*48-1);
            double a=std::min(1.,t/.003), phase=6.283185307179586*hz*t;
            double env=a*a*(3-2*a)*(1-u)*(1-u)*std::exp(-1.25*u);
            double sample=std::sin(phase)+.32*std::exp(-4*u)*std::sin(2.01*phase);
            auto& dst=out[start*48+i];
            dst=int16_t(std::clamp<long>(dst+std::lround(gain*env*sample),-32767,32767));
        }
    };
    switch (cue) {
        case Cue::Move: note(0,60,1174.66,11100); break;
        case Cue::Select: note(0,86,783.99,20400); note(46,109,1318.51,18500); break;
        case Cue::Back: note(0,72,1318.51,18900); note(39,96,739.99,18500); break;
        case Cue::Saved: note(0,54,880.00,17700); note(33,75,1396.91,17000); break;
        case Cue::Unavailable: note(0,69,493.88,10500); note(41,71,415.30,10100); break;
        default: break;
    }
    return out;
}

// Offsets are committed only for frames ALSA actually accepted. A newly
// selected tone overlaps the previous tail for 3 ms, including across writes.
class CuePlayer {
    const Samples *current=nullptr;
    size_t pos=0,lead=0,recovery=0;
    static constexpr size_t fade=144;
    int16_t tail[fade]={};
    bool fading=false;
    int gain=100;
    static int scale(int sample,int percent) {return sample*percent/100;}
public:
    void start(const Samples& tone,int percent=100) {
        // A third cue may arrive before the previous crossfade finishes.
        // Capture the actual next mixed samples, not just the latest raw tone.
        if(current && !lead && !finished()) {
            int16_t next[fade*2];
            render(next,fade);
            for(size_t j=0;j<fade;++j)tail[j]=next[2*j];
            fading=true;
        }else fading=false;
        gain=std::clamp(percent,0,100);
        current=&tone;
        pos=recovery=0;
    }
    void prime() {
        // An underrun may have interrupted a loud sample. Returning from
        // silence at that amplitude creates a step even without clipping.
        recovery=current && pos && !finished()?fade:0;
        lead=480;fading=false;
    }
    bool finished() const {return !current || (pos>=current->size() && !lead);}
    void render(int16_t* dst,size_t frames) const {
        for(size_t i=0;i<frames;++i) {
            int sample=0;
            if(i>=lead && current) {
                size_t j=pos+i-lead;
                if(j<current->size())sample=scale((*current)[j],gain);
                if(fading && j<fade) {
                    int a=int(j);
                    sample=(sample*a+int(tail[j])*(int(fade)-a))/int(fade);
                }
                if(i-lead<recovery)
                    sample=sample*int(fade-recovery+i-lead)/int(fade);
            }
            dst[i*2]=dst[i*2+1]=int16_t(sample);
        }
    }
    void advance(size_t n) {
        size_t silence=std::min(lead,n);
        lead-=silence;
        recovery-=std::min(recovery,n-silence);
        if(current)pos=std::min(current->size(),pos+n-silence);
    }
    using Tail=std::array<int16_t,fade*2>;
    bool stopTail(Tail& dst) const {
        if(finished() || lead || (!pos && !fading) || (!gain && !fading))return false;
        render(dst.data(),fade);
        for(size_t i=0;i<fade;++i) {
            int value=dst[2*i]*int(fade-1-i)/int(fade-1);
            dst[2*i]=dst[2*i+1]=int16_t(value);
        }
        return true;
    }
};

class MenuAudio {
    snd_pcm_t* const borrowed;
    std::mutex mutex;
    std::condition_variable wake;
    Cue pending=Cue::Silent;
    int pendingVolume=75;
    bool done=false;
    std::thread worker;

    static long long route() {
        struct stat s{};
        if (stat("/run/banana/asound.conf",&s)) return 0;
        return s.st_mtim.tv_sec*1000000000LL+s.st_mtim.tv_nsec+static_cast<long long>(s.st_ino);
    }
    // The pause menu returns a nonblocking PCM handle to the game. Finish
    // only an audible tail, with a hard limit even if the output stalls.
    static void finishPause(snd_pcm_t* pcm,const CuePlayer& player) {
        CuePlayer::Tail tail;
        if(!player.stopTail(tail))return;
        using namespace std::chrono;
        const auto deadline=steady_clock::now()+milliseconds(38);
        size_t sent=0;
        while(sent<tail.size()/2 && steady_clock::now()<deadline) {
            auto n=snd_pcm_writei(pcm,tail.data()+2*sent,tail.size()/2-sent);
            if(n>0)sent+=size_t(n);
            else if(n==-EAGAIN || !n)std::this_thread::sleep_for(milliseconds(1));
            else if(n!=-EINTR)return;
        }
        snd_pcm_sframes_t queued=0;
        if(snd_pcm_delay(pcm,&queued)>=0 && queued>0) {
            auto wait=microseconds((std::min<snd_pcm_sframes_t>(queued,1824)*1000+47)/48);
            std::this_thread::sleep_until(std::min(deadline,steady_clock::now()+wait));
        }
    }
    void run() {
        std::array<Samples,6> tones{{{},synth(Cue::Move),synth(Cue::Select),synth(Cue::Back),
                                      synth(Cue::Saved),synth(Cue::Unavailable)}};
        snd_pcm_t* pcm=borrowed;
        snd_pcm_uframes_t capacity=0,period=0;
        CuePlayer player;
        // A paused game lends its existing handle until card_close() joins us.
        if(borrowed) {
            if(snd_pcm_get_params(pcm,&capacity,&period)<0 || !capacity || snd_pcm_prepare(pcm)<0)return;
            player.prime();
        }
        auto closeStream=[&] {
            if(pcm && !borrowed) {snd_pcm_drop(pcm);snd_pcm_close(pcm);}
            pcm=nullptr;
            player=CuePlayer{};
        };
        auto currentRoute=route();
        auto last=std::chrono::steady_clock::now();
        for(;;) {
            Cue cue;
            int volume;
            bool finish;
            {
                std::unique_lock<std::mutex> lock(mutex);
                if(!pcm)wake.wait(lock,[&]{return done || pending!=Cue::Silent;});
                cue=pending;
                volume=pendingVolume;
                pending=Cue::Silent;
                finish=done;
            }
            if(finish && borrowed) {finishPause(pcm,player);break;}
            // Don't open a muted output. An active player still fades out its previous cue.
            if(!volume && !pcm && !finish)continue;
            if(cue!=Cue::Silent && (volume || pcm)) {
                if(!borrowed && volume) {
                    auto next=route();
                    if(next!=currentRoute) {
                        closeStream();
                        snd_config_update_free_global();
                        currentRoute=next;
                    }
                }
                if(!pcm) {
                    if(snd_pcm_open(&pcm,"default",SND_PCM_STREAM_PLAYBACK,SND_PCM_NONBLOCK)<0) {
                        pcm=nullptr;
                        continue;
                    }
                    if(snd_pcm_set_params(pcm,SND_PCM_FORMAT_S16_LE,SND_PCM_ACCESS_RW_INTERLEAVED,
                                          2,48000,1,30000)<0) {closeStream();continue;}
                    player.prime();
                }
                // Reserve headroom on both output paths, without changing the PCM mixer.
                player.start(tones[size_t(cue)],volume*9/10);
                last=std::chrono::steady_clock::now();
            }
            if(!pcm && finish)break;
            auto age=std::chrono::steady_clock::now()-last;
            if(finish && (player.finished() || age>std::chrono::milliseconds(300))) {
                for(int i=0;i<6 && snd_pcm_drain(pcm)==-EAGAIN;++i)
                    std::this_thread::sleep_for(std::chrono::milliseconds(8));
                break;
            }
            if(!borrowed && age>std::chrono::seconds(20)) {closeStream();continue;}
            size_t frames=480;
            if(borrowed) {
                // The game buffer can hold 170 ms. Keep menu feedback responsive.
                auto avail=snd_pcm_avail(pcm);
                if(avail<0) {
                    if(avail==-EPIPE && snd_pcm_prepare(pcm)>=0){player.prime();continue;}
                    if(avail==-EAGAIN || avail==-EINTR){snd_pcm_wait(pcm,5);continue;}
                    break;
                }
                auto free=std::min(capacity,snd_pcm_uframes_t(avail));
                auto queued=capacity-free;
                if(!free){snd_pcm_wait(pcm,5);continue;}
#ifdef __ANDROID__
                const size_t most=std::max<size_t>(1440,2*period);   // Bluetooth asks for more at once
#else
                const size_t most=1440;
#endif
                if(queued>=most) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(3));
                    continue;
                }
                frames=std::min<size_t>({frames,free,most-queued});
            }
            std::array<int16_t,960> block;
            player.render(block.data(),frames);
            auto written=snd_pcm_writei(pcm,block.data(),frames);
            if(written>0)player.advance(size_t(written));
            else if(written==-EAGAIN || written==-EINTR || !written)snd_pcm_wait(pcm,10);
            else if(written==-EPIPE && snd_pcm_prepare(pcm)>=0)player.prime();
            else if(borrowed)break;
            else closeStream();
        }
        closeStream();
    }
public:
    explicit MenuAudio(bool enabled,snd_pcm_t* handle=nullptr):borrowed(handle) {
        if (enabled) {
            try { worker=std::thread([this]{try {run();}catch(const std::bad_alloc&) {}}); }
            catch (const std::system_error&) { /* Keep the library usable without audio. */ }
        }
    }
    void play(Cue cue,int volume=75) {
        if (!worker.joinable() || cue==Cue::Silent) return;
        { std::lock_guard<std::mutex> lock(mutex); pending=cue;pendingVolume=std::clamp(volume,0,100); }
        wake.notify_one();
    }
    ~MenuAudio() {
        if (!worker.joinable()) return;
        { std::lock_guard<std::mutex> lock(mutex); done=true; }
        wake.notify_one();
        worker.join();
    }
};
} // namespace peel
