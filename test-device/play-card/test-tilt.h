// SPDX-License-Identifier: GPL-3.0-or-later
static void tilt_event(int fd,int key,int down) {
    struct input_event e={.type=EV_KEY,.code=key,.value=down};
    assert(write(fd,&e,sizeof e)==sizeof e);
    game_input_poll();
}
static void test_tilt(void) {
    int old_fit=fit_mode,old_pick=fit_pick,old_notice=fit_notice_pending,old_dirty=need_rects;
    int fds[2];
    assert(!pipe2(fds,O_NONBLOCK));
    pad_fd[0]=fds[0];n_pad=1;
    struct retro_sensor_interface api={0};
    tilt_init(false,15);
    assert(env_cb(RETRO_ENVIRONMENT_GET_SENSOR_INTERFACE,&api));
    assert(api.set_sensor_state(0,RETRO_SENSOR_ACCELEROMETER_ENABLE,60));
    assert(api.set_sensor_state(0,RETRO_SENSOR_GYROSCOPE_ENABLE,60));
    for(int mode=1;mode<=4;mode++) {
    const int keys[]={0,BTN_TR2,BTN_TL2,BTN_THUMBL,BTN_THUMBR};
    int key=keys[mode],id=mode==1?13:mode==2?12:mode+11;
    tilt_choose(0,0);
    stick[0]=32767;
    tilt_event(fds[1],key,1);
    assert(input_state(0,RETRO_DEVICE_JOYPAD,0,id)==1);
    assert(input_state(0,RETRO_DEVICE_ANALOG,0,0)==32767);
    tilt_choose(mode,pad);
    assert(tilt_mode()==mode && tilt.button==1u<<id);
    game_input_poll();
    assert(tilt.blocked && !api.get_sensor_input(0,0));
    tilt_event(fds[1],key,0);
    assert(!tilt.blocked && tilt.accel && tilt.gyro);
    assert(!api.set_sensor_state(1,RETRO_SENSOR_GYROSCOPE_ENABLE,60));
    assert(api.set_sensor_state(0,RETRO_SENSOR_ACCELEROMETER_ENABLE,60));
    assert(api.set_sensor_state(0,RETRO_SENSOR_GYROSCOPE_ENABLE,60));
    assert(api.get_sensor_input(0,1)==-1 && !api.get_sensor_input(0,6));
    tilt_event(fds[1],key,1);
    assert(!input_state(0,RETRO_DEVICE_JOYPAD,0,id));
    assert(!(input_state(0,RETRO_DEVICE_JOYPAD,0,RETRO_DEVICE_ID_JOYPAD_MASK)&(1u<<id)));
    assert(!input_state(0,RETRO_DEVICE_ANALOG,0,0));
    // The other trigger is still an ordinary button.
    tilt_event(fds[1],mode==1?BTN_TL2:BTN_TR2,1);
    assert(input_state(0,RETRO_DEVICE_JOYPAD,0,mode==1?12:13)==1);
    tilt_event(fds[1],mode==1?BTN_TL2:BTN_TR2,0);
    assert(api.get_sensor_input(0,0)<0 && api.get_sensor_input(0,5)>0);
    tilt_event(fds[1],key,0);
    assert(input_state(0,RETRO_DEVICE_ANALOG,0,0)==32767);
    tilt_choose(0,pad);
    assert(!tilt_mode());
    tilt_event(fds[1],key,1);
    assert(input_state(0,RETRO_DEVICE_JOYPAD,0,id)==1);
    assert(input_state(0,RETRO_DEVICE_ANALOG,0,0)==32767);
    assert(api.get_sensor_input(0,0)==0 && api.get_sensor_input(0,1)==-1 && api.get_sensor_input(0,5)==0);
    tilt_event(fds[1],key,0);
    tilt_choose(mode,pad);
    tilt_event(fds[1],BTN_MODE,1);tilt_event(fds[1],key,1);
    assert(ff_on==(mode==1) && !api.get_sensor_input(0,0));
    tilt_event(fds[1],BTN_MODE,0);game_input_poll();
    assert(!menu_req && !api.get_sensor_input(0,0));
    // F+L3 is consumed by screen fit, so the button may already be cleared.
    assert(tilt.blocked || (resume_mask&tilt.button) || (mode==3 && !(pad&tilt.button)));
    assert(!(input_state(0,RETRO_DEVICE_JOYPAD,0,RETRO_DEVICE_ID_JOYPAD_MASK)&tilt.button));
    tilt_event(fds[1],key,0);
    assert(!tilt.blocked && !api.get_sensor_input(0,0));
    ff_on=0;dev_req=rec_req=0;resume_mask=0;
    }
    stick[0]=0;
    close(fds[0]);close(fds[1]);n_pad=0;pad_hit=0;f_combo=0;
    tilt_center();
    tilt_poll(true,false,2000,0,1);
    assert(!api.get_sensor_input(0,0));
    for(int x=-1;x<=1;x++)for(int y=-1;y<=1;y++) {
        tilt_center();
        for(int i=0;i<20;i++) {
            tilt_poll(true,false,x*32767,y*32767,1+i/60.);
            float mag=0;
            for(int j=0;j<3;j++){float v=api.get_sensor_input(0,j);mag+=v*v;}
            assert(fabsf(mag-1)<.0001f);
        }
        if(x)assert(x*api.get_sensor_input(0,0)<-.70f);
        if(y)assert(y*api.get_sensor_input(0,2)<-.70f);
        for(int j=3;j<6;j++)assert(fabsf(api.get_sensor_input(0,j))<.0001f);
        for(int i=20;i<40;i++)tilt_poll(false,false,0,0,1+i/60.);
        assert(api.get_sensor_input(0,1)==-1);
    }
    assert(api.set_sensor_state(0,RETRO_SENSOR_ACCELEROMETER_DISABLE,60));
    assert(!api.get_sensor_input(0,1));
    tilt_init(false,15);tilt_choose(0,0);
    fit_mode=old_fit;fit_pick=old_pick;fit_notice_pending=old_notice;need_rects=old_dirty;
    puts("PASS tilt on R2, L2, L3 and R3, directions, gravity, dead zone, sensor states, F shortcut isolation and ZL/ZR passthrough");
}
