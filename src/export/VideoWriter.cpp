#include "export/VideoWriter.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#ifdef _WIN32
#  define POPEN _popen
#  define PCLOSE _pclose
#  define POPEN_MODE "wb"
#else
#  define POPEN popen
#  define PCLOSE pclose
#  define POPEN_MODE "w"
#endif

VideoWriter::~VideoWriter() {
    close();
}

// Проверяем, доступен ли ffmpeg
static bool checkFfmpeg(const std::string& cmd) {
    std::string testCmd = cmd + " -version";
#ifdef _WIN32
    testCmd += " >nul 2>&1";
#else
    testCmd += " >/dev/null 2>&1";
#endif
    
    FILE* pipe = POPEN(testCmd.c_str(), "r");
    if (!pipe) return false;
    int result = PCLOSE(pipe);
    return result == 0;
}

// Пытаемся найти рабочий ffmpeg
static std::string findFfmpeg() {
    // Пробуем разные варианты
    const char* candidates[] = {
        "ffmpeg",
        "ffmpeg.exe",
#ifdef _WIN32
        "C:\\ffmpeg\\bin\\ffmpeg.exe",
        "C:\\Program Files\\ffmpeg\\bin\\ffmpeg.exe",
        "C:\\tools\\ffmpeg\\bin\\ffmpeg.exe",
#else
        "/usr/bin/ffmpeg",
        "/usr/local/bin/ffmpeg",
        "/opt/homebrew/bin/ffmpeg",
#endif
        nullptr
    };
    
    for (int i = 0; candidates[i]; ++i) {
        if (checkFfmpeg(candidates[i])) {
            return candidates[i];
        }
    }
    return "";
}

bool VideoWriter::open(int width, int height, int fps, const std::string& outputPath,
                       int codecQuality, const std::string& codec) {
    if (pipe_) close();
    
    width_ = width;
    height_ = height;
    outputPath_ = outputPath;
    
    // Ищем рабочий ffmpeg
    std::string ffmpegCmd = findFfmpeg();
    if (ffmpegCmd.empty()) {
        std::fprintf(stderr, "VideoWriter: не удалось найти ffmpeg\n");
        std::fprintf(stderr, "  Проверьте:\n");
        std::fprintf(stderr, "  1. ffmpeg установлен: https://ffmpeg.org/download.html\n");
#ifdef _WIN32
        std::fprintf(stderr, "  2. Путь к ffmpeg.exe добавлен в PATH\n");
        std::fprintf(stderr, "     (или положите ffmpeg.exe рядом с программой)\n");
#else
        std::fprintf(stderr, "  2. ffmpeg доступен в PATH: sudo apt install ffmpeg\n");
        std::fprintf(stderr, "     (или sudo pacman -S ffmpeg, или brew install ffmpeg)\n");
#endif
        std::fprintf(stderr, "  3. Проверьте в терминале: ffmpeg -version\n");
        return false;
    }
    
    char cmd[2048];
    if (codec == "libx264") {
        // H.264 через pipe
        std::snprintf(cmd, sizeof(cmd),
            "%s -y -f rawvideo -pix_fmt rgba -s %dx%d -r %d -i - "
            "-c:v libx264 -pix_fmt yuv420p -preset medium -crf %d %s 2>&1",
            ffmpegCmd.c_str(), width, height, fps, codecQuality, outputPath.c_str());
    } else if (codec == "libvpx-vp9") {
        // VP9 (WebM)
        std::snprintf(cmd, sizeof(cmd),
            "%s -y -f rawvideo -pix_fmt rgba -s %dx%d -r %d -i - "
            "-c:v libvpx-vp9 -b:v 0 -crf %d %s 2>&1",
            ffmpegCmd.c_str(), width, height, fps, codecQuality, outputPath.c_str());
    } else {
        std::fprintf(stderr, "VideoWriter: неизвестный кодек %s\n", codec.c_str());
        return false;
    }
    
    pipe_ = POPEN(cmd, POPEN_MODE);
    if (!pipe_) {
        std::fprintf(stderr, "VideoWriter: не удалось открыть pipe для ffmpeg\n");
        return false;
    }
    
    std::printf("VideoWriter: используем %s\n", ffmpegCmd.c_str());
    return true;
}

bool VideoWriter::writeFrame(const uint8_t* rgba, int width, int height) {
    if (!pipe_ || width != width_ || height != height_) {
        return false;
    }
    
    size_t frameSize = size_t(width) * height * 4;
    size_t written = std::fwrite(rgba, 1, frameSize, static_cast<FILE*>(pipe_));
    
    return written == frameSize;
}

void VideoWriter::close() {
    if (pipe_) {
        PCLOSE(static_cast<FILE*>(pipe_));
        pipe_ = nullptr;
    }
}