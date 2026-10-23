#include <art/animation/Animation.hpp>
#include <cassert>
#include <cmath>
#include <vector>
int main(){using namespace art::animation;using art::scene::Transform;using art::scene::Vec3;
 assert(std::abs(Sample({{1,10},{0,0},{2,20}},.5f)-5)<1e-5f);assert(Sample({},1)==0);Playback p(2);p.Advance(2.5f);assert(std::abs(p.time()-.5f)<1e-5f);
 Clip clip;clip.duration=2.0F;clip.joints={{{{0.0F,Transform{{0,0,0},{0,0,0,1},{1,1,1}}},{1.0F,Transform{{10,2,0},{0,0,0,1},{2,2,2}}}}}};clip.morphs={{{{0.0F,0.0F},{1.0F,1.0F}}}};
 const Pose mid=Evaluate(clip,0.5F);assert(std::abs(mid.joints[0].translation.x-5.0F)<1e-5F);assert(std::abs(mid.joints[0].scale.x-1.5F)<1e-5F);assert(std::abs(mid.morph_weights[0]-.5F)<1e-5F);
 const Pose end=Evaluate(clip,2.5F);assert(std::abs(end.joints[0].translation.x-5.0F)<1e-5F);const Pose blended=Blend(Pose{{Transform{{0,0,0},{0,0,0,1},{1,1,1}}},{0.0F}},mid,.5F);assert(std::abs(blended.joints[0].translation.x-2.5F)<1e-5F);
 Player player;player.SetClip(&clip);player.Advance(.5F);assert(std::abs(player.time()-.5F)<1e-5F);assert(std::abs(player.Previous().joints[0].translation.x)<1e-5F);player.Cancel();player.Advance(1.0F);assert(player.cancelled());assert(std::abs(player.time())<1e-5F);
 art::scene::Scene scene;auto entity=scene.CreateEntity("animated");assert(entity);std::vector<art::scene::EntityId> ids{entity.Value()};assert(ApplyToScene(scene,ids,mid));auto info=scene.Inspect(entity.Value());assert(info&&std::abs(info.Value().local_transform.translation.x-5.0F)<1e-5F);return 0;}
