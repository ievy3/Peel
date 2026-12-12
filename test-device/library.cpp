// The picker owns both panels only until a selection is made. Launching Peel
// replaces this process so the library, fonts and panel buffers leave RAM.
#include "src/input.h"
#include "src/kms.h"
#include "rnds/RndsRaster.h"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <png.h>
#include <poll.h>
#include <stdexcept>
#include <strings.h>
#include <unistd.h>

namespace fs = std::filesystem;
using std::string;
using std::vector;
using banana::Key;
using banana::InputEvent;

struct Item {
    fs::path file;
    string title, source;
};

struct Labels {
    string library, test, bundled, hint, controls;
};

static Labels language() {
    std::ifstream f("/data/banana/settings.conf");
    string line, lang;
    while (std::getline(f, line)) {
        line.erase(std::remove_if(line.begin(), line.end(), [](char c) {
            return c == ' ' || c == '\t' || c == '"' || c == '\r' || c == '\'';
        }), line.end());
        if (line.rfind("language=", 0) == 0) lang = line.substr(9);
    }
    if (lang == "ko") return {"게임 목록", "화면 및 입력 테스트", "내장 홈브루",
        "SD 카드의 roms/3ds 폴더에 게임을 넣어 주세요.", "B  뒤로       L / R  페이지       A  실행"};
    if (lang == "zh-cn") return {"游戏库", "屏幕和按键测试", "内置自制程序",
        "请将游戏放入 SD 卡的 roms/3ds 文件夹。", "B  返回       L / R  翻页       A  启动"};
    if (lang == "zh-hant") return {"遊戲庫", "螢幕和按鍵測試", "內建自製程式",
        "請將遊戲放入 SD 卡的 roms/3ds 資料夾。", "B  返回       L / R  翻頁       A  啟動"};
    return {"Library", "Display & input test", "Built-in homebrew",
        "Add games to roms/3ds on either SD card.", "B  Back       L / R  Page       A  Launch"};
}

static void scan(vector<Item>& games, const fs::path& root, const string& card) {
    std::error_code ec;
    fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
    for (; it != end; it.increment(ec)) {
        auto p = it->path();
        if (p.filename().string().front() == '.' || it->is_symlink(ec) || it.depth() >= 8) {
            it.disable_recursion_pending();
            continue;
        }
        if (!it->is_regular_file(ec)) continue;
        string ext = p.extension();
        for (auto e : {".3ds", ".cci", ".cxi", ".3dsx", ".zcci"}) {
            if (strcasecmp(ext.c_str(), e)) continue;
            games.push_back({p, p.stem(), card + "  /  " + p.lexically_relative(root).string()});
            break;
        }
    }
}

static vector<Item> library(const Labels& words) {
    vector<Item> items;
    const fs::path main = "/data/roms";
    scan(items, main / "3ds", "SD 1");
    std::ifstream sd("/run/banana/sd2/roms");
    string second;
    std::error_code ec;
    if (std::getline(sd, second) && fs::path(second).is_absolute() && !fs::equivalent(main, second, ec))
        scan(items, fs::path(second) / "3ds", "SD 2");
    std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
        int cmp = strcasecmp(a.title.c_str(), b.title.c_str());
        return cmp ? cmp < 0 : a.file < b.file;
    });
    items.push_back({fs::absolute("probe.3dsx"), words.test, words.bundled});
    return items;
}

static rnds::Bitmap icon(int size) {
    png_image png{};
    png.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_file(&png, "icon.png")) return {};
    png.format = PNG_FORMAT_RGBA;
    rnds::Bitmap image;
    if (png.width == 32 && png.height == 32) {
        image.w = image.h = 32;
        image.px.resize(PNG_IMAGE_SIZE(png));
        if (!png_image_finish_read(&png, nullptr, image.px.data(), 0, nullptr)) image = {};
    }
    png_image_free(&png);
    return image.empty() ? image : rnds::resizeNearest(image, size, size);
}

constexpr int rows = 6;
constexpr uint32_t gold = 0xf6b829, paper = 0xf9f5ec, muted = 0xb5b4bd, ink = 0x121215;

struct View {
    int w, h;
    float scale;
    std::shared_ptr<rnds::Font> font;
    rnds::Bitmap logo;
    vector<uint32_t> panels[2];
    int px(int value) const { return int(value * scale + .5f); }

    View(int width, int height) : w(width), h(height), scale(width / 640.f),
        font(rnds::Font::load("/usr/share/banana/banana/fonts/Inter-SemiBold.ttf")), logo(icon(px(96))) {
        if (!font) throw std::runtime_error("Inter font unavailable");
        rnds::setFallbackFont(rnds::Font::load(
            "/usr/share/banana/rnds/fonts/fusion-pixel-12px-proportional-zh_hans.ttf"), 12, scale);
        for (auto& p : panels) p.resize(w * h);
    }

    void draw(int screen, const rnds::Bitmap& b, int x, int y, uint32_t tint = 0) {
        for (int j = 0; j < b.h; ++j) {
            if (y + j < 0 || y + j >= h) continue;
            for (int i = 0; i < b.w; ++i) {
                if (x + i < 0 || x + i >= w) continue;
                auto& dst = panels[screen][(y+j)*w + x+i];
                auto p = &b.px[(j*b.w+i) * (b.alpha ? 1 : 4)];
                uint32_t alpha = b.alpha ? p[0] : p[3];
                uint32_t src = b.alpha ? tint : (p[0]<<16 | p[1]<<8 | p[2]);
                if (alpha == 255) dst = src;
                else if (alpha) {
                    uint32_t out = 0;
                    for (int shift : {0, 8, 16})
                        out |= ((((src>>shift)&255)*alpha + ((dst>>shift)&255)*(255-alpha))/255) << shift;
                    dst = out;
                }
            }
        }
    }

    void label(int screen, const string& str, int x, int y, int size, uint32_t color, int width, bool center=false) {
        rnds::TextStyle style{font, float(px(size))};
        auto line = rnds::layoutEllipsis(rnds::utf8to32(str), style, px(width));
        auto text = rnds::renderLine(line, style, 1, font->ascent(style.size));
        int left = center ? int((w-line.width)/2) : px(x);
        draw(screen, text.bmp, left-text.padX, px(y)-text.padY, color);
    }

    void render(const Labels& words, const vector<Item>& items, int selected) {
        for (auto& p : panels) std::fill(p.begin(), p.end(), ink);
        auto& game = items[selected];
        label(0, "Peel 3DS", 28, 20, 21, gold, 300);
        label(0, "r20", 576, 22, 18, muted, 60);
        draw(0, logo, (w-logo.w)/2, px(95));
        label(0, game.title, 0, 219, 32, paper, 576, true);
        label(0, game.source, 0, 272, 18, gold, 578, true);
        label(0, items.size()==1 ? words.hint : "Nintendo 3DS", 0, 395, 19, muted, 600, true);
        label(1, words.library, 26, 19, 23, paper, 370);
        label(1, std::to_string(selected+1) + " / " + std::to_string(items.size()), 490, 22, 18, muted, 135);
        auto row = rnds::paintMask(px(596), px(52), px(12));
        int start = selected / rows * rows;
        for (int i = start; i < std::min(start + rows, int(items.size())); ++i) {
            const bool chosen = i == selected;
            int y = 66 + (i-start)*60;
            draw(1, row, px(22), px(y), chosen ? gold : 0x222328);
            label(1, items[i].title, 42, y+12, 21, chosen ? ink : paper, 463);
            label(1, items[i].file.extension().string().substr(1), 531, y+15, 16, chosen ? ink : muted, 79);
        }
        label(1, words.controls, 0, 438, 18, paper, 600, true);
    }
};

static string env(const char* name, const char* fallback) {
    const char* value = getenv(name);
    return value && *value ? value : fallback;
}

static fs::path choose() {
    auto words = language();
    auto items = library(words);
    banana::Display display;
    string error;
    if (!display.open(env("BANANA_TOP", "DSI-2"), error)) throw std::runtime_error(error);
    View view(display.width(), display.height());
    banana::Input input;
    auto open = [&] { input.open(env("BANANA_TOUCH", "fe5e0000.i2c"), view.w, view.h); };
    open();
    int selected = 0, count = int(items.size());
    bool redraw = true, launch = false, back = false;
    while (!launch && !back) {
        if (redraw && !display.flipPending()) {
            view.render(words, items, selected);
            const uint32_t* screens[] = {view.panels[0].data(), view.panels[1].data()};
            banana::Damage full{0,0,view.w,view.h};
            banana::Damage damage[] = {full,full};
            if (!display.present(screens, damage)) throw std::runtime_error("Display update failed");
            fprintf(stderr, "Library: %d games, selected %d\n", count-1, selected+1);
            redraw = false;
        }
        int fds[32];
        int n = input.fds(fds, 32);
        pollfd events[33] = {{display.pollFd(), POLLIN, 0}};
        for (int i=0; i<n; ++i) events[i+1] = {fds[i], POLLIN, 0};
        if (poll(events, n+1, -1) < 0) {
            if (errno == EINTR) continue;
            throw std::runtime_error("Input polling failed");
        }
        if (events[0].revents & POLLIN) display.handleEvents();
        for (int i=0; i<n; ++i) {
            if (!events[i+1].revents) continue;
            input.read(fds[i], [&](const InputEvent& e) {
                if (launch || back || e.type != InputEvent::PRESS) return;
                int before = selected;
                switch (e.key) {
                    case Key::UP: selected = (selected+count-1)%count; break;
                    case Key::DOWN: selected = (selected+1)%count; break;
                    case Key::L: case Key::LEFT: selected = std::max(0,selected-rows); break;
                    case Key::R: case Key::RIGHT: selected = std::min(count-1,selected+rows); break;
                    case Key::A: case Key::START: launch = true; break;
                    case Key::B: back = true; break;
                    default: break;
                }
                redraw |= selected != before;
            });
        }
        if (input.rescanDue()) open();
    }
    return back ? fs::path{} : items[selected].file;
}

int main() try {
    auto file = choose();
    if (file.empty()) return 0;
    fprintf(stderr, "Launching %s\n", file.c_str());
    execl("/bin/sh", "sh", "./run-peel", file.c_str(), (char*)nullptr);
    perror("run-peel");
    return 1;
} catch (const std::exception& e) {
    fprintf(stderr, "Peel library: %s\n", e.what());
    return 1;
}
