// ============================================================
//  PyRecT3D — audio.cpp
//  音频子系统实现
//    Windows: winmm 的 mciSendString（Win7 兼容，无额外依赖）
//    Linux  : 外部播放器子进程（paplay / aplay / ffplay 依次探测），
//             暂停/继续用 SIGSTOP/SIGCONT，停止用 SIGTERM
//    其它   : 安全返回 false（保证可编译）
// ============================================================
#include <PyRecT3D/audio.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
#elif !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace pyrect3d {

struct Audio::Impl {
    float volume_ = 0.8f;
    bool playing = false;
    bool paused = false;
    std::string currentPath;

#if defined(_WIN32)
    // mciSendString 状态记录
    bool opened = false;
#elif !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
    pid_t childPid = -1;
    bool havePlayer = false;

    // 在 PATH 中查找可执行文件
    static bool hasProgram(const char* name) {
        const char* pathEnv = std::getenv("PATH");
        if (!pathEnv) return false;
        std::string paths(pathEnv);
        size_t start = 0;
        while (start <= paths.size()) {
            size_t colon = paths.find(':', start);
            std::string dir = (colon == std::string::npos)
                            ? paths.substr(start)
                            : paths.substr(start, colon - start);
            if (!dir.empty()) {
                std::string full = dir + "/" + name;
                if (access(full.c_str(), X_OK) == 0) return true;
            }
            if (colon == std::string::npos) break;
            start = colon + 1;
        }
        return false;
    }

    static void reap() {
        int status = 0;
        while (waitpid(-1, &status, WNOHANG) > 0) {}
    }

    bool spawn(const std::string& path, bool loop) {
        (void)loop;
        // 依次尝试常见播放器
        if (hasProgram("paplay")) {
            pid_t pid = fork();
            if (pid == 0) {
                std::vector<std::string> args;
                args.push_back("paplay");
                args.push_back(path);
                startProcess(args);
            }
            if (pid > 0) { childPid = pid; return true; }
        }
        if (hasProgram("ffplay")) {
            pid_t pid = fork();
            if (pid == 0) {
                char vol[32];
                snprintf(vol, sizeof(vol), "%d", (int)(volume_ * 100.f));
                const char* args[] = { "ffplay", "-nodisp", "-autoexit",
                                       "-loglevel", "quiet",
                                       "-volume", vol,
                                       path.c_str(), nullptr };
                execvp("ffplay", (char* const*)args);
                _exit(127);
            }
            if (pid > 0) { childPid = pid; return true; }
        }
        if (hasProgram("aplay")) {
            pid_t pid = fork();
            if (pid == 0) {
                const char* args[] = { "aplay", "-q", path.c_str(), nullptr };
                execvp("aplay", (char* const*)args);
                _exit(127);
            }
            if (pid > 0) { childPid = pid; return true; }
        }
        return false;
    }

    static void startProcess(const std::vector<std::string>& args) {
        std::vector<char*> argv;
        argv.reserve(args.size() + 1);
        for (const auto& s : args) argv.push_back(const_cast<char*>(s.c_str()));
        argv.push_back(nullptr);
        execvp(argv[0], argv.data());
        _exit(127);
    }
#endif
};

Audio::Audio() : impl_(new Impl()) {}
Audio::~Audio() { stopMusic(); delete impl_; }

bool Audio::playMusic(const std::string& path, bool loop) {
    if (path.empty()) return false;
    stopMusic();
    impl_->currentPath = path;
    impl_->paused = false;

#ifdef _WIN32
    // mciSendString 播放（Win7 兼容）
    std::string openCmd = "open \"" + path + "\" type mpegvideo alias pyr3d_music";
    if (mciSendStringA(openCmd.c_str(), nullptr, 0, nullptr) != 0) {
        // 再试 waveaudio（wav 文件）
        openCmd = "open \"" + path + "\" type waveaudio alias pyr3d_music";
        if (mciSendStringA(openCmd.c_str(), nullptr, 0, nullptr) != 0) return false;
    }
    impl_->opened = true;
    // 音量：0..1000
    char volCmd[64];
    snprintf(volCmd, sizeof(volCmd), "setaudio pyr3d_music volume to %d",
             (int)(impl_->volume_ * 1000.f));
    mciSendStringA(volCmd, nullptr, 0, nullptr);
    std::string playCmd = loop ? "play pyr3d_music repeat" : "play pyr3d_music";
    if (mciSendStringA(playCmd.c_str(), nullptr, 0, nullptr) != 0) {
        mciSendStringA("close pyr3d_music", nullptr, 0, nullptr);
        impl_->opened = false;
        return false;
    }
    impl_->playing = true;
    return true;
#elif !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
    if (impl_->spawn(path, loop)) {
        impl_->playing = true;
        impl_->havePlayer = true;
        return true;
    }
    (void)loop;
    return false;
#else
    (void)loop;
    return false;
#endif
}

void Audio::stopMusic() {
#ifdef _WIN32
    if (impl_->opened) {
        mciSendStringA("stop pyr3d_music", nullptr, 0, nullptr);
        mciSendStringA("close pyr3d_music", nullptr, 0, nullptr);
        impl_->opened = false;
    }
#elif !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
    if (impl_->childPid > 0) {
        kill(impl_->childPid, SIGTERM);
        int status = 0;
        waitpid(impl_->childPid, &status, 0);
        impl_->childPid = -1;
    }
    impl_->havePlayer = false;
#endif
    impl_->playing = false;
    impl_->paused = false;
}

void Audio::pauseMusic() {
    if (!impl_->playing || impl_->paused) return;
#ifdef _WIN32
    mciSendStringA("pause pyr3d_music", nullptr, 0, nullptr);
#elif !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
    if (impl_->childPid > 0) kill(impl_->childPid, SIGSTOP);
#endif
    impl_->paused = true;
}

void Audio::resumeMusic() {
    if (!impl_->playing || !impl_->paused) return;
#ifdef _WIN32
    mciSendStringA("resume pyr3d_music", nullptr, 0, nullptr);
#elif !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
    if (impl_->childPid > 0) kill(impl_->childPid, SIGCONT);
#endif
    impl_->paused = false;
}

void Audio::setVolume(float v) {
    impl_->volume_ = v < 0 ? 0 : (v > 1 ? 1 : v);
#ifdef _WIN32
    if (impl_->opened) {
        char volCmd[64];
        snprintf(volCmd, sizeof(volCmd), "setaudio pyr3d_music volume to %d",
                 (int)(impl_->volume_ * 1000.f));
        mciSendStringA(volCmd, nullptr, 0, nullptr);
    }
#endif
}
float Audio::volume() const { return impl_->volume_; }

} // namespace pyrect3d
