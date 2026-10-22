#include <art/qhwi-adapter/Capabilities.hpp>
#include <cstdlib>
#include <iostream>
using namespace art::qhwi_adapter;
int main() {
    unsigned checks=0;auto check=[&](bool ok){++checks;if(!ok){std::cerr<<"Capability check failed: "<<checks<<"\n";std::exit(1);}};
    BackendCapabilities c;check(!c.SupportsSharedDepth()&&!c.SupportsXeGtao());
    c.graphics_queue=true;c.compute_on_graphics_queue=true;
    c.formats={{"D32Float",true,false,false,true,true,true},{"R32Float",true,true,true,false,true,true},
        {"R32Uint",true,true,false,false,false,false},{"R8Unorm",true,true,false,false,true,true},{"RGBA32Float",true,true,false,false,true,true}};
    check(c.SupportsSharedDepth()&&!c.SupportsXeGtao());
    c.integer_gather_tested=true;c.integer_gather_execution_validated=true;check(c.SupportsXeGtao());
    for(unsigned i=1;i<c.formats.size();++i) {
        auto missing=c;missing.formats[i].sampled=false;check(!missing.SupportsXeGtao());
        missing=c;missing.formats[i].storage=false;check(!missing.SupportsXeGtao());
    }
    auto missing=c;missing.formats[0].depth_attachment=false;check(!missing.SupportsSharedDepth());
    missing=c;missing.formats[1].color_attachment=false;check(!missing.SupportsSharedDepth());
    missing=c;missing.compute_on_graphics_queue=false;check(missing.SupportsSharedDepth()&&!missing.SupportsXeGtao());
    missing=c;missing.graphics_queue=false;check(!missing.SupportsSharedDepth()&&!missing.SupportsXeGtao());
    for(unsigned i:{1u,3u}){missing=c;missing.formats[i].gather_operation=false;check(!missing.SupportsXeGtao());}
    missing=c;missing.formats[1].sample_operation=false;check(!missing.SupportsXeGtao());
    missing=c;missing.integer_gather_execution_validated=false;missing.formats[2].gather_operation=true;
    check(!missing.SupportsXeGtao()); // Failed execution overrides reported support.
    // Native RT support must never advertise an unimplemented DDGI path.
    c.ray_queries=true;c.ray_pipelines=true;
    const auto report=DescribeCapabilities(c);
    check(report.find("\"ddgi\": false")!=std::string::npos);
    check(report.find("\"ray_queries\": true")!=std::string::npos);
    check(report.find("\"dedicated_video_bytes\": null")!=std::string::npos);
    c.formats[0].name="quote\"slash\\line\n";
    check(DescribeCapabilities(c).find("quote\\\"slash\\\\line\\u000a")!=std::string::npos);
    std::cout<<checks<<" capability contract checks passed\n";
}
