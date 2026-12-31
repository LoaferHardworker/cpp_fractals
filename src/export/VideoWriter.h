#pragma once
#include <string>
#include <cstdint>

class VideoWriter {
public:
    VideoWriter() = default;
    ~VideoWriter();
    
    // Открыть pipe в ffmpeg
    bool open(int width, int height, int fps, const std::string& outputPath,
              int codecQuality = 23, const std::string& codec = "libx264");
    
    // Записать один кадр RGBA
    bool writeFrame(const uint8_t* rgba, int width, int height);
    
    // Закрыть pipe
    void close();
    
    bool isOpen() const { return pipe_ != nullptr; }

private:
    void* pipe_ = nullptr;  // FILE* на Linux, HANDLE на Windows
    int width_ = 0;
    int height_ = 0;
    std::string outputPath_;
};