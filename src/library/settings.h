#pragma once
#include "include/peel_paths.h"
#include <array>
#include <fcntl.h>
#include <map>
#include <sstream>
#include <utility>
#include "graphics.h"
#include "play-card/mii-profiles.h"
#include "play-card/display-pages.h"
#include "play-card/fit-help.h"
#include "play-card/setting-guide.h"

namespace peel {
using namespace std;
namespace fs = std::filesystem;
enum Language { EN, KO, CN, TW };
struct Text {
    const char *en, *ko, *cn, *tw;
    const char* get(Language lang) const {
        return lang == KO ? ko : lang == CN ? cn : lang == TW ? tw : en;
    }
};
struct Choice {
    string value;
    Text title;
    explicit Choice(const char* value, const char* label) : value(value), title{label,label,label,label} {}
    Choice(const char* value, Text title) : value(value), title(title) {}
};
struct Setting {
    string key;
    Text name, help;
    vector<Choice> choices;
    int initial;
};

inline const Choice off{"off", {"Off","끔","关","關"}}, on{"on", {"On","켬","开","開"}};
inline const array<Setting,DISPLAY_END> options{{
    {"peel_resolution", {"Internal resolution","내부 해상도","内部分辨率","內部解析度"},
     {"Higher scales draw more detail but need more GPU time.","배율이 높을수록 선명해지지만 속도가 느려질 수 있습니다.","倍率越高，画面越清晰，但可能降低速度。","倍率越高，畫面越清晰，但可能降低速度。"},
     {Choice("0.75","0.75×"), Choice("1","1×"), Choice("1.25","1.25×"), Choice("1.5","1.5×"), Choice("1.75","1.75×"), Choice("2","2×")
#if PEEL_MAX_SCALE >= 3
      ,Choice("3","3×")
#endif
#if PEEL_MAX_SCALE >= 6
      ,Choice("4","4×"), Choice("5","5×"), Choice("6","6×")
#endif
     }, 1},
    {"peel_screen_fit", {"Top screen fit","상단 화면 맞춤","上屏显示","上螢幕顯示"},
     {"Changes the shape of the top image. F + L3 cycles it in game.","위 화면에 맞추는 방식입니다. 게임 중에는 F + L3로 바꿉니다.","仅调整上屏画面。游戏中按 F + L3 切换。","只調整上螢幕畫面。遊戲中按 F + L3 切換。"},
     {{"aspect",{"Keep aspect","비율 유지","保持比例","保持比例"}}, {"stretch",{"Stretch","늘리기","拉伸","拉伸"}},
      {"crop",{"Crop sides","좌우 자르기","裁切两侧","裁切兩側"}}, {"half",{"Half-way","중간","折中","折衷"}}, Choice("16:10","16:10")}, 0},
    {"peel_upscaling", {"Upscaling","업스케일링","画面放大","畫面放大"},
     {"SGSR enlarges the finished image. Try it with 1× resolution.","렌더링한 화면을 확대합니다. 1배 해상도와 함께 써 보세요.","SGSR 放大渲染后的画面。可搭配 1 倍分辨率。","SGSR 放大算繪後的畫面。可搭配 1 倍解析度。"},
     {off,Choice("sgsr1","SGSR 1"),Choice("sgsr1_edge","SGSR 1 Edge")}, 0},
    {"peel_frameskip", {"Auto frame skip","자동 프레임 건너뛰기","自动跳帧","自動跳幀"},
     {"Skips some frames when a game falls behind.","게임이 느려지면 일부 화면을 건너뜁니다.","游戏变慢时跳过部分画面。","遊戲變慢時跳過部分畫面。"}, {off,on}, 1},
    {"peel_fps", {"FPS counter","FPS 표시","显示帧率","顯示幀率"},
     {"Game FPS and emulation speed (EMU). 100% is normal speed. Toggle with F + Y.","게임 FPS와 에뮬레이션 속도(EMU)를 표시합니다. 100%가 정상 속도입니다. F + Y로 켜고 끕니다.","显示游戏帧率和模拟速度 (EMU)。100% 为正常速度。按 F + Y 开关。","顯示遊戲幀率和模擬速度 (EMU)。100% 為正常速度。按 F + Y 開關。"},
     {off,on,Choice("temp","FPS + °C"),{"detail",{"Detailed","상세","详细","詳細"}}}, 0},
    {"peel_sharpness", {"SGSR sharpness","SGSR 선명도","SGSR 锐度","SGSR 銳利度"},
     {"Only applies when SGSR upscaling is on.","SGSR 업스케일링을 켰을 때만 적용됩니다.","仅在开启 SGSR 时生效。","只在開啟 SGSR 時生效。"},
     {Choice("50","50%"),Choice("100","100%"),Choice("150","150%"),Choice("200","200%")},1},
    {"peel_texture_sampling", {"Texture sampling","텍스처 필터링","纹理采样","紋理取樣"},
     {"Nearest keeps pixel edges sharp. Linear smooths them.","최근접은 픽셀 경계를 살리고 선형은 부드럽게 만듭니다.","最近邻保留像素边缘，线性使画面更平滑。","最近鄰保留像素邊緣，線性使畫面更平滑。"},
     {{"GameControlled",{"Game default","게임 기본값","游戏默认","遊戲預設"}},{"NearestNeighbor",{"Nearest","최근접","最近邻","最近鄰"}},{"Linear",{"Linear","선형","线性","線性"}}},0},
    {"peel_render_pace", {"30 FPS pacing","30 FPS 렌더링","30 FPS 节奏","30 FPS 節奏"},
     {"Auto adjusts drawing for 30 FPS games. Avoid Half rate for 60 FPS games.","자동은 30 FPS 게임의 렌더링 간격을 조절합니다. 60 FPS 게임에는 절반 고정을 피하세요.","自动调整 30 FPS 游戏的绘制间隔。60 FPS 游戏请勿固定减半。","自動調整 30 FPS 遊戲的繪製間隔。60 FPS 遊戲請勿固定減半。"},
     {off,{"auto",{"Auto","자동","自动","自動"}},{"2",{"Half rate","절반 고정","固定减半","固定減半"}}},1},
    {"peel_shader_freeze", {"Shader compilation","셰이더 컴파일","着色器编译","著色器編譯"},
     {"Skipping draws reduces first visits' pauses but some objects may appear late.","일부 그리기를 생략하면 첫 방문 때 덜 멈추지만 물체가 늦게 보일 수 있습니다.","跳过绘制可减少首次卡顿，但物体可能延迟出现。","略過繪製可減少首次停頓，但物件可能較晚出現。"},
     {{"wait",{"Wait","완료까지 대기","等待","等待"}},{"skip",{"Skip draws","일부 생략","跳过绘制","略過繪製"}}},0},
    {"peel_accurate_mul", {"Accurate multiplication","정밀 곱셈","精确乘法","精確乘法"},
     {"Turning this off can improve speed but may distort graphics. Changes rebuild shaders.","끄면 빨라질 수 있지만 화면이 깨질 수 있습니다. 변경 시 셰이더를 다시 만듭니다.","关闭可能提速但会导致画面异常。切换后需重建着色器。","關閉可能提速但會導致畫面異常。切換後需重建著色器。"}, {off,on},0},
    {"peel_shader_cache", {"Shader cache limit","셰이더 캐시 한도","着色器缓存上限","著色器快取上限"},
     {"Limits the shared driver cache on the SD card for this session.","SD 카드의 셰이더 캐시 용량을 제한합니다. 모든 게임이 이 캐시를 공유합니다.","本次运行使用的 SD 卡共享驱动缓存上限。","本次執行使用的 SD 卡共用驅動快取上限。"},
     {Choice("512M","512 MB"),Choice("1G","1 GB"),Choice("2G","2 GB")},2},
    // run-peel reads this key for the pause menu. Erasing it inherits BananaOS.
    {"language", {"Interface language","인터페이스 언어","界面语言","介面語言"},
     {"Changes the Peel library and pause menu. Game language is set separately below.","Peel 게임 목록과 일시정지 메뉴에 적용됩니다. 게임 언어는 아래에서 따로 설정하세요.","更改 Peel 游戏库和暂停菜单的语言。游戏语言可在下方单独设置。","變更 Peel 遊戲庫和暫停選單的語言。遊戲語言可在下方單獨設定。"},
     {{"system",{"System Default","시스템 기본값","跟随系统","跟隨系統"}},Choice("en","English"),Choice("ko","한국어"),Choice("zh-cn","简体中文"),Choice("zh-hant","繁體中文")},0},
    {"peel_theme",{"Theme","테마","主题","主題"},
     {"Changes the library and pause menu. Game colors stay the same.","라이브러리와 일시정지 메뉴에만 적용됩니다. 게임 화면 색상은 유지됩니다.","更改游戏库和暂停菜单的配色，游戏画面保持原样。","變更遊戲庫和暫停選單的配色，遊戲畫面保持原樣。"},
     {{"dark",{"Dark","다크","深色","深色"}},{"light",{"Light","라이트","浅色","淺色"}}},0},
    {"peel_language", {"3DS language","3DS 언어","3DS 语言","3DS 語言"},
     {"Relaunch to use this language. Some games keep a separate language setting.","다시 실행하면 적용됩니다. 게임 자체의 언어 설정도 확인하세요.","重新启动游戏后生效。部分游戏有独立的语言设置。","重新啟動遊戲後生效。部分遊戲有獨立的語言設定。"},
     {Choice("English","English"),Choice("Korean","한국어"),Choice("Japanese","日本語"),Choice("French","Français"),Choice("German","Deutsch"),Choice("Italian","Italiano"),Choice("Spanish","Español"),Choice("Dutch","Nederlands"),Choice("Portuguese","Português"),Choice("Russian","Русский"),Choice("Traditional Chinese","繁體中文"),Choice("Simplified Chinese","简体中文")},0},
    {"peel_region", {"3DS region","3DS 지역","3DS 地区","3DS 地區"},
     {"Leave on Auto unless a game needs a specific region.","특정 지역이 필요한 게임에서만 변경하세요.","通常使用自动，除非游戏要求特定地区。","通常使用自動，除非遊戲要求特定地區。"},
     {{"Auto",{"Auto","자동","自动","自動"}},{"Japan",{"Japan","일본","日本","日本"}},{"USA",{"USA","미국","美国","美國"}},{"Europe",{"Europe","유럽","欧洲","歐洲"}},{"Australia",{"Australia","호주","澳大利亚","澳洲"}},{"China",{"China","중국","中国","中國"}},{"Korea",{"Korea","한국","韩国","韓國"}},{"Taiwan",{"Taiwan","대만","台湾","臺灣"}}},0},
    {"peel_model", {"Console model","본체 모델","主机型号","主機型號"},
     {"Some titles require a New 3DS.","일부 게임은 New 3DS가 필요합니다.","部分游戏需要 New 3DS。","部分遊戲需要 New 3DS。"},
     {Choice("new","New 3DS"),Choice("old","Original 3DS")},0},
    {"peel_cpu_clock", {"Emulated CPU clock","에뮬레이션 CPU 클럭","模拟 CPU 频率","模擬 CPU 時脈"},
     {"Changes the virtual 3DS clock. Lower values can affect timing.","가상 3DS의 CPU 클럭입니다. 낮추면 게임 타이밍이 달라질 수 있습니다.","降低虚拟 3DS 的频率可能影响游戏时序。","降低虛擬 3DS 的時脈可能影響遊戲時序。"},
     {Choice("50","50%"),Choice("75","75%"),Choice("100","100%"),Choice("125","125%"),Choice("150","150%")},2},
    {"peel_menu_trim", {"Reclaim menu memory","메뉴 메모리 회수","回收菜单内存","回收選單記憶體"},
     {"For BananaOS 0.7.0 to 0.8.1 on RG DS Plus. BananaOS 0.8.3 and later free this memory themselves.","RG DS Plus의 BananaOS 0.7.0~0.8.1에서 씁니다. 0.8.3부터는 시스템이 직접 회수합니다.","用于 RG DS Plus 的 BananaOS 0.7.0 至 0.8.1。从 0.8.3 起由系统自行回收。","用於 RG DS Plus 的 BananaOS 0.7.0 至 0.8.1。從 0.8.3 起由系統自行回收。"},
     {off,on},1},
    {"peel_right_stick", {"Right stick","오른쪽 스틱","右摇杆","右搖桿"},
     {"On Plus, connect a controller with a right stick before launch. Direct touch always works.","Plus에서는 실행 전에 오른쪽 스틱이 있는 패드를 연결하세요. 꺼도 화면 터치는 됩니다.","Plus 需在启动前连接带右摇杆的手柄。关闭后仍可触屏。","Plus 需在啟動前連接帶右搖桿的控制器。關閉後仍可觸控。"},
     {{"c_stick_and_touchscreen",{"Both","둘 다","两者","兩者"}},{"touchscreen_pointer",{"Touch pointer","터치 포인터","触控指针","觸控游標"}},Choice("c_stick","C-Stick"),off},2},
    {"peel_deadzone", {"Stick dead zone","스틱 데드존","摇杆死区","搖桿死區"},
     {"Increase to reduce drift on either stick. Set 0% to pass through small movements.","양쪽 스틱의 쏠림을 줄입니다. 0%로 설정하면 작은 움직임도 전달합니다.","增大数值可减少左右摇杆漂移。设为 0% 可保留细微移动。","調高數值可減少左右搖桿漂移。設為 0% 可保留細微移動。"},
     {Choice("0","0%"),Choice("5","5%"),Choice("10","10%"),Choice("15","15%"),Choice("20","20%"),Choice("25","25%"),Choice("30","30%"),Choice("35","35%")},3},
    {"peel_mic", {"Microphone","마이크","麦克风","麥克風"},
     {"Noise simulates blowing into the microphone.","잡음으로 마이크에 바람을 부는 동작을 흉내 냅니다.","使用噪声模拟向麦克风吹气。","使用雜訊模擬向麥克風吹氣。"},
     {{"none",off.title},{"static_noise",{"Noise","잡음","噪声","雜訊"}}},0},
    {"peel_ff_limit",{"Fast-forward limit","빨리 감기 배속","快进上限","快轉上限"},
     {"F + R2 toggles fast-forward. Actual speed depends on the game.","F + R2로 빨리 감기를 켭니다. 실제 배속은 게임마다 다릅니다.","F + R2 开关快进，实际速度取决于游戏。","F + R2 開關快轉，實際速度取決於遊戲。"},
     {Choice("1.5","1.5×"),Choice("2","2×"),Choice("3","3×"),Choice("4","4×"),{"unlimited",{"Unlimited","무제한","无限制","無限制"}}},1},
    {"peel_ff_audio",{"Fast-forward audio","빨리 감기 소리","快进音频","快轉音訊"},
     {"Experimental. Normal speed may skip or delay dialogue. Restart the game.",
      "실험 기능입니다. 대사가 늦거나 생략될 수 있어요. 게임을 다시 실행하세요.",
      "实验功能。正常速度可能延迟或跳过对白。重启游戏后生效。","實驗功能。正常速度可能延遲或略過對話。重啟遊戲後生效。"},
     {{"game",{"Game speed","게임 속도","游戏速度","遊戲速度"}},{"normal",{"Normal speed","일반 속도","正常速度","正常速度"}}},0},
    {"peel_r2_tilt",{"Tilt button","기울이기 버튼","倾斜按键","傾斜按鍵"},
     {"Hold it and move the left stick to tilt. Let go to level. Overrides the button mapping. R3 needs a second stick.",
      "누른 채 왼쪽 스틱으로 기울이고, 놓으면 수평으로 돌아옵니다. 버튼 할당보다 우선합니다. R3는 오른쪽 스틱이 필요합니다.",
      "按住并移动左摇杆来倾斜，松开回正。优先于按键映射。R3 需要右摇杆。",
      "按住並移動左搖桿來傾斜，放開回正。優先於按鍵映射。R3 需要右搖桿。"},
     {off,Choice("on","R2"),Choice("l2","L2"),Choice("l3","L3"),Choice("r3","R3")},0},
    {"PEEL_GL_REACHABLE_VS",{"Reuse shaders","셰이더 재사용","复用着色器","重用著色器"},
     {"Reuse matching vertex shaders to cut compilation. Turn off if models look wrong.",
      "동일하게 작동하는 정점 셰이더를 재사용해 컴파일을 줄입니다. 물체가 깨져 보이면 끄세요.",
      "复用效果相同的顶点着色器，减少编译。模型显示异常时请关闭。",
      "重用效果相同的頂點著色器，減少編譯。模型顯示異常時請關閉。"}, {off,on},1},
    {"PEEL_GL_VERTEX_W",{"Faster depth","깊이 계산 간소화","简化深度计算","簡化深度計算"},
     {"Calculate depth at vertices to reduce GPU work. Turn off if objects overlap incorrectly.",
      "정점에서 깊이를 계산해 GPU 부하를 줄입니다. 물체가 잘못 겹쳐 보이면 끄세요.",
      "在顶点计算深度以降低 GPU 负载。物体遮挡关系异常时请关闭。",
      "在頂點計算深度以降低 GPU 負載。物件遮擋關係異常時請關閉。"}, {off,on},1},
    {"PEEL_BOTTOM_SCALE",{"Bottom resolution","하단 해상도","下屏分辨率","下螢幕解析度"},
     {"Shared Auto limit. A higher per-game bottom minimum takes priority in OpenGL.",
      "자동 배율의 공통 상한입니다. OpenGL에서는 더 높은 게임별 하단 최소 배율이 우선합니다.",
      "自动缩放的共用上限。OpenGL 优先使用更高的游戏下屏最低倍率。",
      "自動縮放的共用上限。OpenGL 優先使用較高的遊戲下螢幕最低倍率。"},
     {{"0",{"Default","기본","默认","預設"}},Choice("0.75","0.75×"),Choice("1","1×"),Choice("1.25","1.25×"),Choice("1.5","1.5×"),Choice("2","2×")},0},
    {"PEEL_GL_BOTTOM_REUSE",{"Reuse bottom","하단 화면 재사용","复用下屏","重用下螢幕"},
     {"Reuse an unchanged bottom image to skip extra GPU work. Turn off if updates freeze.",
      "하단 화면이 그대로면 이전 이미지를 재사용해 GPU 부하를 줄입니다. 화면이 멈추면 끄세요.",
      "下屏画面不变时复用上一帧，降低 GPU 负载。下屏停止刷新时请关闭。",
      "下螢幕畫面不變時重用上一幀，降低 GPU 負載。下螢幕停止更新時請關閉。"}, {off,on},1},
    {"PEEL_GL_METRICS",{"Shader log","셰이더 측정 로그","着色器日志","著色器日誌"},
     {"Log shader waits and bottom reuse to diagnose stutter. Exit normally to save peel-gles.log.",
      "셰이더 대기 시간과 하단 화면 재사용 횟수로 끊김을 진단합니다. 정상 종료하면 peel-gles.log에 기록됩니다.",
      "记录着色器等待时间和下屏复用次数，帮助排查卡顿。正常退出才能保存 peel-gles.log。",
      "記錄著色器等待時間和下螢幕重用次數，協助排查卡頓。正常離開才能儲存 peel-gles.log。"}, {off,on},0},
    {"AZAHAR_GL_HALF_SCALE_TARGETS",{"Half-size 3D scenes","3D 장면 절반 크기","3D 场景减半","3D 場景減半"},
     {"Halve some 3D targets to reduce GPU load. Turn off if text blurs. Relaunch to apply.",
      "일부 3D 장면을 절반 크기로 그려 GPU 부하를 줄입니다. 글자가 흐려지면 끄세요. 재실행 시 적용됩니다.",
      "部分 3D 场景以一半尺寸渲染，降低 GPU 负载。文字模糊时请关闭。重启游戏后生效。",
      "部分 3D 場景以一半尺寸算繪，降低 GPU 負載。文字模糊時請關閉。重啟遊戲後生效。"}, {off,on},0},
    {"peel_gpu_gs",{"Particles on GPU","입자 효과 GPU 처리","GPU 处理粒子","GPU 處理粒子"},
     {"Use the GPU for sprites and particles. Turn off for visual glitches. Restart the game to apply.",
      "스프라이트와 입자 효과를 GPU에서 처리합니다. 화면이 깨지면 끄세요. 게임을 다시 실행하면 적용됩니다.",
      "由 GPU 处理精灵和粒子效果。画面异常时请关闭。重启游戏后生效。",
      "由 GPU 處理精靈和粒子效果。畫面異常時請關閉。重新啟動遊戲後生效。"}, {off,on},1},
    {"mods",{"Game mods","게임별 모드","游戏模组","遊戲模組"},
     {"Pick a mod profile for this game. Turn off if it fails to start.",
      "이 게임에 쓸 모드 프로필을 고릅니다. 실행이 안 되면 끄세요.",
      "为此游戏选择模组配置。游戏无法启动时请关闭。",
      "為此遊戲選擇模組設定。遊戲無法啟動時請關閉。"}, {off},0},
    // Renderer and filter options use settings.conf and per-game profiles.
    {"peel_renderer",{"Graphics API","그래픽 API","图形 API","圖形 API"},
     {"Vulkan needs a compatible driver. Internal resolution caps auto scale. Relaunch to apply.",
      "Vulkan은 호환 드라이버가 필요합니다. 자동 배율은 지정한 내부 해상도까지만 올라갑니다. 재실행 시 적용됩니다.",
      "Vulkan 需要兼容驱动。自动倍率以内部分辨率为上限。重启游戏后生效。",
      "Vulkan 需要相容驅動程式。自動倍率以內部解析度為上限。重新啟動遊戲後生效。"},
     {Choice("opengl","OpenGL"),Choice("vulkan","Vulkan")},0},
    {"peel_screen_filter", {"Screen filter","화면 필터","画面滤镜","畫面濾鏡"},
     {"Soft adds fine lines, Classic a grid, RGB colored stripes. Relaunch to apply.",
      "Soft는 부드러운 선, Classic은 격자, RGB는 색 줄무늬를 더합니다. 다음 실행 시 적용됩니다.",
      "Soft 添加细线，Classic 添加网格，RGB 添加彩色条纹。重启游戏后生效。",
      "Soft 加入細線，Classic 加入格線，RGB 加入彩色條紋。重新啟動遊戲後生效。"},
     {off,Choice("soft","LCD Soft"),Choice("classic","LCD Classic"),Choice("rgb","LCD RGB")},0},
    {"peel_filter_strength", {"Filter strength","필터 강도","滤镜强度","濾鏡強度"},
     {"Blend the LCD pattern with the original image. Relaunch to apply.",
      "LCD 무늬가 진하게 보이는 정도입니다. 다음 실행 시 적용됩니다.",
      "调整 LCD 纹理的浓度。重启游戏后生效。","調整 LCD 紋理的濃度。重新啟動遊戲後生效。"},
     {Choice("25","25%"),Choice("50","50%"),Choice("75","75%"),Choice("100","100%")},1},
    {"peel_filter_screen", {"Apply to","적용 화면","应用屏幕","套用螢幕"},
     {"Filter and color correction follow the game screen when swapped. Relaunch to apply.",
      "화면을 바꿔도 필터와 색감 보정은 선택한 게임 화면을 따라갑니다. 다음 실행 시 적용됩니다.",
      "交换屏幕后，滤镜和校色跟随游戏画面。重启游戏后生效。","交換螢幕後，濾鏡與校色跟隨遊戲畫面。重新啟動遊戲後生效。"},
     {{"both",{"Both","양쪽","双屏","雙螢幕"}},{"top",{"Top","상단","上屏","上螢幕"}},{"bottom",{"Bottom","하단","下屏","下螢幕"}}},0},
    {"peel_color_correction", {"Color correction","색감 보정","色彩校正","色彩校正"},
     {"Slightly soften saturation and warm the colors, even without a filter. Relaunch to apply.",
      "필터를 꺼도 채도를 조금 낮추고 따뜻한 색으로 보정합니다. 다음 실행 시 적용됩니다.",
      "略微降低饱和度并调暖色调，可单独使用。重启游戏后生效。","略微降低飽和度並調暖色調，可單獨使用。重新啟動遊戲後生效。"},
     {off,on},0},
    {"peel_vert_plus", {"4:3 Vert+ (test)","4:3 시야 확장 (실험)","4:3 视野扩展 (实验)","4:3 視野擴展 (實驗)"},
     {"Auto keeps 2D at 5:3. Scenes may stutter at first. Disable widescreen cheats and restart.",
      "자동은 2D에서 5:3을 유지합니다. 처음에는 끊길 수 있습니다. 와이드 치트를 끄고 재실행하세요.",
      "自动模式下 2D 保持 5:3。首次进入场景可能卡顿。请关闭宽屏金手指后重启游戏。",
      "自動模式下 2D 保持 5:3。首次進入場景可能卡頓。請關閉寬螢幕金手指後重新啟動遊戲。"},
     {off,{"auto",{"Auto","자동","自动","自動"}},on},0},
    {"peel_shader_lookahead", {"Prepare shaders early","셰이더 미리 준비","提前准备着色器","提前準備著色器"},
     {"With Skip draws, prepare shaders early. May slow some games. Restart to apply.",
      "일부 생략 모드에서 셰이더를 미리 준비합니다. 느려지면 끄고 게임을 다시 실행하세요.",
      "跳过绘制时提前编译着色器。若游戏变慢，请关闭并重启游戏。",
      "略過繪製時預先編譯著色器。若遊戲變慢，請關閉並重新啟動遊戲。"},
     {off,on},0},
    {"peel_screen_scaling", {"Screen scaling","화면 확대 방식","画面缩放","畫面縮放"},
     {"Nearest keeps pixel edges sharp. Uses more memory. Restart to apply.",
      "최근접은 픽셀 경계를 선명하게 합니다. 메모리를 더 사용하며 재실행 시 적용됩니다.",
      "最近邻保留像素边缘，会使用更多内存。重启游戏后生效。",
      "最近鄰保留像素邊緣，會使用更多記憶體。重啟遊戲後生效。"},
     {{"default",{"Default","기본","默认","預設"}},{"nearest",{"Nearest","최근접","最近邻","最近鄰"}}},0},
    {"peel_low_latency", {"Low latency","저지연 모드","低延迟模式","低延遲模式"},
     {"Reduces the audio queue. Turn off if audio breaks up. Restart to apply.",
      "오디오 대기 시간을 줄입니다. 소리가 끊기면 끄세요. 재실행 시 적용됩니다.",
      "减少音频缓冲。如有断音请关闭。重启游戏后生效。",
      "減少音訊緩衝。如有斷音請關閉。重啟遊戲後生效。"},
     {off,on},0},
    {"peel_vulkan_driver", {"Vulkan driver","Vulkan 드라이버","Vulkan 驱动","Vulkan 驅動程式"},
     {"Speed can differ by game with each driver. MaliSX2 is an open test driver. Vulkan only. Relaunch to apply.",
      "드라이버마다 게임 성능이 다를 수 있습니다. MaliSX2는 시험용입니다. Vulkan 전용, 재실행 시 적용됩니다.",
      "不同驱动的游戏性能可能有差异。MaliSX2 是测试用开源驱动。仅用于 Vulkan，重启游戏后生效。",
      "不同驅動程式的遊戲效能可能有差異。MaliSX2 是測試用開源驅動程式。僅用於 Vulkan，重啟遊戲後生效。"},
     {Choice("arm","Arm"),{"malisx2",{"MaliSX2 (test)","MaliSX2 (시험)","MaliSX2 (测试)","MaliSX2 (測試)"}}},0},
    {"peel_3d_slider", {"3D slider at 1%","3D 슬라이더 1%","3D 滑块 1%","3D 滑桿 1%"},
     {"Some games draw less with 3D slightly on. The picture stays flat. Others may slow down.",
      "3D를 살짝 켜면 덜 그리는 게임이 있습니다. 화면은 평면 그대로이며 다른 게임은 느려질 수 있습니다.",
      "部分游戏微开 3D 时绘制更少，画面仍为平面。其他游戏可能变慢。",
      "部分遊戲微開 3D 時繪製更少，畫面仍為平面。其他遊戲可能變慢。"},
     {off,on},0},
    {"peel_gpu_timing", {"3DS GPU timing","3DS GPU 시간 재현","3DS GPU 时序","3DS GPU 時序"},
     {"Waits as long as a 3DS GPU would. Can steady games that set their own pace.",
      "3DS GPU가 걸렸을 시간만큼 기다립니다. 스스로 속도를 맞추는 게임이 고르게 돌 수 있습니다.",
      "按 3DS GPU 的耗时等待，可让自行控制节奏的游戏更平稳。",
      "依 3DS GPU 的耗時等待，可讓自行控制節奏的遊戲更平穩。"},
     {off,on},0},
#ifdef PEEL_IDLE_HEADER
    {"peel_idle_dim", {"Dim bottom screen","하단 화면 자동 어둡게","下屏自动变暗","下螢幕自動變暗"},
     {"Dims the bottom screen without input. Any input lights it again. Restart to apply.",
      "조작이 없으면 아래 화면을 어둡게 합니다. 누르면 돌아옵니다. 재실행 시 적용됩니다.",
      "无操作时调暗下屏，操作后恢复。重启游戏后生效。",
      "無操作時調暗下螢幕，操作後恢復。重啟遊戲後生效。"},
     {off,{"30",{"30 sec","30초","30 秒","30 秒"}},{"60",{"1 min","1분","1 分钟","1 分鐘"}},{"180",{"3 min","3분","3 分钟","3 分鐘"}}},2},
#endif
}};

// Logical 640 x 480 coordinates shared by drawing and touch handling.
struct SettingsLayout {
    static constexpr int back=22, side=110, gap=8, reset=640-back-side;
    static constexpr int center=back+side+gap, span=reset-gap-center;
    static constexpr int half=(span-gap)/2, credits=center+half+gap;
    static constexpr int top=424, height=46, list=100, scope=328;
    static constexpr int rowGap=7, footerGap=9;
    static constexpr int pageRows=8;  // Rows per page when the System list is split.
    static constexpr int pitch(int rows) {
        return std::min(63,(top-list-footerGap+rowGap)/rows);
    }
    static bool hit(int x,int left,int width) { return x>=left && x<left+width; }
};
// Legacy storage boundaries. Visible order lives in display-pages.h.
inline constexpr int sections[]={0,5,11,18,24,DISPLAY_END};
inline constexpr int graphicsRow=sections[4], gpuRow=graphicsRow+graphics::Shared::mods, modRow=gpuRow+1, rendererRow=modRow+1;
inline constexpr int halfRow=graphicsRow+graphics::Shared::halfScale;
inline bool gameGraphics(int i) { return i==halfRow || i==gpuRow; }
// Rows without a per-game value of their own in settings.conf style
inline bool sharedGraphics(int i) { return i>=graphicsRow && i<=modRow && !gameGraphics(i); }
// Written by run-peel when Vulkan showed no picture. Choosing Vulkan again tries again.
inline const fs::path rendererMark=PEEL_DATA_ROOT "/vulkan-failed";
// The same for the MaliSX2 driver alone. Games stay on Vulkan with Arm's driver then.
inline const fs::path driverMark=PEEL_DATA_ROOT "/malisx2-failed";
inline constexpr int interfaceRow=sections[2], themeRow=interfaceRow+1, stickRow=sections[3];
inline constexpr int languageRow=themeRow+1, regionRow=languageRow+1;
inline bool consoleLocale(int i) {return i==languageRow || i==regionRow;}
inline bool globalOnly(int i) { return i==interfaceRow || i==themeRow; }
static_assert(sections[5]==int(options.size()));
static_assert(graphicsRow==DISPLAY_GRAPHICS_FIRST && modRow==DISPLAY_MODS && rendererRow==DISPLAY_API);
// Navigation order is independent of the stored option ranges.
inline constexpr int settingsOrder[DISPLAY_TABS]={
    DISPLAY_COMMON,DISPLAY_RENDERER,DISPLAY_INPUT,DISPLAY_SYSTEM,DISPLAY_MANAGE
};
inline int settingsTab(int group) {
    if(display_renderer_section(group)>=0)return TAB_GRAPHICS;
    for(int tab=0;tab<DISPLAY_TABS;++tab)if(settingsOrder[tab]==group)return tab;
    return TAB_GENERAL;
}
inline int settingsGroup(int tab) { return settingsOrder[tab]; }
using Values = map<string, string>;
inline string trim(const string& s) {
    auto a=s.find_first_not_of(" \t\r\"'");
    return a==string::npos ? "" : s.substr(a,s.find_last_not_of(" \t\r\"'")-a+1);
}
inline Values read(const fs::path& file) {
    ifstream in(file);
    if (!in && fs::exists(file)) throw runtime_error("Cannot read "+file.string());
    Values values;
    string line;
    while (getline(in,line)) {
        auto eq=line.find('=');
        if (eq==string::npos) continue;
        auto key=trim(line.substr(0,eq));
        if (!key.empty() && key.front()!='#') values[key]=trim(line.substr(eq+1));
    }
    if (in.bad()) throw runtime_error("Read error: "+file.string());
    return values;
}
// A damaged file must not keep the picker from opening. Do not let the
// fallback values become the basis of a write to that file.
inline Values loadOptional(const fs::path& file, bool* readable=nullptr) {
    if(readable)*readable=false;
    try {
        auto values=read(file);
        if(readable)*readable=true;
        return values;
    } catch(const std::exception& ex) {
        std::fprintf(stderr,"Peel: settings unavailable: %s\n",ex.what());
        return {};
    }
}
inline bool unchanged(const fs::path& file,const Values& expected) {
    try {return read(file)==expected;} catch(const std::exception&) {return false;}
}
inline bool save(const fs::path& file, const Values& values) {
    error_code ec;
    fs::create_directories(file.parent_path(),ec);
    if (ec) return false;
    string path=file.string()+".XXXXXX";
    int fd=mkstemp(path.data());
    if (fd<0) return false;
    string contents;
    for (auto& kv:values) contents+=kv.first+" = "+kv.second+"\n";
    bool ok=::write(fd,contents.data(),contents.size())==ssize_t(contents.size()) && fsync(fd)==0;
    if (::close(fd)!=0) ok=false;
    if (ok && ::rename(path.c_str(),file.c_str())==0) return true;
    ::unlink(path.c_str());
    return false;
}

// Hash the card plus relative path, independent of SD2's mount point.
// A game with the same filename in another folder keeps its own profile.
inline fs::path profile(const string& id) {
    uint64_t hash=14695981039346656037ULL;
    for (unsigned char c:id) hash=(hash^c)*1099511628211ULL;
    return fs::path(PEEL_DATA_ROOT "/games")/(to_string(hash)+".conf");
}

// -1 inherits the global GLES flag. Explicit values survive a change of default.
inline int graphicsOverride(const Values& game,int row) {
    auto it=game.find(options[row].key);
    if(it==game.end())return -1;
    return it->second=="on"?1:it->second=="off"?0:-1;
}
// The product code of a game in any region: CTR-x-, three letters of the game and one of the region.
inline bool isCode(const string& code,const char* game) {
    return code.size()==10 && code.compare(0,4,"CTR-")==0 && code[5]=='-' && code.compare(6,3,game)==0;
}
// Luigi's Mansion 2 (Dark Moon) draws its 3D screen at twice the width it shows and the GPU cannot
// keep up. Its product code is CTR-x-AGG plus a letter for the region. Only this game starts with
// half-scale targets on. An explicit choice for the game always wins.
inline bool halfByDefault(const string& code) { return isCode(code,"AGG"); }
// Match the application header, independent of filename and container.
inline bool lookaheadByDefault(uint64_t title) {
    return title==0x000400000011C500ULL;
}
// Settings a game starts with, as measured on RG DS Plus. They stand between the global value and the
// game's own profile, so a choice made for the game always wins. X in the game's settings returns here.
// The value "with-malisx2" means On when the game runs on that driver, and no preset otherwise.
inline Values presetFor(const string& code,uint64_t title) {
    (void)title;
    // The driver when the player chose Vulkan. It never chooses the renderer, which stays OpenGL.
    // Monster Hunter 4 Ultimate (BFG) runs faster with MaliSX2. Pokemon Ultra Moon (A2B) stops less in new scenes.
#if !PEEL_SYSTEM_GPU // Duo Lite has one driver, Android the one of the phone.
    if(isCode(code,"BFG") || isCode(code,"A2B")) return {{"peel_vulkan_driver","malisx2"}};
#endif
    // Luigi's Mansion 2 draws its scene twice with 3D off and once with the slider at 1%. MaliSX2
    // needs that to keep its speed. Arm's driver keeps it either way and starts slower with the slider on.
    if(halfByDefault(code)) return {{"peel_3d_slider","with-malisx2"}};
    return {};
}
// One "key = value" a line, for run-peel and the pause menu.
inline string presetText(const Values& preset) {
    string out;
    for(auto& kv:preset) out+=kv.first+" = "+kv.second+"\n";
    return out;
}
inline Values presetRead(const char* text) {
    Values preset;
    std::istringstream in(text?text:"");
    for(string line;getline(in,line);) {
        auto at=line.find(" = ");
        if(at!=string::npos && at) preset[line.substr(0,at)]=line.substr(at+3);
    }
    return preset;
}
inline const fs::path namesPath=PEEL_DATA_ROOT "/names.conf";
inline string displayName(const Values& names,const string& id) {
    auto i=names.find(id);
    if(i==names.end())return {};
    // Surround the title so the settings reader preserves quotes at both ends.
    const auto& v=i->second;
    if(v.size()<3 || v.front()!='[' || v.back()!=']')return {};
    return v.substr(1,v.size()-2);
}
inline bool saveName(const string& id,string name,bool restore) {
    try {
        if(id.empty())return false;
        auto names=read(namesPath);
        if(restore)names.erase(id);
        else {
            if(name.find_first_of("\r\n")!=string::npos || name.find_first_not_of(" \t")==string::npos)return false;
            name.erase(name.find_last_not_of(" \t")+1);
            name.erase(0,name.find_first_not_of(" \t"));
            names[id]="["+name+"]";
        }
        return save(namesPath,names);
    }catch(...){return false;}
}
inline constexpr Text menuVolumeLabel{"Menu volume","메뉴 음량","菜单音量","選單音量"};
inline constexpr Text menuVolumeHelp{"Library and pause sounds only. Set to 0% to mute.",
    "게임 목록과 일시정지 효과음만 바꿉니다. 0%는 무음입니다.",
    "仅调整游戏库和暂停菜单的音效。0% 为静音。","僅調整遊戲庫和暫停選單的音效。0% 為靜音。"};
inline constexpr Text animationsLabel{"Menu animations","메뉴 애니메이션","菜单动画","選單動畫"};
inline constexpr Text animationsHelp{"Animate menu transitions, tab changes and long titles.",
    "메뉴와 탭 전환 효과, 긴 제목 자동 스크롤을 켜거나 끕니다.",
    "控制菜单和标签页切换动画及长标题自动滚动。","控制選單和分頁切換動畫及長標題自動捲動。"};
inline constexpr Text indicatorLabel{"Volume indicator","게임 중 음량 표시","游戏音量提示","遊戲音量提示"};
inline constexpr Text indicatorHelp{"Show system volume when using the side buttons in game.",
    "게임 중 옆면 음량 버튼을 누르면 시스템 음량을 표시합니다.",
    "游戏中按侧边音量键时显示系统音量。","遊戲中按側邊音量鍵時顯示系統音量。"};
inline constexpr Text screenOffLabel{"Screen off when idle","화면 자동 끄기","闲置时关闭屏幕","閒置時關閉螢幕"};
inline constexpr Text screenOffHelp{"Only the screens go off. The game keeps running.",
    "누르지 않으면 화면만 꺼집니다. 절전이 아니며 게임은 계속됩니다.",
    "仅关闭屏幕，并非休眠，游戏继续运行。","僅關閉螢幕，並非休眠，遊戲繼續執行。"};
inline constexpr int screenOffMinutes[]={0,1,3,5,10,15,30};
inline constexpr Text diagnosticsLabel{"Run diagnostics","실행 진단 기록","运行诊断","執行診斷"};
inline constexpr Text diagnosticsHelp{"Keep local measurements and show automatic diagnoses.",
    "측정값을 기기에 기록하고 추천 화면에 자동 진단을 표시합니다.",
    "在本机记录测量值并显示自动诊断。","在本機記錄測量值並顯示自動診斷。"};
inline constexpr Text achievementsLabel{"Achievements","업적","成就","成就"};
inline constexpr Text achievementsHelp{"Off hides them in the pause menu and stops notices and new unlocks. Unlocked ones are kept.",
    "끄면 일시정지 메뉴에서 숨기고 알림과 달성 기록을 멈춥니다. 이미 달성한 기록은 남습니다.",
    "关闭后在暂停菜单中隐藏，并停止提示和记录。已达成的会保留。","關閉後在暫停選單中隱藏，並停止提示和記錄。已達成的會保留。"};
enum AppRow { AppVolume=1, AppOrder, AppAnimations, AppIndicator, AppScreenOff, AppAchievements, AppDiagnostics, AppMii, AppRows=AppMii };
inline constexpr Text sortLabel{"Library order","게임 목록 정렬","游戏库排序","遊戲庫排序"};
inline constexpr Text sortModes[]={{"Name","이름순","名称","名稱"},{"Recently played","최근 실행순","最近游玩","最近遊玩"},
    {"Play time","플레이 시간순","游戏时长","遊玩時間"}};
enum class LibraryOrder { Name, Recent, Time };
struct Preferences {
    const fs::path defaults=PEEL_DATA_ROOT "/settings.conf";
    // run-peel reads these options before applying BananaOS, global and game settings.
    static Values baseLocale() {
        for (auto file:{PEEL_DATA_ROOT "/core-options.cfg",PEEL_LEGACY_ROOT "/core-options.cfg"}) {
            error_code ec;
            if (!fs::is_regular_file(file,ec) || access(file,R_OK)) continue;
            auto cfg=loadOptional(file);
            return {{"peel_language",cfg["citra_language_value"]},{"peel_region",cfg["citra_region_value"]}};
        }
        return {};
    }
    Values base=baseLocale();
    bool globalReadable=true,gameReadable=true;
    Values system=loadOptional("/data/banana/settings.conf"), global=loadOptional(defaults,&globalReadable), game;
    fs::path path;
    bool local=false, failed=false;
    int row=0;
    int menuVolume() const {
        auto it=global.find("peel_menu_volume");
        if(it!=global.end()){
            const auto& s=it->second;
            if(!s.empty() && s.size()<=3 && s.find_first_not_of("0123456789")==string::npos){
                int n=atoi(s.c_str());
                if(n<=100 && n%5==0)return n;
            }
        }
        return 75;
    }
    LibraryOrder order() const {
        auto it=global.find("peel_library_order");
        if(it!=global.end()){
            if(it->second=="recent")return LibraryOrder::Recent;
            if(it->second=="time")return LibraryOrder::Time;
        }
        return LibraryOrder::Name;
    }
    bool diagnostics() const {
        auto it=global.find("peel_run_diagnostics");
        return it==global.end() || it->second!="off";
    }
    bool indicator() const {
        auto it=global.find("peel_volume_indicator");
        return it==global.end() || it->second!="off";
    }
    bool achievements() const {
        auto it=global.find("peel_achievements");
        return it==global.end() || it->second!="off";
    }
    // Minutes without a press until the panels go off. Absent or unknown = 5, 0 = never.
    int screenOff() const {
        auto it=global.find("peel_screen_off");
        if(it!=global.end()){
            if(it->second=="off")return 0;
            for(int n:screenOffMinutes)if(n && it->second==to_string(n))return n;
        }
        return 5;
    }
    string screenOffValue(Language lang) const {
        int n=screenOff();
        return n?to_string(n)+Text{" min","분"," 分钟"," 分鐘"}.get(lang):string(peel::off.title.get(lang));
    }
    bool animations() const {
        auto it=global.find("peel_menu_animations");
        return it==global.end() || it->second!="off";
    }
    // Built-in cheats (#51): the master switch (absent = on) and the one-time risk notice.
    bool builtinCheats() const {
        auto it=global.find("peel_builtin_cheats");
        return it==global.end() || it->second!="off";
    }
    bool cheatNotice() const {
        auto it=global.find("peel_cheat_notice");
        return it!=global.end() && it->second=="1";
    }
    // An empty value removes the key. Same checked write as changeApp.
    bool changeGlobal(const string& key,const string& value) {
        auto next=global;
        if(value.empty())next.erase(key); else next[key]=value;
        failed=next!=global && (!globalReadable || !unchanged(defaults,global) || !save(defaults,next));
        if(!failed)global.swap(next);
        return !failed;
    }
    bool changeApp(int appRow,int step) {
        if(appRow<1 || appRow>AppRows)return false;
        auto next=global;
        const char* key=appRow==AppDiagnostics?"peel_run_diagnostics":
                        appRow==AppAchievements?"peel_achievements":
                        appRow==AppScreenOff?"peel_screen_off":
                        appRow==AppIndicator?"peel_volume_indicator":appRow==AppAnimations?"peel_menu_animations":
                        appRow==AppOrder?"peel_library_order":"peel_menu_volume";
        if(!step)next.erase(key);
        else if(appRow==AppDiagnostics)next[key]=diagnostics()?"off":"on";
        else if(appRow==AppAchievements)next[key]=achievements()?"off":"on";
        else if(appRow==AppIndicator)next[key]=indicator()?"off":"on";
        else if(appRow==AppScreenOff){
            constexpr int count=sizeof(screenOffMinutes)/sizeof(*screenOffMinutes);
            int i=0;while(screenOffMinutes[i]!=screenOff())i++;
            int n=screenOffMinutes[(i+count+(step>0?1:-1))%count];
            next[key]=n?to_string(n):"off";
        }
        else if(appRow==AppAnimations)next[key]=animations()?"off":"on";
        else if(appRow==AppOrder){
            static const char* modes[]={"name","recent","time"};
            next[key]=modes[(int(order())+step+3)%3];
        }else next[key]=to_string(clamp(menuVolume()+step*5,0,100));
        failed=next!=global && (!globalReadable || !unchanged(defaults,global) || !save(defaults,next));
        if(!failed)global.swap(next);
        return !failed;
    }
    graphics::Shared shared;
    bool gameLookahead=false;
    bool gameCpuGeometry=false;
    Values preset; // Other settings this game starts with.
    bool gameHalf=false; // This game starts with half-scale targets on.
    void prepare(const fs::path& file) {
        std::error_code ec;
        auto dir=fs::is_directory(PEEL_LEGACY_ROOT "/save",ec)?PEEL_LEGACY_ROOT "/save":PEEL_DATA_ROOT "/save";
        uint64_t title=0;
#if !PEEL_TITLE_DEFAULTS
        // Keep explicit profiles, but skip renderer defaults tuned for other hardware.
        if(!file.empty())banana::readProductCode(file,&title);
        gameHalf=gameLookahead=gameCpuGeometry=false;
        preset.clear();
#else
        const string code=file.empty()?string():banana::readProductCode(file,&title);
        gameHalf=halfByDefault(code);
        preset=presetFor(code,title);
        gameLookahead=lookaheadByDefault(title);
        gameCpuGeometry=title==0x0004000000153200ULL;
#endif
        shared.load(dir,title);
        row=0;
        local=failed=false;
    }
    bool customLocale(int i) const {
        if (!consoleLocale(i)) return false;
        const auto& opt=options[i];
        auto it=game.find(opt.key);
        return it!=game.end() && std::any_of(opt.choices.begin(),opt.choices.end(),
            [&](const auto& c){ return it->second==c.value; });
    }
    string launchLocale(Language lang) const {
        auto title=[&](int i){return options[i].choices[index(i,true)].title.get(lang);};
        return string(Text{"Next launch","다음 실행","下次启动","下次啟動"}.get(lang))+
            "   ·   "+title(languageRow)+"   /   "+title(regionRow);
    }
    const char* modHelp(Language lang) const {
        if (shared.profileHeader)
            return Text{"This profile includes exheader.bin. Peel checks the header at launch. Use a patch for your game version.",
                        "실행할 때 이 프로필의 exheader.bin을 검사합니다. 게임 버전에 맞는 패치를 사용하세요.",
                        "启动时会检查此配置的 exheader.bin。请使用与游戏版本匹配的补丁。",
                        "啟動時會檢查此設定的 exheader.bin。請使用與遊戲版本相符的修補檔。"}.get(lang);
        if (shared.profile==".default" || (shared.profile==".off" && shared.legacyHeader))
            return Text{"Legacy looks for code.bps and exheader.bin together in the folder below.",
                        "기존 모드는 아래 폴더에서 code.bps와 exheader.bin을 함께 찾습니다.",
                        "旧版模组从下方目录读取 code.bps 和 exheader.bin。",
                        "舊版模組從下方目錄讀取 code.bps 和 exheader.bin。"}.get(lang);
        return options[modRow].help.get(lang);
    }
    bool hasPreset(int i) const {
        auto it=preset.find(options[i].key);
        return it!=preset.end() && (it->second!="with-malisx2" || usesMaliSX2());
    }
    bool usesMaliSX2() const {
        auto is=[&](const char* key,const char* value) {
            for(int i=0;i<int(options.size());i++)
                if(options[i].key==key) return options[i].choices[index(i,true)].value==value;
            return false;
        };
        return is("peel_renderer","vulkan") && is("peel_vulkan_driver","malisx2");
    }
    bool gameDefault(int i) const {
        if(i==halfRow) return gameHalf;
        if(hasPreset(i)) return true;
        return ((i==DISPLAY_LOOKAHEAD && gameLookahead) || (i==gpuRow && gameCpuGeometry)) &&
               graphicsOverride(global,i)<0 && graphicsOverride(system,i)<0;
    }
    std::string value(int i,Language lang) const {
        if (local && gameDefault(i) && !game.count(options[i].key))
            return string(Text{"Game default","게임 기본값","游戏默认","遊戲預設"}.get(lang))+" · "+options[i].choices[index(i,true)].title.get(lang);
        if (gameGraphics(i) && local && graphicsOverride(game,i)<0)
            return string(Text{"Global","전체","全局","全域"}.get(lang))+" · "+options[i].choices[index(i,false)].title.get(lang);
        if (i!=modRow) return options[i].choices[index(i,local)].title.get(lang);
        if (shared.root.empty()) return "—";
        if (shared.profile==".default") return Text{"Legacy","기존 모드","旧版模组","舊版模組"}.get(lang);
        return shared.profile==".off" ? off.title.get(lang) : shared.profile;
    }
    int section() const {
        if(row>=interfaceRow && row<graphicsRow)return row<stickRow?DISPLAY_SYSTEM:DISPLAY_INPUT;
        return display_group_for_row(row);
    }
    int first(int group) const {
        auto page=display_page(group);
        return page?page->ids[0]:sections[group]+(local && group==DISPLAY_SYSTEM?2:0);
    }
    int visibleCount(int group) const {
        auto page=display_page(group);
        return page?page->count:sections[group+1]-first(group);
    }
    int rowAt(int group,int line) const {
        auto page=display_page(group);
        return page?page->ids[line]:first(group)+line;
    }
    int position() const {
        int group=section();
        return display_page(group)?display_position(group,row):row-first(group);
    }
    int systemExtras() const { return local?2:int(AppRows); }
    bool isMii(int n) const {return n==(local?2:int(AppMii));}
    mii::List miis=mii::profiles();
    string miiValue(const char* key="peel_mii") const {
        if(local && game.count(key))return game.at(key);
        return global.count(key)?global.at(key):"";
    }
    string miiOption(const string& id,Language lang) const {
        if(id.empty() || id=="auto")return Text{"Auto (saved Mii)","자동 (저장된 Mii)","自动 (已保存的 Mii)","自動 (已儲存的 Mii)"}.get(lang);
        if(id=="ask")return Text{"Ask each time","매번 선택","每次询问","每次詢問"}.get(lang);
        for(auto& p:miis)if(p.id==id)return p.name;
        auto name=miiValue("peel_mii_name");
        return name.empty()?Text{"Default","기본","默认","預設"}.get(lang):name;
    }
    string miiLabel(Language lang) const {return miiOption(miiValue(),lang);}
    vector<string> miiChoices() const {
        vector<string> choices={"auto","default","ask"};
        for(auto& p:miis)choices.push_back(p.id);
        return choices;
    }
    void saveMii(string key,string value) {
        auto& layer=local?game:global;
        const auto& target=local?path:defaults;
        auto next=layer;
        if(value.empty())next.erase(key);else next[key]=value;
        failed=next!=layer && (!(local?gameReadable:globalReadable) || target.empty() ||
                               !unchanged(target,layer) || !save(target,next));
        if(!failed)layer.swap(next);
    }
    void changeMii(int step) {
        auto choices=miiChoices();
        auto it=find(choices.begin(),choices.end(),miiValue());
        int i=it==choices.end()?0:int(it-choices.begin());
        saveMii("peel_mii",step?choices[(i+int(choices.size())+step)%choices.size()]:"");
    }
    void nameMii(string name) {
        mii::Record check{};
        if(!name.empty() && (!mii::setName(check,name) || name.find_first_of("\\\"'\r\n")!=string::npos)){
            failed=true;return;
        }
        saveMii("peel_mii_name",name);
    }
    // Too many rows for one screen would squeeze the text, so the list turns pages.
    int systemRows() const { return visibleCount(DISPLAY_SYSTEM)+systemExtras(); }
    bool paged() const { return section()==DISPLAY_SYSTEM && systemRows()>8; }
    int pageStart(int appRow) const {
        return paged()?(position()+appRow)/SettingsLayout::pageRows*SettingsLayout::pageRows:0;
    }
    int pitch() const {
        const int group=section();
        if(paged())return SettingsLayout::pitch(SettingsLayout::pageRows);
        return SettingsLayout::pitch(visibleCount(group)+display_action_count(group)+(group==3?2:group==2?systemExtras():0));
    }
    int rowGap() const { return SettingsLayout::rowGap; }
    bool light() const { return index(themeRow,false)==1; }
    void move(int step) {
        const int n=int(options.size());
        do { row=(row+n+step)%n; } while(local && globalOnly(row));
    }
    void toggleScope() {
        if (sharedGraphics(row)) return;
        local=!local;
        if(local && globalOnly(row)) move(1);
    }
    string interfaceLanguage() const {
        int selected=index(interfaceRow,false);
        if(selected) return options[interfaceRow].choices[selected].value;
        auto it=system.find("language");
        return it==system.end() ? "en" : it->second;
    }

    void open(const string& id) {
        path=profile(id);
        game=loadOptional(path,&gameReadable);
        row=0;
        local=gameHalf=gameLookahead=gameCpuGeometry=false;
        preset.clear();
        failed=!gameReadable || !globalReadable;
    }

    // The launcher reads the same three layers in this order.
    int index(int i, bool includeGame, const Values* skip=nullptr) const {
        if (i==halfRow && includeGame && graphicsOverride(game,i)>=0) return graphicsOverride(game,i);
        if (i==halfRow && includeGame && gameHalf) return 1;
        if (i==modRow) return 0;
        if (i>=graphicsRow && i<gpuRow) return shared.index(i-graphicsRow);
        const auto& o=options[i];
        for (auto layer:{&game,&preset,&global,&system,&base}) {
            if (layer==skip) continue;
            if (layer==&base && !consoleLocale(i)) continue;
            if (globalOnly(i) && layer!=&global) continue;
            if ((layer==&game || layer==&preset) && !includeGame) continue;
            auto it=layer->find(o.key);
            if (it==layer->end()) continue;
            const string wanted=layer==&preset && it->second=="with-malisx2" && usesMaliSX2()?"on":it->second;
            for (size_t j=0;j<o.choices.size();++j)
                if (wanted==o.choices[j].value) return int(j);
            // An unknown value falls through to the layer below, as in run-peel.
        }
        if(i==DISPLAY_LOOKAHEAD && includeGame && gameLookahead) return 1;
        if(i==gpuRow && includeGame && gameCpuGeometry) return 0;
        return o.initial;
    }
    // Why row i has no effect with the other values in force, or BLOCK_NONE.
    int blocked(int i) const {
        auto is=[&](int row,const char* value) {return options[row].choices[index(row,local)].value==value;};
        const bool vulkan=is(rendererRow,"vulkan"), filter=!is(FILTER_MODE,"off");
        if(vulkan && opengl_only_row(i))return BLOCK_OPENGL;
#ifndef PEEL_IDLE_HEADER
        if(i==DISPLAY_VK_DRIVER && !vulkan)return BLOCK_VULKAN;
#endif
        if(i==5 && is(2,"off"))return BLOCK_SGSR;
        if(i==FILTER_STRENGTH && !filter)return BLOCK_FILTER;
        if(i==FILTER_SCREEN && !filter && is(FILTER_COLOR,"off"))return BLOCK_COLOR;
        if(i==DISPLAY_LOOKAHEAD && is(8,"wait"))return BLOCK_SKIP;
        return BLOCK_NONE;
    }
    // Preview the effective API without writing settings or clearing the failed-launch marker.
    bool asksVulkan(int delta) const {
        const auto& choices=options[rendererRow].choices;
        int current=index(rendererRow,local), n=int(choices.size());
        int next=delta ? (current+n+delta)%n : index(rendererRow,local,local?&game:&global);
        return current!=next && choices[next].value=="vulkan";
    }
    void change(int delta) {
        if (gameGraphics(row) && local) {
            auto next=game;
            // Cycle inherit -> on -> off. Reset always restores inheritance.
            int mode=graphicsOverride(game,row);
            int value=delta ? (mode+3-delta)%3 : 2;
            auto& key=options[row].key;
            if(value==2)next.erase(key);
            else next[key]=value?"on":"off";
            failed=next!=game && (!gameReadable || path.empty() || !unchanged(path,game) || !save(path,next));
            if(!failed)game.swap(next);
            return;
        }
        if (row>=graphicsRow && row<=modRow && row!=gpuRow) {
            int n=int(options[row].choices.size());
            int choice=delta ? (index(row,false)+n+delta)%n : options[row].initial;
            failed=!shared.change(row==modRow?graphics::Shared::mods:row-graphicsRow,choice,delta);
            return;
        }
        if (local && globalOnly(row)) return;
        auto& layer=local ? game : global;
        auto next=layer;
        auto& o=options[row];
        if (delta==0) next.erase(o.key);
        else {
            int n=int(o.choices.size());
            int choice=(index(row,local)+n+delta)%n;
            if (globalOnly(row) && choice==0) next.erase(o.key);
            else next[o.key]=o.choices[choice].value;
        }
        const auto& target=local ? path : defaults;
        failed=next!=layer && (!(local?gameReadable:globalReadable) || target.empty() ||
                                 !unchanged(target,layer) || !save(target,next));
        if (!failed) layer.swap(next);
        if (!failed && (row==rendererRow || row==DISPLAY_VK_DRIVER)) {
            error_code ec;
            fs::remove(row==rendererRow?rendererMark:driverMark,ec);
        }
    }
};
} // namespace peel
