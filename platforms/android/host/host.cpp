// SPDX-License-Identifier: GPL-3.0-or-later
// The Activity's side of proxy.c: runs main() of the library or of the frontend on a thread of its own.
#include <android/log.h>
#include <android/native_window_jni.h>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <chrono>
#include <cstring>
#include <dlfcn.h>
#include <fcntl.h>
#include <jni.h>
#include <mutex>
#include <pthread.h>
#include <string>
#include <sys/socket.h>
#include <sys/system_properties.h>
#include <sys/un.h>
#include <vector>
#include "compat.h"
#include "input.h"
#include "kms.h"
#include "motion.h"
#include "wire.h"
extern char **environ;
namespace {
JavaVM *vm;
jobject activity; // under `owner`: Android may replace the Activity while its program runs
std::mutex owner;
jmethodID onExit, onVolume, onPage, onUpdateCheck, onUpdateOpen, onFolders, onGame, onMotion;
bool gameProcess;
std::atomic<bool> foldersChanged;
PhoneMotion motion;
double seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
int link_ = -1, commands[2] = {-1, -1};
std::string socketPath;

JNIEnv *env() {
    JNIEnv *e = nullptr;
    if (vm->GetEnv((void **)&e, JNI_VERSION_1_6) != JNI_OK) vm->AttachCurrentThread(&e, nullptr);
    return e;
}
jobject self(JNIEnv *e) {
    std::lock_guard l(owner);
    return e->NewLocalRef(activity);
}
[[noreturn]] void leave(std::string message) {
    static std::mutex once;
    once.lock(); // the first caller ends the process
    const bool told = !wire_all(link_, message.data(), message.size(), 1);
    if (!told) __android_log_print(ANDROID_LOG_INFO, "Peel", "The launcher is gone");
    // The Activity has to be finished before its process ends, otherwise Android opens it again.
    if (auto *e = env()) { e->CallVoidMethod(self(e), onExit); e->ExceptionClear(); }
    (_exit)(0);
}
std::string record(uint32_t type, uint32_t value) {
    const wire w{type, value};
    return {reinterpret_cast<const char *>(&w), sizeof w};
}
// Tells the Activity which game this is, as the name of its settings. A retry runs on a temporary copy, once.conf,
// that says nothing about the game.
void name_game() {
    const char *path = getenv("PEEL_MAP_PROFILE");
    if (!path || !*path) path = getenv("PEEL_GAME_SETTINGS");
    if (!path) return;
    std::string name = path;
    name.erase(0, name.rfind('/') + 1);
    const size_t digits = name.find_first_not_of("0123456789");
    if (!digits || digits == std::string::npos || name.compare(digits, std::string::npos, ".conf")) return;
    auto *e = env();
    jobject a = self(e);
    jstring text = e->NewStringUTF(name.substr(0, digits).c_str());
    e->CallVoidMethod(a, onGame, text);
    e->ExceptionClear();
    e->DeleteLocalRef(text);
    e->DeleteLocalRef(a);
}
void *program(void *) {
    sockaddr_un a{};
    a.sun_family = AF_UNIX;
    snprintf(a.sun_path, sizeof a.sun_path, "%s", socketPath.c_str());
    link_ = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (connect(link_, reinterpret_cast<sockaddr *>(&a), sizeof a)) leave(""); // an Activity left over from before
    uint32_t length = 0;
    iovec v{&length, sizeof length};
    union { char b[CMSG_SPACE(2 * sizeof(int))]; cmsghdr h; } control{};
    msghdr m{};
    m.msg_iov = &v; m.msg_iovlen = 1; m.msg_control = control.b; m.msg_controllen = sizeof control.b;
    if (recvmsg(link_, &m, MSG_CMSG_CLOEXEC) != sizeof length) leave("");
    if (auto *h = CMSG_FIRSTHDR(&m); h && h->cmsg_type == SCM_RIGHTS && h->cmsg_len == CMSG_LEN(2 * sizeof(int))) {
        int fd[2];
        memcpy(fd, CMSG_DATA(h), sizeof fd);
        for (int i = 0; i < 2; i++) { dup2(fd[i], i + 1); close(fd[i]); }
        setvbuf(stderr, nullptr, _IOLBF, 1024);
    }
    static std::vector<char> data; // argv and the environment stay in here
    data.resize(length);
    if (wire_all(link_, data.data(), length, 0) || !length) leave("");
    std::string pid = record(WIRE_PID, uint32_t(getpid()));
    wire_all(link_, pid.data(), pid.size(), 1);
    std::vector<char *> strings;
    for (size_t i = 0; i < data.size(); i += strlen(&data[i]) + 1) strings.push_back(&data[i]);
    const int argc = atoi(strings.at(1));
    static std::vector<char *> argv(strings.begin() + 2, strings.begin() + 2 + argc);
    argv.push_back(nullptr);
    for (size_t i = size_t(argc) + 2; i < strings.size(); i++) putenv(strings[i]);
    // For tests, over adb: setprop debug.peel.env "NAME=value NAME=value"
    static char asked[PROP_VALUE_MAX];
    __system_property_get("debug.peel.env", asked);
    for (char *at = asked, *one; (one = strtok_r(at, " ", &at));) if (strchr(one, '=')) putenv(one);
    if (gameProcess) name_game();
    if (chdir(strings[0])) perror(strings[0]);
    // The launcher closes its end only when it dies.
    pthread_t t;
    pthread_create(&t, nullptr, [](void *) -> void * {
        char c;
        while (read(link_, &c, 1) < 0 && errno == EINTR) {}
        leave("");
    }, nullptr);
    pthread_detach(t);
    pthread_setname_np(pthread_self(), "peel:main");
    const int status = peel_main(argc, argv.data());
    fflush(nullptr);
    peel_exit(status);
}
} // namespace

void audio_shown(bool shown); // audio.cpp
void page_shown(bool on) {
    auto *e = env();
    jobject a = self(e);
    e->CallVoidMethod(a, onPage, jboolean(on));
    e->ExceptionClear();
    e->DeleteLocalRef(a);
}
extern "C" {
int peel_update_check() {
    int p[2];
    if (pipe2(p, O_CLOEXEC)) return -1;
    fcntl(p[0], F_SETFL, O_NONBLOCK);
    auto *e = env();
    jobject a = self(e);
    e->CallVoidMethod(a, onUpdateCheck, p[1]); // it closes this end, whatever happens
    e->ExceptionClear();
    e->DeleteLocalRef(a);
    return p[0];
}
void peel_update_open() {
    auto *e = env();
    jobject a = self(e);
    e->CallVoidMethod(a, onUpdateOpen);
    e->ExceptionClear();
    e->DeleteLocalRef(a);
}
void peel_folders_scanned(const char *report) {
    auto *e = env();
    jobject a = self(e);
    const auto n = jsize(strlen(report)); // bytes: a name may have letters that JNI's UTF-8 does not know
    if (jbyteArray b = e->NewByteArray(n)) {
        e->SetByteArrayRegion(b, 0, n, reinterpret_cast<const jbyte *>(report));
        e->CallVoidMethod(a, onFolders, b);
        e->DeleteLocalRef(b);
    }
    e->ExceptionClear();
    e->DeleteLocalRef(a);
}
int peel_motion(unsigned id, float *value) { // on the program's thread, only while the game asks
    bool first;
    const bool ok = motion.get(id, value, seconds(), &first);
    if (first) {
        auto *e = env();
        jobject a = self(e);
        e->CallVoidMethod(a, onMotion);
        e->ExceptionClear();
        e->DeleteLocalRef(a);
    }
    return ok;
}
int peel_folders_changed() { return foldersChanged.exchange(false); }
void peel_crashed(int number) { // in a signal handler
    const wire w{WIRE_STATUS, uint32_t(128 + number)};
    if (write(link_, &w, sizeof w) < 0) {}
}
void peel_exit(int code) { if (!code) driver_left(); leave(record(WIRE_STATUS, uint32_t(code & 255))); }
int peel_execl(const char *path, const char *arg, ...) {
    std::string body = std::string(path) + '\0', args;
    int n = 0;
    va_list a;
    va_start(a, arg);
    for (const char *s = arg; s; s = va_arg(a, const char *)) { args += std::string(s) + '\0'; n++; }
    va_end(a);
    body += std::to_string(n) + '\0' + args;
    for (char **e = environ; *e; e++) body += std::string(*e) + '\0';
    fflush(nullptr);
    leave(record(WIRE_EXEC, uint32_t(body.size())) + body);
}
FILE *fopencookie(void *cookie, const char *, cookie_io_functions_t io) {
    static cookie_io_functions_t used; // the log is the only one
    used = io;
    return funopen(cookie, nullptr, [](void *c, const char *p, int n) { return int(used.write(c, p, size_t(n))); }, nullptr, nullptr);
}
FILE *peel_popen(const char *command, const char *mode) {
    // The only command is BananaOS's volume script: "... get", "... up 5" or "... down 5".
    static char text[16];
    auto *e = env();
    jobject a = self(e);
    const int v = e->CallIntMethod(a, onVolume, strstr(command, " up ") ? 1 : strstr(command, " down ") ? -1 : 0);
    e->ExceptionClear();
    e->DeleteLocalRef(a);
    snprintf(text, sizeof text, "%d\n", v);
    return fmemopen(text, strlen(text), mode);
}

#define NATIVE(ret, name, ...) JNIEXPORT ret JNICALL Java_io_github_ievy3_peel_PanelActivity_##name(JNIEnv *e, jclass, ##__VA_ARGS__)
NATIVE(void, start, jobject self, jstring path, jstring run, jboolean library, jint w, jint h, jfloat hz) {
    e->GetJavaVM(&vm);
    activity = e->NewGlobalRef(self);
    jclass c = e->GetObjectClass(self);
    onExit = e->GetMethodID(c, "onExit", "()V");
    onVolume = e->GetMethodID(c, "onVolume", "(I)I");
    onPage = e->GetMethodID(c, "onPage", "(Z)V");
    onUpdateCheck = e->GetMethodID(c, "onUpdateCheck", "(I)V");
    onUpdateOpen = e->GetMethodID(c, "onUpdateOpen", "()V");
    onFolders = e->GetMethodID(c, "onFolders", "([B)V");
    onGame = e->GetMethodID(c, "onGame", "(Ljava/lang/String;)V");
    onMotion = e->GetMethodID(c, "onMotion", "()V");
    gameProcess = !library;
    const char *p = e->GetStringUTFChars(path, nullptr), *r = e->GetStringUTFChars(run, nullptr);
    socketPath = p;
    // The core looks up some functions of the frontend among the global symbols.
    Dl_info info;
    if (dladdr(reinterpret_cast<void *>(peel_exit), &info)) dlopen(info.dli_fname, RTLD_NOW | RTLD_GLOBAL);
    if (!input_start(r, library)) __android_log_print(ANDROID_LOG_ERROR, "Peel", "Input: %s", strerror(errno));
    e->ReleaseStringUTFChars(path, p);
    e->ReleaseStringUTFChars(run, r);
    if (!pipe2(commands, O_NONBLOCK | O_CLOEXEC)) dup2(commands[0], 0);
    kms_setup(w, h, hz);
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, 8 << 20); // as on the handhelds
    pthread_t t;
    pthread_create(&t, &attr, program, nullptr);
    pthread_detach(t);
}
NATIVE(void, adopt, jobject now) {
    std::lock_guard l(owner);
    e->DeleteGlobalRef(activity);
    activity = e->NewGlobalRef(now);
}
NATIVE(void, window, jint which, jobject surface) {
    ANativeWindow *w = surface ? ANativeWindow_fromSurface(e, surface) : nullptr;
    kms_window(which, w);
    if (w) ANativeWindow_release(w);
}
NATIVE(void, layout, jintArray rects) { // Controls.rects
    kms_layout l;
    e->GetIntArrayRegion(rects, 0, sizeof l / sizeof(jint), reinterpret_cast<jint *>(&l));
    kms_set_layout(&l);
    input_wake(); // the library may have to draw in another size
}
NATIVE(void, key, jint code, jboolean down) { input_key(code, down); }
NATIVE(void, axes, jint first, jfloat x, jfloat y) {
    const float k = first == 0x10 ? 1 : 32767; // the D-pad's axes are -1, 0 and 1
    input_axes(first, int(x * k), int(y * k));
}
NATIVE(jboolean, touch, jint window, jint what, jfloat x, jfloat y) {
    static int panel[2]; // of the touch in each window
    float px = -1, py = -1;
    int &p = panel[window];
    if (what == 1) p = kms_touch(window, 1, x, y, &px, &py) ? 1 : 0;
    else if (what && p && !kms_touch(window, 0, x, y, &px, &py)) return JNI_FALSE; // its picture has gone
    if (what && !p) {
        if (!input_upper()) return JNI_FALSE;
        if (!kms_touch_upper(window, x, y, &px, &py) && (what == 1 || px == -1)) return JNI_FALSE;
    }
    input_touch(p, what != 0, px, py);
    return JNI_TRUE;
}
NATIVE(void, folders) { foldersChanged = true; input_wake(); }
NATIVE(void, motion, jboolean turn, jfloat x, jfloat y, jfloat z) { motion.put(turn, x, y, z, seconds()); }
NATIVE(void, motionOff) { motion.off(); }
NATIVE(jfloat, motionIdle) { return jfloat(motion.idle(seconds())); }
NATIVE(void, release) { input_release(); }
NATIVE(void, shown, jboolean on) { audio_shown(on); }
NATIVE(void, command, jstring line) {
    const char *s = e->GetStringUTFChars(line, nullptr);
    const std::string text = std::string(s) + "\n";
    e->ReleaseStringUTFChars(line, s);
    if (write(commands[1], text.data(), text.size()) < 0) {}
}
}
