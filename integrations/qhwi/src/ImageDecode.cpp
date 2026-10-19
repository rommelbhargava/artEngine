#include "ImageDecode.hpp"
#define NOMINMAX
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <limits>
#include <algorithm>
#include <cmath>
namespace art::qhwi_adapter {
std::vector<DecodedImage> BuildMipChain(DecodedImage image, bool srgb, bool normalMap) {
    std::vector<DecodedImage> levels;
    levels.push_back(std::move(image));
    auto decode=[](float x) { return x<=0.04045f ? x/12.92f : std::pow((x+0.055f)/1.055f,2.4f); };
    auto encode=[](float x) { return x<=0.0031308f ? 12.92f*x : 1.055f*std::pow(x,1.f/2.4f)-0.055f; };
    while (levels.back().width>1 || levels.back().height>1) {
        const auto& previous=levels.back();
        DecodedImage next;
        next.width=std::max(1u,previous.width/2); next.height=std::max(1u,previous.height/2);
        next.pixels.resize(std::size_t(next.width)*next.height*4);
        for (unsigned y=0;y<next.height;++y) for (unsigned x=0;x<next.width;++x) {
            float sum[4]{}; unsigned count=0;
            // Include the full source footprint for odd dimensions.
            const auto x0=x*previous.width/next.width, x1=(x+1)*previous.width/next.width;
            const auto y0=y*previous.height/next.height, y1=(y+1)*previous.height/next.height;
            for(unsigned sy=y0;sy<y1;++sy) for(unsigned sx=x0;sx<x1;++sx) {
                for(unsigned c=0;c<4;++c) {
                    float value=previous.pixels[(std::size_t(sy)*previous.width+sx)*4+c]/255.f;
                    sum[c]+=srgb && c<3 ? decode(value) : value;
                }
                ++count;
            }
            for(float& c:sum) c/=count;
            if(normalMap) {
                float nx=sum[0]*2-1, ny=sum[1]*2-1, nz=sum[2]*2-1;
                const float length=std::sqrt(nx*nx+ny*ny+nz*nz);
                if(length>1e-6f) { sum[0]=(nx/length+1)*.5f; sum[1]=(ny/length+1)*.5f; sum[2]=(nz/length+1)*.5f; }
            }
            for(unsigned c=0;c<4;++c) {
                const auto value=srgb && c<3 ? encode(sum[c]) : sum[c];
                next.pixels[(std::size_t(y)*next.width+x)*4+c]=static_cast<std::uint8_t>(std::clamp(value,0.f,1.f)*255.f+.5f);
            }
        }
        levels.push_back(std::move(next));
    }
    return levels;
}
bool DecodeImage(const std::filesystem::path& path, DecodedImage& output, unsigned maximumDimension) {
    using Microsoft::WRL::ComPtr;
    const auto initialized = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    struct ComGuard { bool release; ~ComGuard() { if(release) CoUninitialize(); } } guard{SUCCEEDED(initialized)};
    if (FAILED(initialized) && initialized != RPC_E_CHANGED_MODE) return false;
    ComPtr<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)))) return false;
    ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder))) return false;
    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, &frame))) return false;
    UINT sourceWidth=0,sourceHeight=0;
    if (FAILED(frame->GetSize(&sourceWidth,&sourceHeight))) return false;
    // Scale the native frame before pixel-format conversion. Converting a 4K PNG
    // first materializes a full RGBA surface per texture and makes large scenes
    // exhaust host memory even when their requested upload cap is small.
    IWICBitmapSource* source=frame.Get();
    ComPtr<IWICBitmapScaler> scaler;
    if(maximumDimension&&(sourceWidth>maximumDimension||sourceHeight>maximumDimension)) {
        const auto scale=std::min(float(maximumDimension)/sourceWidth,float(maximumDimension)/sourceHeight);
        const auto width=std::max(1u,static_cast<UINT>(std::lround(sourceWidth*scale)));
        const auto height=std::max(1u,static_cast<UINT>(std::lround(sourceHeight*scale)));
        if(FAILED(factory->CreateBitmapScaler(&scaler))||FAILED(scaler->Initialize(source,width,height,WICBitmapInterpolationModeFant)))return false;
        source=scaler.Get();
    }
    ComPtr<IWICFormatConverter> converter;
    if (FAILED(factory->CreateFormatConverter(&converter))) return false;
    if (FAILED(converter->Initialize(source, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return false;
    source=converter.Get();
    DecodedImage result;
    if (FAILED(source->GetSize(&result.width, &result.height))) return false;
    const auto size = std::uint64_t(result.width) * result.height * 4;
    if (!size || size > std::numeric_limits<UINT>::max()) return false;
    result.pixels.resize(static_cast<std::size_t>(size));
    if (FAILED(source->CopyPixels(nullptr, result.width * 4, static_cast<UINT>(size), result.pixels.data()))) return false;
    output = std::move(result); return true;
}
}
