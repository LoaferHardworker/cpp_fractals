#pragma once
#include <cstdint>
#include <string>

enum class VideoCodec {
    H264,    // MP4, хорошая совместимость
    VP9,     // WebM, открытый
    PNG      // последовательность PNG (для отладки)
};

struct VideoSettings {
    int width = 1920;
    int height = 1080;
    int fps = 30;
    int supersample = 1;           // 1x, 2x, 4x
    VideoCodec codec = VideoCodec::H264;
    int crf = 23;                  // constant rate factor (качество, 0-51, ниже=лучше)
    std::string output = "video.mp4";
};

class VideoWriter {
public:
    ~VideoWriter();
    
    bool open(const VideoSettings& settings);
    bool writeFrame(const uint8_t* rgba, int w, int h);
    void close();
    
    bool isOpen() const { return proc_ != nullptr; }
    int framesWritten() const { return frames_; }
    
private:
    void* proc_ = nullptr;         // FILE* на Linux, HANDLE на Windows
    VideoSettings settings_;
    int frames_ = 0;
};