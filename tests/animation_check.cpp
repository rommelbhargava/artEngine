#include <art/animation/Animation.hpp>
#include <cassert>
#include <cmath>
int main(){using namespace art::animation;assert(std::abs(Sample({{1,10},{0,0},{2,20}},.5f)-5)<1e-5f);assert(Sample({},1)==0);Playback p(2);p.Advance(2.5f);assert(std::abs(p.time()-.5f)<1e-5f);return 0;}
