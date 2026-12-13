// Included at the end of r24u's citra_libretro.cpp. Only called between retro_run calls.
#include "common/archives.h"
#include "peel_state_stream.h"

extern "C" int peel_state_v1(const char* dir, const char* rom, int load) noexcept {
    auto& system = Core::System::GetInstance();
    if (!dir || !rom || !system.IsPoweredOn() || !system.KernelRunning() ||
        !emu_instance || !emu_instance->game_loaded) return PeelState::Busy;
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
            });
    } catch (const std::exception& e) {
        LOG_ERROR(Frontend, "Peel state failed: {}", e.what());
        return load ? PeelState::Invalid : PeelState::WriteFailed;
    } catch (...) {
        return load ? PeelState::Invalid : PeelState::WriteFailed;
    }
}
