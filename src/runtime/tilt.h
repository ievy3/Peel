// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <libretro.h>
#include <math.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

// The bundled Azahar core consumes gravity in g and angular velocity in rad/s.
// Use its desktop motion_emu coordinates. Neutral gravity points along -Y.
struct peel_tilt {
    bool enabled, blocked;
    uint32_t button; // the trigger that tilts while it is held
    float x,y,dead;
    double last;
    _Atomic bool accel,gyro;
    _Atomic float sample[6];
#ifdef PEEL_PHONE_MOTION
    bool held; // the stick tilts now
#endif
};
#define TILT_R2 (1u << RETRO_DEVICE_ID_JOYPAD_R2)
#define TILT_L2 (1u << RETRO_DEVICE_ID_JOYPAD_L2)
static struct peel_tilt tilt={.button=TILT_R2};

static void tilt_center(void) {
    tilt.x=tilt.y=0;
    tilt.last=0;
#ifdef PEEL_PHONE_MOTION
    tilt.held=false;
#endif
    for(unsigned i=0;i<6;i++)tilt.sample[i]=i==RETRO_SENSOR_ACCELEROMETER_Y?-1.f:0.f;
}
static void tilt_enable(bool enabled,bool held) {
    // Preserve the core's sensor subscriptions across changes. A held
    // trigger from a menu shortcut must be released before producing motion.
    tilt_center();
    tilt.blocked=enabled && held;
    tilt.enabled=enabled;
}
static void tilt_init(bool enabled,int deadzone) {
    tilt.dead=deadzone>=0 && deadzone<=35?deadzone*.01f:.15f;
    tilt.accel=tilt.gyro=false;
    tilt_enable(enabled,false);
}
#define TILT_L3 (1u << RETRO_DEVICE_ID_JOYPAD_L3)
#define TILT_R3 (1u << RETRO_DEVICE_ID_JOYPAD_R3)
// Same order as the settings row. Stick clicks keep their mapping when tilt is off.
static int tilt_mode(void) {return !tilt.enabled?0:tilt.button==TILT_R3?4:tilt.button==TILT_L3?3:tilt.button==TILT_L2?2:1;}
static void tilt_choose(int mode,uint32_t pad) {
    tilt.button=mode==4?TILT_R3:mode==3?TILT_L3:mode==2?TILT_L2:TILT_R2;
    tilt_enable(mode>=1 && mode<=4,(pad&tilt.button)!=0);
}
static bool tilt_set(unsigned port,enum retro_sensor_action action,unsigned rate) {
    (void)rate; // The host samples at the core's input poll cadence.
    if(port)return false;
    switch(action) {
        case RETRO_SENSOR_ACCELEROMETER_ENABLE: tilt.accel=true;break;
        case RETRO_SENSOR_ACCELEROMETER_DISABLE: tilt.accel=false;break;
        case RETRO_SENSOR_GYROSCOPE_ENABLE: tilt.gyro=true;break;
        case RETRO_SENSOR_GYROSCOPE_DISABLE: tilt.gyro=false;break;
        default:return false;
    }
    return true;
}
static float tilt_get(unsigned port,unsigned id) {
    if(port || id>=6 || !(id<3?tilt.accel:tilt.gyro))return 0;
#ifdef PEEL_PHONE_MOTION
    // The stick goes first, from the press of its button until it is level again.
    float phone;
    if(PEEL_PHONE_MOTION(id,&phone) && !tilt.held && !tilt.x && !tilt.y)return phone;
#endif
    return tilt.sample[id];
}
static bool tilt_interface(struct retro_sensor_interface *iface) {
    // The core requests these callbacks once, while creating the input device.
    // Keep them available so a paused game can turn tilt on without a restart.
    if(!iface)return false;
    iface->set_sensor_state=tilt_set;
    iface->get_sensor_input=tilt_get;
    return true;
}
struct tilt_rotation {float w,x,z;};
static struct tilt_rotation tilt_quat(float x,float y) {
    // Unit disk maps to 0..90 degrees about the axis (-y,0,x).
    float r=sqrtf(x*x+y*y);
    if(r<.000001f)return (struct tilt_rotation){1,0,0};
    float a=.7853981634f*r,k=sinf(a)/r;
    return (struct tilt_rotation){cosf(a),-y*k,x*k};
}
static void tilt_poll(bool held,bool suppressed,int16_t sx,int16_t sy,double ts) {
    // Never let F + trigger start a tilt when the player releases F first.
    if(!held)tilt.blocked=false;
    else if(suppressed)tilt.blocked=true;
#ifdef PEEL_PHONE_MOTION
    tilt.held=held && !tilt.blocked;
#endif
    float x=0,y=0;
    if(held && !tilt.blocked) {
        float dx=sx/32767.f,dy=sy/32767.f;
        float mag=sqrtf(dx*dx+dy*dy);
        if(mag>tilt.dead) {
            float k=(fminf(1,mag)-tilt.dead)/((1-tilt.dead)*mag);
            x=dx*k;y=dy*k;
        }
    }
    float dt=tilt.last?(float)(ts-tilt.last):1.f/60.f;
    if(dt<=0)return;
    tilt.last=ts;
    dt=fminf(dt,1.f/30.f);
    if(x==tilt.x && y==tilt.y) {
        tilt.sample[3]=tilt.sample[4]=tilt.sample[5]=0;
        return;
    }
    // Slew to full deflection in 1/6 s. Steady tilt has no angular velocity.
    float dx=x-tilt.x,dy=y-tilt.y,len=sqrtf(dx*dx+dy*dy);
    if(len>6*dt) {
        float k=6*dt/len;
        x=tilt.x+dx*k;y=tilt.y+dy*k;
    }
    struct tilt_rotation old=tilt_quat(tilt.x,tilt.y),q=tilt_quat(x,y);
    tilt.x=x;tilt.y=y;
    // Inverse rotation of gravity, then vector part of inverse(old)*q.
    tilt.sample[0]=-2*q.z*q.w;
    tilt.sample[1]=2*(q.x*q.x+q.z*q.z)-1;
    tilt.sample[2]=2*q.x*q.w;
    tilt.sample[3]=(old.w*q.x-old.x*q.w)*2/dt;
    tilt.sample[4]=(old.x*q.z-old.z*q.x)*2/dt;
    tilt.sample[5]=(old.w*q.z-old.z*q.w)*2/dt;
}
