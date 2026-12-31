// SPDX-License-Identifier: GPL-3.0-or-later
// Link the core's shader generator without starting the emulator.
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include "common/logging/log.h"
#include "video_core/shader/generator/glsl_shader_decompiler.h"

namespace Common::Log {
void Stop() {
    std::abort();
}
void FmtLogMessageImpl(Class, Level, const char*, unsigned int, const char*, fmt::string_view,
                       const fmt::format_args&) {
    std::abort();
}
} // namespace Common::Log

int main() {
    using namespace Pica;
    constexpr u32 nop = 0x21u << 26;
    constexpr u32 end = 0x22u << 26;
    constexpr u32 jump = 0x2cu << 26; // JMPC, conditional at runtime
    ProgramCode code{jump | (2u << 10), nop, jump | (4u << 10), nop, end};
    SwizzleData swizzle{};
    const auto reg = [](u32) { return std::string{"r"}; };
    const auto generate = [&](bool straight) {
        return Shader::Generator::GLSL::DecompileProgram(code, swizzle, 0, reg, reg, false, {},
                                                        false, straight);
    };

    for (const bool straight : {false, true}) {
        const auto forward = generate(straight);
        if (forward.find("if (jmp_to <= 2u)") == std::string::npos ||
            forward.find("if (jmp_to <= 4u)") == std::string::npos ||
            forward.find("switch (jmp_to)") != std::string::npos)
            return 1;
        code[2] = jump; // can return to the beginning
        if (generate(straight).find("switch (jmp_to)") == std::string::npos)
            return 2;
        code[2] = jump | (4u << 10);
    }
    code[0] = code[2] = nop;
    const auto linear = generate(false);
    if (linear.empty() || linear.find("jmp_to") != std::string::npos)
        return 3;
    // Written in place: no call is left, and a relative read is shared until its index changes.
    constexpr u32 call = (0x24u << 26) | (4u << 10); // four on, and back
    constexpr u32 add = (1u << 19) | (0x25u << 12);  // r0 = c5[a0.x] + r0 of the inputs
    constexpr u32 mova = 0x12u << 26;
    const auto count = [](const std::string& text, std::string_view what) {
        int found = 0;
        for (auto at = text.find(what); at != std::string::npos; at = text.find(what, at + 1))
            ++found;
        return found;
    };
    swizzle[0] = 0xF;
    for (const bool moved : {false, true}) {
        code = {call | 3u, call | 3u, end, nop, add, moved ? mova : nop, add};
        const auto called = Shader::Generator::GLSL::DecompileProgram(code, swizzle, 0, reg, reg,
                                                                      false, {}, false);
        const auto placed = Shader::Generator::GLSL::DecompileProgram(
            code, swizzle, 0, reg, reg, false, {}, false, false, 0, true);
        if (count(called, "sub_4_7") < 3)
            return 4;
        if (count(placed, "sub_4_7()") != count(placed, "bool sub_4_7();"))
            return 5;
        // NOP ends a run of plain instructions as well
        if (count(placed, "= get_offset_register(5, address_registers.x);") != 4)
            return 6;
    }
    code = {call | 3u, call | 3u, end, nop, add, add, add};
    if (count(Shader::Generator::GLSL::DecompileProgram(code, swizzle, 0, reg, reg, false, {},
                                                        false, false, 0, true),
              "= get_offset_register(5, address_registers.x);") != 2)
        return 7;
    std::cout << "PASS forward, cyclic, linear and in-place vertex programs\n";
}
