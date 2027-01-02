// SPDX-License-Identifier: GPL-3.0-or-later
// Included at the end of citra_libretro.cpp when the core is built with PEEL_ACH_CORE=1 (see
// ach/README.md). Read-only access to the game's memory for the achievement engine, which
// lives in the frontend. Only called between retro_run calls, on the thread that calls
// retro_run. Declared in ach/peel_memory.h.
#include <algorithm>
#include <cstring>
#include "core/hle/kernel/process.h"
#include "core/memory.h"

namespace {

// The process the title was started as. System modules and applets have processes too, and
// which one is current between two retro_run calls is not defined.
Kernel::Process* PeelGameProcess(Core::System& system, u64& title) {
    title = 0;
    if (!emu_instance || !emu_instance->game_loaded || !system.IsPoweredOn() ||
        !system.KernelRunning()) return nullptr;
    u64 program_id = 0;
    if (system.GetAppLoader().ReadProgramId(program_id) != Loader::ResultStatus::Success ||
        !program_id) return nullptr;
    for (const auto& process : system.Kernel().GetProcessList()) {
        if (process && process->codeset && process->codeset->program_id == program_id) {
            title = program_id;
            return process.get();
        }
    }
    return nullptr;
}

// The memory behind a page the renderer watches (linear heap or VRAM), or null. These pages
// have no pointer in the page table; their memory is found by where they are.
const u8* PeelRendererPage(Memory::MemorySystem& memory, VAddr base) {
    PAddr physical;
    if (base >= Memory::LINEAR_HEAP_VADDR && base < Memory::LINEAR_HEAP_VADDR_END) {
        physical = base - Memory::LINEAR_HEAP_VADDR + Memory::FCRAM_PADDR;
    } else if (base >= Memory::NEW_LINEAR_HEAP_VADDR && base < Memory::NEW_LINEAR_HEAP_VADDR_END) {
        physical = base - Memory::NEW_LINEAR_HEAP_VADDR + Memory::FCRAM_PADDR;
    } else if (base >= Memory::VRAM_VADDR && base < Memory::VRAM_VADDR_END) {
        physical = base - Memory::VRAM_VADDR + Memory::VRAM_PADDR;
    } else {
        return nullptr;
    }
    if (memory.PhysicalBytesFrom(physical) < Memory::CITRA_PAGE_SIZE) return nullptr;
    return memory.GetPhysicalRef(physical).GetPtr();
}

} // namespace

// The title ID of the running game, or 0 while there is none (also during its first frames).
extern "C" uint64_t peel_game_title_v1(void) noexcept {
    try {
        u64 title = 0;
        PeelGameProcess(Core::System::GetInstance(), title);
        return title;
    } catch (...) {
        return 0;
    }
}

// Copies `size` bytes at `address`, a virtual address of the game's process, to `out`. Bytes
// that are not mapped are written as 0. Returns 0, 9 (no game runs: PEEL_BUSY), 16 (PEEL_BAD_
// ARGUMENT) or 14 (PEEL_INTERNAL); `out` is only filled for 0.
//
// This looks at the memory behind each page and never goes through MemorySystem::ReadBlock:
// that is the read the game itself does, and on pages the renderer keeps textures or render
// targets in it can make the caller wait for the GPU thread. The price is that such a page may
// not yet hold what the GPU last drew into it. Game state does not live in drawn pixels.
extern "C" int peel_memory_read_v1(uint32_t address, void* out, uint32_t size) noexcept {
    if (!out || !size || size > 0x100000) return 16;
    try {
        auto& system = Core::System::GetInstance();
        u64 title = 0;
        Kernel::Process* process = PeelGameProcess(system, title);
        if (!process || !process->vm_manager.page_table) return 9;
        auto& table = *process->vm_manager.page_table;
        auto& memory = system.Memory();
        std::memset(out, 0, size);
        u64 at = address;
        const u64 end = std::min<u64>(u64{address} + size, u64{1} << 32);
        while (at < end) {
            const u64 stop = std::min((at | Memory::CITRA_PAGE_MASK) + 1, end);
            const u32 page = static_cast<u32>(at >> Memory::CITRA_PAGE_BITS);
            const VAddr base = static_cast<VAddr>(at & ~u64{Memory::CITRA_PAGE_MASK});
            const u8* source = nullptr;
            switch (table.attributes[page]) {
            case Memory::PageType::Unmapped:
                break;
            case Memory::PageType::Memory:
                source = table.GetPointerArray()[page];
                // Null for a moment while the GPU thread marks the page for the renderer.
                if (!source) source = PeelRendererPage(memory, base);
                break;
            case Memory::PageType::MemoryWatchpoint: {
                const auto it = table.watchpoint_pages_map.find(page);
                if (it != table.watchpoint_pages_map.end()) source = it->second.memory.GetPtr();
                break;
            }
            case Memory::PageType::RasterizerCachedMemory:
            case Memory::PageType::RasterizerCachedMemoryWatchpoint:
                source = PeelRendererPage(memory, base);
                break;
            }
            if (source) {
                std::memcpy(static_cast<u8*>(out) + (at - address), source + (at - base),
                            static_cast<std::size_t>(stop - at));
            }
            at = stop;
        }
        return 0;
    } catch (...) {
        return 14;
    }
}
