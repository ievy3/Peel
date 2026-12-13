// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <mutex>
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
// The pause menu keeps its base levels. Only the library boosts Move and Saved.
enum class SoundMix { Pause, Library };
inline Samples synth(Cue cue, SoundMix mix=SoundMix::Pause) {
    Samples out;
    const double moveGain=mix==SoundMix::Library ? std::pow(10.0,3.0/20.0) : 1.0;
    const double savedGain=mix==SoundMix::Library ? std::pow(10.0,5.0/20.0) : 1.0;
    auto note=[&](int start,int duration,double hz,double gain) {
        out.resize(std::max(out.size(),size_t((start+duration)*48)));
        for (int i=0;i<duration*48;++i) {
            double t=i/48000., u=double(i)/(duration*48-1);
            double a=std::min(1.,t/.003), phase=6.283185307179586*hz*t;
            double env=a*a*(3-2*a)*(1-u)*(1-u)*std::exp(-1.6*u);
            double sample=std::sin(phase)+.17*std::exp(-7*u)*std::sin(2.01*phase);
            out[start*48+i]+=int16_t(std::lround(gain*env*sample));
        }
    };
    switch (cue) {
        case Cue::Move: note(0,46,830.61,6950*moveGain); break;
        case Cue::Select: note(0,86,659.25,15850); note(46,109,987.77,14240); break;
        case Cue::Back: note(0,69,739.99,14700); note(39,92,493.88,14350); break;
        case Cue::Saved: note(0,54,783.99,8900*savedGain); note(33,75,1174.66,8800*savedGain); break;
        case Cue::Unavailable: note(0,69,369.99,8200); note(41,71,311.13,7900); break;
        default: break;
    }
    return out;
}

inline Samples libraryTone(Cue cue) {
    return synth(cue,SoundMix::Library);
}

class MenuAudio {
    std::mutex mutex;
    std::condition_variable wake;
    Cue pending=Cue::Silent;
    bool done=false;
    std::thread worker;

    static long long route() {
        struct stat s{};
        if (stat("/run/banana/asound.conf",&s)) return 0;
        return s.st_mtim.tv_sec*1000000000LL+s.st_mtim.tv_nsec+static_cast<long long>(s.st_ino);
    }
    void run() {
        std::array<Samples,6> tones{{{},libraryTone(Cue::Move),libraryTone(Cue::Select),libraryTone(Cue::Back),
                                      libraryTone(Cue::Saved),libraryTone(Cue::Unavailable)}};
        snd_pcm_t* pcm=nullptr;
        auto closeStream=[&] {
            if (pcm) { snd_pcm_drop(pcm); snd_pcm_close(pcm); pcm=nullptr; }
        };
        auto currentRoute=route();
        auto last=std::chrono::steady_clock::now();
        size_t pos=0;
        const Samples* playing=&tones[0];
        // Keep the clock running between taps so the handheld speaker amplifiers can start.
        for (;;) {
            Cue cue;
            bool finish;
            {
                std::unique_lock<std::mutex> lock(mutex);
                if (!pcm) wake.wait(lock,[&]{return done || pending!=Cue::Silent;});
                cue=pending;
                pending=Cue::Silent;
                finish=done;
            }
            if (cue!=Cue::Silent) {
                auto next=route();
                if (next!=currentRoute) {
                    closeStream();
                    snd_config_update_free_global();
                    currentRoute=next;
                }
                if (!pcm) {
                    if (snd_pcm_open(&pcm,"default",SND_PCM_STREAM_PLAYBACK,SND_PCM_NONBLOCK)<0) {
                        pcm=nullptr;
                        continue;
                    }
                    if (snd_pcm_set_params(pcm,SND_PCM_FORMAT_S16_LE,SND_PCM_ACCESS_RW_INTERLEAVED,
                                           2,48000,1,30000)<0) { closeStream(); continue; }
                }
                playing=&tones[size_t(cue)];
                pos=0;
                last=std::chrono::steady_clock::now();
            }
            if (!pcm && finish) break;
            auto age=std::chrono::steady_clock::now()-last;
            if (finish && (pos>=playing->size() || age>std::chrono::milliseconds(300))) {
                if (pcm) {
                    for (int i=0;i<6 && snd_pcm_drain(pcm)==-EAGAIN;++i)
                        std::this_thread::sleep_for(std::chrono::milliseconds(8));
                }
                break;
            }
            if (age>std::chrono::seconds(20)) { closeStream(); continue; }
            std::array<int16_t,960> block{};
            for (size_t i=0;i<480 && pos+i<playing->size();++i)
                block[i*2]=block[i*2+1]=(*playing)[pos+i];
            auto written=snd_pcm_writei(pcm,block.data(),480);
            if (written>0) pos+=size_t(written);
            else if (written==-EAGAIN || !written) snd_pcm_wait(pcm,10);
            else if (written!=-EPIPE || snd_pcm_prepare(pcm)<0) closeStream();
        }
        closeStream();
    }
public:
    explicit MenuAudio(bool enabled) {
        if (enabled) {
            try { worker=std::thread([this]{run();}); }
            catch (const std::system_error&) { /* Keep the library usable without audio. */ }
        }
    }
    void play(Cue cue) {
        if (!worker.joinable() || cue==Cue::Silent) return;
        { std::lock_guard<std::mutex> lock(mutex); pending=cue; }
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
