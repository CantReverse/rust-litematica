#pragma once
#include "building_piece.h"

namespace model_surface {
struct Grade {const char* name;std::array<float,3> color;};
inline constexpr Grade grades[]{
    {"Twig",{.70f,.57f,.34f}}, {"Wood",{.60f,.38f,.20f}},
    {"Stone",{.68f,.70f,.66f}}, {"Metal",{.58f,.45f,.41f}},
    {"HQM",{.36f,.47f,.55f}}
};
// Opposite the installed prefab's DirectionProperties forward vector.
// The wall wallpaper/soft-side mesh independently confirms local -X.
// Zero-volume frame protection and pieces without a direction are unmarked.
// Twig has an orientation, but is not labelled as having a protected hard face.
// See surface-evidence.json and the unmodified source exports alongside it.
inline blueprint::Vec3 softNormal(int role,int grade){
    if(grade<=0)return {};
    switch(role){
    case building_piece::Wall:case building_piece::Doorway:case building_piece::HalfWall:
    case building_piece::LowWall:case building_piece::Window:return {-1,0,0};
    case building_piece::Foundation:case building_piece::TriangleFoundation:return {0,1,0};
    case building_piece::Floor:case building_piece::TriangleFloor:case building_piece::TriangleFloorFrame:return {0,-1,0};
    case building_piece::Roof:return {0,-.70710678,-.70710678};
    case building_piece::TriangleRoof:return {0,-.652771,-.757555};
    default:return {};
    }
}
}
