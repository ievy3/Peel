// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdlib>
#include <string>
#include <string_view>

namespace VideoCore::LCD {

enum class Backend { OpenGL, Vulkan };

inline std::string_view Option(const char* name) {
    const char* value = std::getenv(name);
    return value ? value : "";
}

// Wrap the built-in fragment entry point so SGSR's early returns also reach
// the filter. Only constants from this file enter GLSL. No extra render pass,
// texture reads, or shader changes when both effects are off.
inline std::string Present(std::string_view source, Backend backend, std::string_view output) {
    const auto mode = Option("PEEL_SCREEN_FILTER");
    const bool pattern = mode == "soft" || mode == "classic" || mode == "rgb";
    const bool correct = Option("PEEL_COLOR_CORRECTION") == "on";
    std::string shader{source};
    if (!pattern && !correct) {
        return shader;
    }

    constexpr std::string_view entry = "void main()";
    const auto pos = shader.find(entry);
    if (pos == std::string::npos) {
        return shader;
    }
    shader.replace(pos, entry.size(), "void PeelSample()");
    const auto screen = Option("PEEL_FILTER_SCREEN");
    const bool single = screen == "top" || screen == "bottom";
    if (single && backend == Backend::OpenGL) {
        shader += "\nuniform bool peel_bottom;\n";
    }
    shader += "\nvoid main() {\n    PeelSample();\n";
    if (single) {
        // Screen 2 is the lower image. IDs 0 and 1 are the two upper eyes.
        shader += screen == "top" ? "    if (" : "    if (!";
        shader += backend == Backend::OpenGL ? "peel_bottom" : "(screen_id_l == 2)";
        shader += ") return;\n";
    }
    shader += "    vec3 rgb = ";
    shader += output;
    shader += ".rgb;\n";
    if (correct) {
        shader += R"(
    float luma = dot(rgb, vec3(0.2126, 0.7152, 0.0722));
    rgb = mix(vec3(luma), rgb, 0.90) * vec3(1.0, 0.98, 0.94);
)";
    }
    if (pattern) {
        // Anchor the mask to presentation pixels, independent of texture
        // rotation, the game's 3D resolution, and dynamic resolution changes.
        shader += R"(
    highp vec2 pixel = floor(gl_FragCoord.xy);
    vec2 cell = mod(pixel, 2.0);
)";
        if (mode == "soft") {
            shader += "    vec3 mask = vec3(1.02 - 0.10 * cell.y);\n";
        } else if (mode == "classic") {
            shader += "    vec3 mask = vec3(1.07 - 0.16 * cell.x - 0.20 * cell.y);\n";
        } else {
            shader += R"(
    float stripe = mod(pixel.x, 3.0);
    vec3 phosphor = 1.0 - step(0.5, abs(vec3(0.0, 1.0, 2.0) - stripe));
    vec3 mask = (vec3(0.86) + 0.30 * phosphor) * (1.0 - 0.10 * cell.y);
)";
        }
        const auto strength = Option("PEEL_FILTER_STRENGTH");
        shader += "    rgb *= mix(vec3(1.0), mask, ";
        shader += strength == "25" ? "0.25" : strength == "75" ? "0.75" :
                  strength == "100" ? "1.0" : "0.50";
        shader += ");\n";
    }
    shader += "    ";
    shader += output;
    shader += ".rgb = clamp(rgb, 0.0, 1.0);\n}\n";
    return shader;
}

} // namespace VideoCore::LCD
