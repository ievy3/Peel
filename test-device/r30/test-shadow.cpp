// SPDX-License-Identifier: GPL-3.0-or-later
#include <cstdio>
#include "video_core/shader/generator/pica_fs_config.h"

int main() {
    using Type = Pica::TexturingRegs::TextureConfig;
    Pica::TexturingRegs regs{};
    for (const auto type : {Type::Texture2D, Type::TextureCube, Type::Shadow2D,
                            Type::Projection2D, Type::ShadowCube, Type::Disabled}) {
        regs.texture0.type.Assign(type);
        for (const unsigned enabled : {1u, 0u, 1u}) {
            regs.main_config.texture0_enable.Assign(enabled);
            const Pica::Shader::TextureConfig config{regs};
            const bool shadow = type == Type::Shadow2D || type == Type::ShadowCube;
            const auto expected = !enabled && shadow ? Type::Disabled : type;
            if (config.texture0_type.Value() != expected) {
                std::fprintf(stderr, "type=%u enabled=%u expected=%u got=%u\n",
                             unsigned(type), enabled, unsigned(expected),
                             unsigned(config.texture0_type.Value()));
                return 1;
            }
        }
    }
    return 0;
}
