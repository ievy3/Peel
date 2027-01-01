#!/usr/bin/env python3
"""Build isolated Peel core tests from an already patched core. No game or GPU needed."""
import argparse
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument('tree', type=Path, help='patched core-src')
parser.add_argument('output', type=Path, help='test executable')
parser.add_argument('--vulkan-tree', type=Path, help='also check the patched Vulkan core-src')
parser.add_argument('--arm-zstd', type=Path, help='AArch64 libzstd.a from the core build')
args = parser.parse_args()
root = args.tree.resolve()
zstd = root / 'externals/zstd'
seek = zstd / 'contrib/seekable_format'


def extract(path, start, end, tree=root):
    text = (tree / 'src' / path).read_text()
    a = text.index(start)
    return text[a:text.index(end, a)]


# Keep the implementations under test verbatim. Provide thin stand-ins for the
# IPC file handle and GL job queue so the test can also run on the handheld.
rom = 'core/file_sys/romfs_reader'
pica = 'video_core/pica/pica_core.cpp'
vertex = 'video_core/pica/vertex_loader.cpp'
pieces = {
    'vm_reset': extract('core/hle/kernel/vm_manager.cpp', 'void VMManager::Reset()',
                        'VMManager::VMAHandle VMManager::FindVMA'),
    'own_clock': extract('video_core/gpu.h', '    struct OwnClock {',
                         '    /// Whether an image copied to "target"'),
    'ahead': extract('video_core/gpu.cpp', 'bool GPU::AheadOfDisplay(',
                     'void GPU::SetInterruptHandler('),
    'vertex_span': extract(vertex, '    // Recognize consecutive full vectors', '\n}\n\nVertexLoader::~VertexLoader'),
    'vertex_read': extract(vertex, '    if (packed_bytes != 0)', '    for (s32 i = 0; i < num_total_attributes;'),
    'uniform_rows': extract('video_core/work_rules.h', 'class UniformRows {',
                            '} // namespace VideoCore'),
    'plain_writes': extract(pica, '        // Consume consecutive plain writes',
                           '        // Read the header and the value to write.'),
    'packed_words': extract('video_core/pica/shader_setup.cpp',
                            '    const u32 stride = is_float32 ? 4 : 3;',
                            '        const auto uniform = uniform_queue.Get(is_float32);'),
    'y2r_transfer': extract('core/hw/y2r.cpp', 'template <std::size_t N>\nstatic void ReceiveData',
                            'static const u8 linear_lut'),
    'depth': extract('video_core/renderer_opengl/gl_rasterizer.cpp',
                     '        using Stage = Pica::TexturingRegs::TevStageConfig;',
                     '        if (!texture.enabled || unused_depth)'),
    'keep': extract(pica, 'template <typename Value>\nClipPolygon KeepWhere', '} // Anonymous namespace'),
    'clip': extract(pica, '        constexpr f32 BAND = 1.5f;', '        if (drawn.size() < 3)'),
    'seam': extract(pica, '    constexpr f32 SEAMS_AT_MOST', '    if (left > LEFT_BY_ROUNDING) {'),
    'reader': extract(rom+'.h', 'class DirectRomFSReader', '    template <class Archive>'),
    'read': extract(rom+'.cpp', 'std::size_t DirectRomFSReader::ReadFile',
                    'ArticRomFSReader::ArticRomFSReader'),
    'size': extract('core/file_sys/disk_archive.cpp', 'bool DiskFile::SetSize', 'void DiskFile::Flush'),
    'text': extract('common/zstd_compression.cpp', 'std::string DecompressTextZSTD',
                    '} // namespace Common::Compression'),
    'budget': extract('video_core/renderer_opengl/gl_shader_manager.cpp',
                      '    struct StandInBudget', '    StandInBudget stand_in_budget;'),
    'producer': extract('video_core/renderer_opengl/renderer_opengl.cpp',
                        '                    // When overlap is disabled', '                } else {\n                    const auto result = glClientWaitSync(frame.fence, GL_SYNC_FLUSH_COMMANDS_BIT'),
    'collect': extract('video_core/renderer_opengl/gl_shader_manager.cpp',
                       '    std::vector<Result> TakeWaitedFor', '    std::vector<Result> TakeResults'),
    'copy_wait': extract('video_core/renderer_opengl/renderer_opengl.cpp',
                         'static unsigned NextCopyWait(', 'void RendererOpenGL::PresentComposed()'),
    'retire': extract('video_core/renderer_opengl/renderer_opengl.cpp',
                      '    // Overlap one late copy', '    const bool after_repeat'),
    'warm': extract('video_core/renderer_opengl/gl_shader_manager.cpp',
                    '    struct LightingHint', '    void NoteGeneralFs('),
    'draw': extract('video_core/renderer_opengl/gl_shader_manager.cpp',
                    '    void PrioritizeStages', '    /// Has the program made next'),
    'promote': extract('video_core/renderer_opengl/gl_shader_manager.cpp',
                       '    bool PromoteLocked', '    static constexpr std::size_t MOST_RESULTS'),
    'zread': extract('common/file_derived.cpp', '    size_t Read(void* data, std::size_t length) {\n        if (!m_good)',
                     '    bool Seek(s64 off, int origin) {'),
}
pieces['vk_depth_check'] = ''
pieces['vk_screen_probe'] = 'static void CheckDisplayTransfer() {}'
pieces['stream_commit'] = ''
pieces['stream_wait'] = ''
pieces['stream_wrap'] = ''
pieces['vk_copy_wait'] = ''
pieces['vk_copy_finish'] = ''
if args.vulkan_tree:
    # The checks of the file reads run on the OpenGL tree. The Vulkan core must have the same code.
    for name, first, last in (('gpu.h', '    struct OwnClock {', '    /// Whether an image copied to'),
                              ('gpu.cpp', 'bool GPU::AheadOfDisplay(', 'void GPU::SetInterruptHandler(')):
        name = 'video_core/' + name
        assert extract(name, first, last) == extract(name, first, last, args.vulkan_tree), name
    for name in (rom+'.h', rom+'.cpp', 'common/static_lru_cache.h', 'common/file_derived.cpp'):
        assert (root/'src'/name).read_bytes() == (args.vulkan_tree/'src'/name).read_bytes(), name
    stream = 'video_core/renderer_vulkan/vk_stream_buffer.cpp'
    pieces['stream_commit'] = extract(stream, '    offset += size;', '\n}', args.vulkan_tree)
    pieces['stream_wait'] = extract(stream, '    if (!invalidation_mark)', '\n}', args.vulkan_tree)
    pieces['stream_wrap'] = extract(stream, '        invalidation_mark = current_watch_cursor;',
                                    '\n    }', args.vulkan_tree)
    vk = 'citra_libretro/libretro_vk.cpp'
    pieces['vk_copy_wait'] = '#define CHECK_SCANOUT_SUBMIT 1\n' + extract(
        vk, 'bool MasterSemaphoreLibRetro::WaitForCopySubmit(',
        'void MasterSemaphoreLibRetro::Wait(', args.vulkan_tree)
    pieces['vk_copy_finish'] = extract(vk, 'void PresentWindow::FinishPendingCopy()',
                                       'Frame* PresentWindow::GetRenderFrame()', args.vulkan_tree)

    # Exercise the renderer entry point too. Testing BottomTargets alone
    # cannot tell if fixed mode ever supplies its screen addresses.
    vk_transfer = extract('video_core/renderer_vulkan/vk_rasterizer.cpp',
                          '    CITRA_FRAME_DUMP_GPU_TIME(scheduler, "what came before this transfer");',
                          '    if (UseLoopPipelines() && vblanks_since_image != 0) {',
                          args.vulkan_tree).split('\n', 1)[1]
    pieces['vk_screen_probe'] = """
namespace PeelGL {
    static struct { int mode; } dynamicScale;
    static float fixed;
    static float BottomScale() { return dynamicScale.mode ? 1.f : fixed; }
    static bool vert;
    static bool VertMode() { return vert; }
}
static void CheckDisplayTransfer() {
    struct { struct { int framebuffer_config[2]; } regs; } pica{{{7, 9}}};
    struct {
        int calls{};
        void SetScreens(int upper, int lower) {
            assert(upper == 7 && lower == 9);
            ++calls;
        }
    } res_cache;
    struct {
        unsigned GetPhysicalInputAddress() const { return 0x18000000; }
        bool input_linear, dont_swizzle;
    } config{};
    struct {
        int calls{};
        bool texture{};
        void copied(unsigned from, bool to_texture) {
            assert(from == 0x18000000);
            texture = to_texture;
            ++calls;
        }
    } compose;
    auto transfer = [&] {
""" + vk_transfer + """
    };
    transfer();
    assert(res_cache.calls == 0);
    PeelGL::fixed = 1.f;
    transfer();
    assert(res_cache.calls == 1);
    PeelGL::fixed = 0.f;
    PeelGL::dynamicScale.mode = 2;
    transfer();
    assert(res_cache.calls == 2 && compose.calls == 0);

    // Vert+ needs the screen addresses at the native bottom size too, once for each transfer.
    PeelGL::vert = true;
    transfer();
    assert(res_cache.calls == 3 && compose.calls == 1 && !compose.texture);
    PeelGL::dynamicScale.mode = 0;
    config.dont_swizzle = true;
    transfer();
    assert(res_cache.calls == 4 && compose.calls == 2 && compose.texture);
    config.input_linear = true;
    transfer();
    assert(res_cache.calls == 5 && compose.calls == 3 && !compose.texture);
    PeelGL::vert = false;
    std::cout << "PASS Vulkan display transfer screen tracking in fixed, automatic and Vert+ modes\\n";
}
"""
    vk_guard = extract('video_core/renderer_vulkan/vk_rasterizer.cpp',
                       '        using Stage = Pica::TexturingRegs::TevStageConfig;',
                       '        if (!texture.enabled || unused_depth)', args.vulkan_tree)
    pieces['vk_depth_check'] = """
        const auto vk_unused = [&] {
""" + vk_guard + """
            return unused_depth;
        };
        assert(vk_unused() == unused_depth);
"""
template = Path(__file__).with_name('core-probe.cpp.in').read_text()
for key, value in pieces.items():
    assert template.count('@'+key+'@') == 1
    template = template.replace('@'+key+'@', value)

with tempfile.TemporaryDirectory() as d:
    target = Path(d)
    cpp = target / 'probe.cpp'
    cpp.write_text(template)
    prefix = 'aarch64-linux-gnu-' if args.arm_zstd else ''
    opts = ['-O2', '-I'+str(root/'src'), '-I'+str(seek), '-I'+str(zstd/'lib'),
            '-I'+str(zstd/'lib/common')]
    objects = []
    for stem in ['zstdseek_compress', 'zstdseek_decompress']:
        obj = target / (stem+'.o')
        subprocess.run([prefix+'gcc', *opts, '-c', seek/(stem+'.c'), '-o', obj], check=True)
        objects.append(obj)
    libs = ['-static', args.arm_zstd] if args.arm_zstd else ['-Wl,-Bstatic', '-lzstd', '-Wl,-Bdynamic']
    subprocess.run([prefix+'g++', '-std=c++20', '-pthread', *opts, cpp, root/'src/core/hle/romfs.cpp', *objects,
                    *libs, '-o', args.output], check=True)
