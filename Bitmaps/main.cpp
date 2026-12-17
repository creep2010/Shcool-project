#include "Bitmap.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>

static void describe(const Bitmap& image) {
    std::cout << "Сигнатура: BM\nРазмер файла: " << image.fileSize
              << "\nСмещение пикселей: " << image.offset << "\nРазмер DIB: " << image.dibSize
              << "\nШирина: " << image.width << "\nВысота: " << image.height
              << "\nБит на пиксель: " << image.depth << "\nСжатие: " << image.compression
              << "\nПорядок строк: " << (image.topDown ? "сверху вниз" : "снизу вверх") << '\n';
    auto corner = [&](const char* label, int x, int y) {
        const auto& p = image.GetPixel(x,y);
        std::cout << label << ": R: " << p.R << " G: " << p.G << " B: " << p.B << '\n';
    };
    corner("Верхний левый",0,0);
    corner("Верхний правый",image.width-1,0);
    corner("Нижний левый",0,image.height-1);
    corner("Нижний правый",image.width-1,image.height-1);
}
static void write24(const Bitmap& image,const char* path) {
    const size_t rowBytes=size_t(image.width)*3, stride=(rowBytes+3)/4*4;
    const size_t bytes=stride*image.height;
    if (bytes>UINT32_MAX-54) throw std::runtime_error("Результат слишком велик для BMP");
    std::ofstream out(path,std::ios::binary);
    out.exceptions(std::ios::badbit|std::ios::failbit);
    auto le=[&](unsigned value,int count) {
        for (int i=0;i<count;++i) out.put(char((value>>(8*i))&255));
    };
    out.write("BM",2); le(54+bytes,4); le(0,4); le(54,4);
    le(40,4); le(image.width,4); le(image.height,4); le(1,2); le(24,2);
    le(0,4); le(bytes,4);
    for (int i=0;i<4;++i) le(0,4);
    for (int y=image.height-1;y>=0;--y) {
        for (int x=0;x<image.width;++x) {
            const auto& p=image.GetPixel(x,y);
            out.put(char(p.B)); out.put(char(p.G)); out.put(char(p.R));
        }
        for (size_t i=rowBytes;i<stride;++i) out.put(0);
    }
    out.close();
}
static void analyze(Bitmap& image,const char* output) {
    std::array<std::array<size_t,256>,4> hist{};
    std::array<double,4> mean{};
    for (const auto& p:image.pixels) {
        std::array<double,4> values={p.Y,double(p.R),double(p.G),double(p.B)};
        for (size_t c=0;c<4;++c) {
            ++hist[c][std::lround(values[c])];
            mean[c]+=values[c];
        }
    }
    const auto n=image.pixels.size();
    for (auto& v:mean) v/=n;
    const double target=*std::max_element(mean.begin()+1,mean.end());
    std::cout << std::fixed << std::setprecision(6);
    for (size_t c=0;c<4;++c) {
        auto quantile=[&](size_t rank) {
            size_t total=0;
            for (int v=0;v<256;++v) if ((total+=hist[c][v])>rank) return v;
            return 255;
        };
        std::cout << "YRGB"[c] << " mean: " << mean[c] << " median: "
                  << (quantile((n-1)/2)+quantile(n/2))/2.0;
        if (c) std::cout << " gain: " << (mean[c]>0 ? target/mean[c] : 1.0);
        std::cout << '\n';
    }
    std::cout << "value,Y,R,G,B\n";
    for (int i=0;i<256;++i)
        std::cout << i << ',' << hist[0][i] << ',' << hist[1][i] << ',' << hist[2][i] << ',' << hist[3][i] << '\n';
    if (!output) return;
    auto fix=[&](int v,int c) { return int(std::clamp(std::lround(v*(mean[c]>0 ? target/mean[c] : 1.0)),0L,255L)); };
    for (auto& p:image.pixels) p=Pixel{fix(p.R,1),fix(p.G,2),fix(p.B,3)};
    write24(image,output);
}
int main(int argc,char** argv) {
    try {
        if (argc<2) throw std::runtime_error("Укажи путь к BMP");
        std::string mode=argv[1];
        bool explicitMode = mode=="corners" || mode=="analyze";
        int input = explicitMode ? 2 : 1;
        if (argc<=input || argc>input+2 || (mode=="corners" && argc!=3))
            throw std::runtime_error("bitmap [corners|analyze] файл.bmp [результат.bmp]");
        Bitmap image(argv[input]);
        if (mode!="analyze") describe(image);
        if (mode!="corners") {
            const char* output = argc==input+2 ? argv[input+1] : nullptr;
            if (output && std::filesystem::exists(output) && std::filesystem::equivalent(argv[input],output))
                throw std::runtime_error("Выбери другое имя для результата");
            analyze(image,output);
        }
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
