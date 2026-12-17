#pragma once
#include <cstdint>
#include <filesystem>
#include <vector>

struct Pixel {
    int R, G, B;
    double Y = 0.2126 * R + 0.7152 * G + 0.0722 * B;
};

struct Bitmap {
    int width, height;
    unsigned depth, dibSize, compression, offset;
    std::uint32_t fileSize;
    bool topDown;
    std::vector<Pixel> pixels;
    explicit Bitmap(const std::filesystem::path& path);
    const Pixel& GetPixel(int x, int y) const;
};
