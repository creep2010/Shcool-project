#include "Bitmap.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <fstream>
#include <iterator>
#include <limits>
#include <stdexcept>

using Bytes = std::vector<unsigned char>;
static unsigned readLE(const Bytes& data, size_t pos, unsigned count) {
    if (pos > data.size() || count > data.size() - pos)
        throw std::runtime_error("Обрезанный BMP");
    unsigned value = 0;
    for (unsigned i = 0; i < count; ++i)
        value |= unsigned(data[pos+i]) << (8*i);
    return value;
}
static int component(unsigned word, unsigned mask) {
    if (!mask) throw std::runtime_error("Пустая маска цвета");
    unsigned scale = mask >> std::countr_zero(mask);
    unsigned value = (word & mask) >> std::countr_zero(mask);
    return int((std::uint64_t(value)*255 + scale/2)/scale);
}
Bitmap::Bitmap(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("Не удалось открыть BMP");
    Bytes data{std::istreambuf_iterator<char>(file), {}};
    if (readLE(data,0,2) != 0x4d42) throw std::runtime_error("Ожидается сигнатура BM");
    fileSize = readLE(data,2,4);
    offset = readLE(data,10,4);
    dibSize = readLE(data,14,4);
    const bool core = dibSize == 12;
    if (!core && dibSize != 40 && dibSize != 52 && dibSize != 56 && dibSize != 108 && dibSize != 124)
        throw std::runtime_error("Неизвестный DIB-заголовок");
    size_t metadataEnd = 14 + dibSize;
    width = core ? int(readLE(data,18,2)) : std::bit_cast<int>(readLE(data,18,4));
    int signedHeight = core ? int(readLE(data,20,2)) : std::bit_cast<int>(readLE(data,22,4));
    if (width <= 0 || signedHeight == 0 || signedHeight == std::numeric_limits<int>::min())
        throw std::runtime_error("Некорректный размер");
    topDown = signedHeight < 0;
    height = topDown ? -signedHeight : signedHeight;
    if (readLE(data,core ? 22 : 26,2) != 1) throw std::runtime_error("Некорректное число плоскостей");
    depth = readLE(data,core ? 24 : 28,2);
    compression = core ? 0 : readLE(data,30,4);
    if (!(depth==1 || depth==4 || depth==8 || depth==16 || depth==24 || depth==32))
        throw std::runtime_error("Неподдерживаемая глубина цвета");
    if (compression && !(compression==3 && (depth==16 || depth==32)))
        throw std::runtime_error("Неподдерживаемое сжатие");
    std::array<unsigned,3> masks = {0x7c00,0x03e0,0x001f};
    if (compression==3) {
        for (size_t i=0;i<3;++i) masks[i]=readLE(data,54+4*i,4);
        if (dibSize==40) metadataEnd += 12;
    }
    std::vector<Pixel> palette;
    if (depth<=8) {
        unsigned colors = core ? 0 : readLE(data,46,4);
        if (!colors) colors=1u<<depth;
        if (colors>(1u<<depth)) throw std::runtime_error("Некорректная палитра");
        for (unsigned i=0;i<colors;++i) {
            const auto bgr=readLE(data,metadataEnd,3);
            palette.push_back({int(bgr>>16),int((bgr>>8)&255),int(bgr&255)});
            metadataEnd += core ? 3 : 4;
        }
    }
    const size_t stride = ((size_t(width)*depth+31)/32)*4;
    if (offset<metadataEnd || offset>data.size() || size_t(height)>(data.size()-offset)/stride)
        throw std::runtime_error("Неполные данные пикселей");
    for (int y=0;y<height;++y) {
        size_t row = offset + stride*(topDown ? y : height-1-y);
        for (int x=0;x<width;++x) {
            size_t bit=size_t(x)*depth, pos=row+bit/8;
            if (depth<=8) {
                unsigned index=(data[pos]>>(8-depth-bit%8)) & ((1u<<depth)-1);
                pixels.push_back(palette.at(index));
            } else if (depth==16 || compression==3) {
                unsigned word=readLE(data,pos,depth/8);
                pixels.push_back({component(word,masks[0]),component(word,masks[1]),component(word,masks[2])});
            } else {
                pixels.push_back({data[pos+2],data[pos+1],data[pos]});
            }
        }
    }
}
const Pixel& Bitmap::GetPixel(int x,int y) const {
    if (x<0 || y<0 || x>=width || y>=height) throw std::out_of_range("Координаты за пределами BMP");
    return pixels[size_t(y)*width+x];
}
