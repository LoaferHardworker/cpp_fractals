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

VideoWriter::~VideoWriter() {
    close();
}

bool VideoWriter::open(int width, int height, int fps, const std::string& outputPath,
                       int codecQuality, const std::string& codec) {
    if (pipe_) close();
    
    width_ = width;
    height_ = height;
    outputPath_ = outputPath;
    
    char cmd[1024];
    if (codec == "libx264") {
        // H.264 через pipe
        std::snprintf(cmd, sizeof(cmd),
            "ffmpeg -y -f rawvideo -pix_fmt rgba -s %dx%d -r %d -i - "
            "-c:v libx264 -pix_fmt yuv420p -preset medium -crf %d %s 2>&1",
            width, height, fps, codecQuality, outputPath.c_str());
    } else if (codec == "libvpx-vp9") {
        // VP9 (WebM)
        std::snprintf(cmd, sizeof(cmd),
            "ffmpeg -y -f rawvideo -pix_fmt rgba -s %dx%d -r %d -i - "
            "-c:v libvpx-vp9 -b:v 0 -crf %d %s 2>&1",
            width, height, fps, codecQuality, outputPath.c_str());
    } else {
        std::fprintf(stderr, "VideoWriter: неизвестный кодек %s\n", codec.c_str());
        return false;
    }
    
    pipe_ = POPEN(cmd, "wb");
    if (!pipe_) {
        std::fprintf(stderr, "VideoWriter: не удалось запустить ffmpeg\n");
        return false;
    }
    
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