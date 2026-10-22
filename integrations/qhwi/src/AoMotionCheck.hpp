#pragma once
#include <qhwi/qhwi.h>
#include <array>
#include <vector>
#include <cmath>
#include <cstring>
#include <iostream>
namespace art::qhwi_adapter {
// Explicit GPU regression only: compare visibility at reprojected world points,
// not at fixed screen pixels (which represent different surfaces during flight).
class AoMotionCheck {
    struct Frame {
        std::array<qre::RefCountPtr<qhwi::Buffer>,3> buffers;
        std::array<float,16> camera{};
        bool reset=false,motion=false;
    };
    std::vector<Frame> frames_;
    unsigned width_=0,height_=0,pitch_=0;
public:
    bool Capture(qhwi::Device* device,qhwi::CommandList* commands,unsigned width,unsigned height,
        std::array<qhwi::Texture*,3> textures,const std::array<float,16>& camera,bool motion,bool reset) {
        width_=width;height_=height;pitch_=(width*4+255)&~255u;
        Frame frame;frame.camera=camera;frame.motion=motion;frame.reset=reset;
        for(unsigned i=0;i<3;++i) {
            frame.buffers[i]=device->createBuffer(qhwi::BufferDesc().setHeapType(qhwi::HeapType::eDownload)
                .setUsage(qhwi::BufferUsage_ByteAddressBuffer).setSize(std::size_t(pitch_)*height).setAutomaticBarriers(true));
            if(!frame.buffers[i])return false;
            commands->setState(textures[i],qhwi::TextureState_Transfer_Src);
            commands->beginTransferPass();commands->copyTextureToBuffer(frame.buffers[i].Get(),textures[i]);commands->endTransferPass();
            commands->setState(textures[i],qhwi::TextureState_PixelShader_Sample);
        }
        frames_.push_back(std::move(frame));return true;
    }
    bool Validate()const {
        using Images=std::array<std::vector<float>,3>;
        Images previous;const Frame* prior=nullptr;
        double spatialError=0,temporalError=0;std::size_t compared=0,resets=0;
        for(const auto& frame:frames_) {
            Images current;
            for(unsigned i=0;i<3;++i) {
                const auto* mapped=static_cast<const std::byte*>(frame.buffers[i]->map(0,std::size_t(pitch_)*height_));if(!mapped)return false;
                current[i].resize(std::size_t(width_)*height_);
                for(unsigned y=0;y<height_;++y)std::memcpy(current[i].data()+std::size_t(y)*width_,mapped+std::size_t(y)*pitch_,width_*4);
                frame.buffers[i]->unmap();
                for(float v:current[i])if(!std::isfinite(v)||v<0||v>(i==2?20.f:1.f))return false;
            }
            if(frame.reset) {
                ++resets;
                for(std::size_t i=0;i<current[0].size();++i)if(std::abs(current[0][i]-current[1][i])>1e-6f) {
                    std::cerr<<"AO reset retained stale history\n";return false;
                }
            }
            if(frame.motion&&prior&&prior->motion) {
                for(unsigned y=4;y+4<height_;y+=2)for(unsigned x=4;x+4<width_;x+=2) {
                    const auto index=std::size_t(y)*width_+x;const float z=current[2][index];if(z>=19.999f)continue;
                    const auto& c=frame.camera;const auto& p=prior->camera;
                    const std::array<float,3> view{((x+.5f)*2/width_-1)*.75f*c[3]*z,(1-(y+.5f)*2/height_)*.75f*z,z};
                    std::array<float,3> delta{},old{};
                    for(unsigned d=0;d<3;++d)delta[d]=c[d]+c[4+d]*view[0]+c[8+d]*view[1]+c[12+d]*view[2]-p[d];
                    for(unsigned axis=0;axis<3;++axis)for(unsigned d=0;d<3;++d)old[axis]+=delta[d]*p[4+axis*4+d];
                    if(old[2]<=0)continue;
                    const float px=(old[0]/(.75f*p[3]*old[2])*.5f+.5f)*width_-.5f;
                    const float py=(-old[1]/(.75f*old[2])*.5f+.5f)*height_-.5f;
                    const int bx=int(std::floor(px)),by=int(std::floor(py));if(bx<2||by<2||bx+2>=int(width_)||by+2>=int(height_))continue;
                    float raw=0,stable=0;bool visible=true;
                    for(unsigned dy=0;dy<2;++dy)for(unsigned dx=0;dx<2;++dx) {
                        const auto tap=std::size_t(by+dy)*width_+bx+dx;
                        if(std::abs(previous[2][tap]-old[2])>old[2]*.003f)visible=false;
                        const float weight=(dx?px-bx:1-(px-bx))*(dy?py-by:1-(py-by));
                        raw+=previous[0][tap]*weight;stable+=previous[1][tap]*weight;
                    }
                    if(!visible||std::min(raw,current[0][index])>.95f)continue;
                    spatialError+=std::abs(current[0][index]-raw);temporalError+=std::abs(current[1][index]-stable);++compared;
                }
            }
            previous=std::move(current);prior=&frame;
        }
        std::cout<<"AO flight reprojection: samples="<<compared<<", spatial MAE="<<spatialError/std::max(std::size_t(1),compared)
            <<", stabilized MAE="<<temporalError/std::max(std::size_t(1),compared)<<", history resets="<<resets<<"\n";
        if(compared<1000||resets!=7||spatialError<.001||temporalError>=spatialError*.85) {
            std::cerr<<"AO flight stability regression failed\n";return false;
        }
        std::cout<<"AO moving-camera GPU self-test passed\n";return true;
    }
};
}
