// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// An app in the background can be ended at any time without a signal. When the player leaves,
// the paused game is kept in the checkpoint of the low-memory path, never in a slot of the player.
// Returning cancels what has not begun. What has begun finishes on the core's own thread.
enum { BACKGROUND_TRIES = 3, BACKGROUND_KEEP = 10800 };
static struct background_core { slot_io save; state_begin begin; int (*finish)(int); } background_core;
static int background_writing, background_failed;
static int background_behind; // the checkpoints are older than what this session went on from
static long background_frame = -1; // of the last one: without a new frame there is nothing to add

// A checkpoint that the player has passed over, but that is newer than any save in the game.
static int background_passed_over(void) {
    if(rescue_written || rescue_loaded || background_behind || frame_no>=BACKGROUND_KEEP)return 0;
    const struct timespec saved=slot_game_saved(savedir,strtoull(envs("PEEL_BACKUP_TITLE",""),NULL,16));
    for(unsigned mode=0;mode<3;mode++) {
        struct slot_info s;
        if(slot_rescue_info(&s,&slots,mode) && slot_current(&s,&saved))return 1;
    }
    return 0;
}
// Quick Resume has loaded this state. With a newer one the player did not pass over a checkpoint by mistake.
static void background_resumed(const struct slot_info *quick) {
    const struct timespec from={quick->when,quick->ns};
    for(unsigned mode=0;mode<3;mode++) {
        struct slot_info s;
        if(slot_rescue_info(&s,&slots,mode) && s.bytes && !slot_later(&from,s.when,s.ns))return;
    }
    background_behind=1;
}
static const char *background_skip(void) {
    if(!background_core.save)return "recovery-launch";
    if(quit_req)return "quit";
    if(frame_no<60)return "not-ready";
    if(frame_no==background_frame)return "unchanged";
    if(keyboard_pending())return "keyboard";
    if(room_load_warning())return "room";
    if(!slots_ready)refresh_slots();
    return background_passed_over()?"keeps-earlier":NULL;
}
static void background_done(int rc) {
    save_status_end(rc);
    background_failed=rc!=0;
    if(rc)background_frame=-1;
    else rescue_written=1;
}
// Also while the menu is open: a finished save must not look interrupted after a kill.
static void background_collect(void) {
    if(!rescue_pending)return;
    int rc=background_core.finish(0);
    if(rc==-2)return;
    rescue_pending=0;
    say("%s save committed result=%d %.2fs available_kib=%ld",background_writing?"Background":"Emergency",
        rc,now()-rescue_began,rescue_available());
    if(background_writing) { background_writing=0; background_done(rc); return; }
    rescue_result(&pressure,rc,now());
    save_status_end(rc);
    if(!rc)rescue_written=1;
    if(!pause_active)notice_render(0,0,0,rc,rescue_text(rc));
}
// Called by the pause menu, where the machine stands between two frames.
static void background_save(void) {
    background_collect();
    if(!background.wanted || rescue_pending || now()<background.next)return;
    background.wanted=0;
    const char *skip=background_skip();
    if(skip) { say("Background save skipped reason=%s",skip); return; }
    double start=now();
    say("Background save begin frame=%ld available_kib=%ld mode=%u",frame_no,rescue_available(),meter.scale_mode);
    int rc=rescue_start(background_core.save,background_core.begin);
    say("Background save result=%d %.2fs available_kib=%ld",rc,now()-start,rescue_available());
    rescue_began=start;
    background_frame=frame_no;
    if(rescue_pending) { background_writing=1; return; }
    if(rc==SLOT_BUSY && ++background.tries<BACKGROUND_TRIES) {
        // Nothing was written. The core or the memory may be ready in a moment.
        save_status_end(0);
        background_frame=-1;
        background.wanted=1;
        background.next=now()+1;
        return;
    }
    background_done(rc);
}
// The player ended the game. Whatever a checkpoint holds is used up, given up or behind this session.
// One that was passed over stays after a short look at the game: it may have been a mistake.
static void background_retire(void) {
    if(!background_core.save)return;
    if(!slots_ready)refresh_slots();
    if(background_failed || background_writing)save_status_end(0); // nothing was lost
    if(!rescue_written && !rescue_loaded && !background_behind && frame_no<BACKGROUND_KEEP)return;
    for(unsigned mode=0;mode<3;mode++) {
        struct slot_info s;
        if(slot_rescue_info(&s,&slots,mode) && s.bytes)unlink(s.path);
    }
}
