#include "ImageDecode.hpp"
#include <cmath>
#include <iostream>
int main() {
    using namespace art::qhwi_adapter;
    DecodedImage image{2,1,{0,0,0,255,255,255,255,255}};
    const auto linear=BuildMipChain(image,false,false);
    const auto color=BuildMipChain(image,true,false);
    if (linear.size()!=2 || linear[1].pixels[0]!=128 || std::abs(int(color[1].pixels[0])-188)>1) {
        std::cerr << "Mip averaging must preserve linear-light color\n"; return 1;
    }
    const auto normal=BuildMipChain({2,1,{255,128,128,255,128,255,128,255}},false,true);
    const auto& p=normal[1].pixels;
    const float x=p[0]/127.5f-1, y=p[1]/127.5f-1, z=p[2]/127.5f-1;
    if (std::abs(std::sqrt(x*x+y*y+z*z)-1)>0.02f) {
        std::cerr << "Normal mips must be renormalized\n"; return 1;
    }
    const auto odd=BuildMipChain({3,1,{0,0,0,255,0,0,0,255,255,255,255,255}},false,false);
    if (odd[1].pixels[0]!=85) { std::cerr << "Odd texture footprints lost source samples\n"; return 1; }
    DecodedImage decoded;
    if (!DecodeImage(ART_IMAGE_FIXTURE,decoded) || decoded.width!=2 || decoded.height!=2 || decoded.pixels.size()!=16) {
        std::cerr << "Windows image decoder failed the RGBA fixture\n"; return 1;
    }
    if (DecodeImage("nonexistent-artEngine-image.png",decoded)) {
        std::cerr << "Missing image must fail\n"; return 1;
    }
    std::cout << "Image decoding and linear/color/normal/odd-size mip checks passed\n";
}
