#include "export/VideoWriter.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifdef _WIN32
#  define POPEN _popen
#  define PCLOSE _pclose
#else
#  define POPEN popen
#  define PCLOSE pclose
#endif

bool VideoWriter::open(const VideoSettings& s) {
    close();
    settings_ = s;
    frames_ = 0;
    
    const int ss = s.supersample;
    const int w = s.width * ss;
    const int h = s.height * ss;
    
    char cmd[1024];
    if (s.codec == VideoCodec::PNG) {
        // Для отладки: пишем PNG в папку frames/
        std::snprintf(cmd, sizeof(cmd),
            "mkdir -p frames 2>/dev/null || md frames 2>nul");
        std::system(cmd);
        proc_ = reinterpret_cast<void*>(1);  // маркер
        return true;
    }
    
    const char* codecArgs = "";
    if (s.codec == VideoCodec::H264) {
        codecArgs = "-c:v libx264 -pix_fmt yuv420p -preset medium -crf";
    } else {
        codecArgs = "-c:v libvpx-vp9 -pix_fmt yuv420p -b:v 0 -crf";
    }
    
    // ffmpeg принимает raw rgba, кодирует в видео
    std::snprintf(cmd, sizeof(cmd),
        "ffmpeg -y -f rawvideo -pix_fmt rgba -s %dx%d -r %d -i - "
        "%s %d -an %s 2>&1",
        w, h, s.fps, codecArgs, s.crf, s.output.c_str());
    
    proc_ = POPEN(cmd, "wb");
    if (!proc_) {
        std::fprintf(stderr, "VideoWriter: не удалось запустить ffmpeg\n");
        return false;
    }
    return true;
}

bool VideoWriter::writeFrame(const uint8_t* rgba, int w, int h) {
    if (!proc_) return false;
    
    if (settings_.codec == VideoCodec::PNG) {
        // Для отладки: пишем PNG
        char path[256];
        std::snprintf(path, sizeof(path), "frames/frame_%05d.png", frames_);
        FILE* f = std::fopen(path, "wb");
        if (f) {
            std::fwrite(rgba, 4, size_t(w) * h, f);
            std::fclose(f);
        }
        ++frames_;
        return true;
    }
    
    // Raw RGBA в pipe
    size_t sz = size_t(w) * h * 4;
    size_t written = std::fwrite(rgba, 1, sz, reinterpret_cast<FILE*>(proc_));
    if (written != sz) {
        std::fprintf(stderr, "VideoWriter: ошибка записи (frame %d)\n", frames_);
        return false;
    }
    ++frames_;
    return true;
}

void VideoWriter::close() {
    if (proc_) {
        if (settings_.codec != VideoCodec::PNG) {
            PCLOSE(reinterpret_cast<FILE*>(proc_));
        }
        proc_ = nullptr;
        frames_ = 0;
    }
}

VideoWriter::~VideoWriter() {
    close();
}