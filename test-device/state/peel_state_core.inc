// Included at the end of r24u's citra_libretro.cpp. Only called between retro_run calls.
#include "common/archives.h"
#include "peel_state_stream.h"
#include "video_core/rasterizer_cache/node_pool.h"
#ifdef __GLIBC__
#include <malloc.h>
#endif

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
        return PeelState::transfer(dir, rom, load != 0,
            [&](std::ostream& out) {
                oarchive archive(out);
                archive & system;
            },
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
