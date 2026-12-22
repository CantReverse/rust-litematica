#include "auto_aim.h"
#include <iostream>
int main() {
 unsigned failures=0;auto check=[&](bool v){if(!v)++failures;};
 check(auto_aim::step(180)==24&&auto_aim::step(-180)==-24&&auto_aim::step(1)==1&&auto_aim::step(0.1)==0);
 blueprint::Piece support;support.prefab="assets/prefabs/building core/foundation/foundation.prefab";
 auto foundation=support;foundation.position={3,0,0};
 auto wall=support;wall.prefab="assets/prefabs/building core/wall/wall.prefab";wall.position={1.5,0,0};
 std::vector<blueprint::Piece> plans{foundation,wall},observed{support};std::vector<preview::Match> states(2);blueprint::Vec3 eye{1,1,0};
 check(auto_aim::select(plans,states,eye,observed)==0);
 check(auto_aim::select(plans,states,eye)==-1);
 states[0].state=preview::State::NeedsUpgrade;check(auto_aim::select(plans,states,eye,observed)==1);
 states[0].state=preview::State::Missing;check(auto_aim::next(1,plans,states,eye,observed)==0);
 plans[0].position={10,0,0};check(auto_aim::select(plans,states,eye,observed)==1);plans[0]=foundation;
 auto blocker=wall;blocker.position={2,0,0};observed.push_back(blocker);
 check(auto_aim::select(plans,states,eye,observed)==1);check(auto_aim::next(0,plans,states,eye,observed)==1);
 observed={support};auto offGrid=foundation;offGrid.position.z=0.2;check(!placement_preflight::supported(offGrid,observed));
 auto wrongHeight=wall;wrongHeight.position.y=3;check(!placement_preflight::supported(wrongHeight,observed));
 auto rotatedWall=wall;rotatedWall.rotation=preview::yaw(90);check(!placement_preflight::supported(rotatedWall,observed));
 auto turnedSupport=support;turnedSupport.rotation=preview::yaw(35);
 auto turnedWall=wall;turnedWall.position=blueprint::rotate(turnedSupport.rotation,wall.position);turnedWall.rotation=turnedSupport.rotation;
 check(placement_preflight::supported(turnedWall,{turnedSupport}));
 auto doorway=wall;doorway.position={};doorway.prefab="assets/prefabs/building core/wall.doorway/wall.doorway.prefab";
 check(placement_preflight::clear({-2,1,0},{2,1,0},{doorway}));
 check(!placement_preflight::clear({-2,1,1},{2,1,1},{doorway}));
 check(!placement_preflight::clear({-2,2.5,0},{2,2.5,0},{doorway}));
 check(auto_aim::select(plans,{},eye,observed)==-1);
 std::cout<<"Steering, support/rotation/height/adjacency, known-wall obstruction, doorway openings, priority: failures="<<failures<<"\n";
 return failures?1:0;
}
