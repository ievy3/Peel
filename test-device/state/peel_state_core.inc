// Included at the end of r24u's citra_libretro.cpp. Only called between retro_run calls.
#include "common/archives.h"
#include "peel_state_stream.h"
#include "video_core/rasterizer_cache/node_pool.h"
#ifdef __GLIBC__
#include <malloc.h>
#endif

// The commit of the last peel_state_begin_v1
static PeelState::Committer peel_state_commit;

static void PeelStateSave(Core::System& system, std::ostream& out) {
    oarchive archive(out);
    archive & system;
}

extern "C" int peel_state_v1(const char* dir, const char* rom, int load) noexcept {
    auto& system = Core::System::GetInstance();
    if (!dir || !rom || !system.IsPoweredOn() || !system.KernelRunning() ||
        !emu_instance || !emu_instance->game_loaded) return PeelState::Busy;
    // Peel: like retro_unserialize, no state loads while connecting to or in a link room
    // (the two games' link state would no longer match). Saving is still allowed.
    if (load && PeelNetConnected()) return PeelState::Busy;
    // Peel: the app's own state path, timed by the stall log like retro_serialize_size
    const Common::PeelStall::Entry stall_entry{load ? "state-load" : "state-save"};
    try {
        if (!system.GetAppLoader().SupportsSaveStates()) return PeelState::Unsupported;
        if (!DrainAsyncOperations(system)) return PeelState::Busy;
        peel_state_commit.join();
        return PeelState::transfer(dir, rom, load != 0,
            [&](std::ostream& out) { PeelStateSave(system, out); },
            [&](std::istream& in) {
                iarchive archive(in);
                archive & system;
                emu_instance->emu_window->UpdateLayout();
                emu_instance->first_run_loop = true;
                VideoCore::NodePoolLists::Drain();
#ifdef __GLIBC__
                malloc_trim(0); // what the session before it used
#endif
            });
    } catch (const std::exception& e) {
        LOG_ERROR(Frontend, "Peel state failed: {}", e.what());
        return load ? PeelState::Invalid : PeelState::WriteFailed;
    } catch (...) {
        return load ? PeelState::Invalid : PeelState::WriteFailed;
    }
}

// Like a save with peel_state_v1, but returns once the state is captured in a temporary file.
// Storage and the rename finish in the background. Ask peel_state_finish_v1 for that result.
extern "C" int peel_state_begin_v1(const char* dir, const char* rom) noexcept {
    auto& system = Core::System::GetInstance();
    if (!dir || !rom || !system.IsPoweredOn() || !system.KernelRunning() ||
        !emu_instance || !emu_instance->game_loaded) return PeelState::Busy;
    const Common::PeelStall::Entry stall_entry{"state-save"};
    try {
        if (!system.GetAppLoader().SupportsSaveStates()) return PeelState::Unsupported;
        if (!DrainAsyncOperations(system)) return PeelState::Busy;
        peel_state_commit.join();
        auto pending = std::make_unique<PeelState::Pending>();
        const auto rc = PeelState::stage(dir, rom,
            [&](std::ostream& out) { PeelStateSave(system, out); }, *pending);
        if (rc == PeelState::Ok) peel_state_commit.start(std::move(pending));
        return rc;
    } catch (const std::exception& e) {
        LOG_ERROR(Frontend, "Peel state failed: {}", e.what());
    } catch (...) {}
    return PeelState::WriteFailed;
}

// The result of the commit once, -2 while it runs, -1 if there is none. Wait before unloading.
extern "C" int peel_state_finish_v1(int wait) noexcept { return peel_state_commit.finish(wait != 0); }
