#pragma once
#include "blueprint_core.h"
#include <array>
#include <algorithm>
namespace building_piece {
enum Role {Foundation,Wall,Doorway,Floor,TriangleFoundation,HalfWall,LowWall,Window,WallFrame,TriangleFloor,FloorFrame,TriangleFloorFrame,Roof,TriangleRoof,Steps,Ramp,StairsL,StairsU,SpiralStairs,TriangleSpiralStairs};
struct Definition {const char* path;Role role;};
inline constexpr Definition definitions[]={
    {"assets/prefabs/building core/foundation/foundation.prefab",static_cast<Role>(0)},
    {"assets/prefabs/building core/wall/wall.prefab",static_cast<Role>(1)},
    {"assets/prefabs/building core/wall.doorway/wall.doorway.prefab",static_cast<Role>(2)},
    {"assets/prefabs/building core/floor/floor.prefab",static_cast<Role>(3)},
    {"assets/prefabs/building core/foundation.triangle/foundation.triangle.prefab",static_cast<Role>(4)},
    {"assets/prefabs/building core/wall.half/wall.half.prefab",static_cast<Role>(5)},
    {"assets/prefabs/building core/wall.low/wall.low.prefab",static_cast<Role>(6)},
    {"assets/prefabs/building core/wall.window/wall.window.prefab",static_cast<Role>(7)},
    {"assets/prefabs/building core/wall.frame/wall.frame.prefab",static_cast<Role>(8)},
    {"assets/prefabs/building core/floor.triangle/floor.triangle.prefab",static_cast<Role>(9)},
    {"assets/prefabs/building core/floor.frame/floor.frame.prefab",static_cast<Role>(10)},
    {"assets/prefabs/building core/floor.triangle.frame/floor.triangle.frame.prefab",static_cast<Role>(11)},
    {"assets/prefabs/building core/roof/roof.prefab",static_cast<Role>(12)},
    {"assets/prefabs/building core/roof.triangle/roof.triangle.prefab",static_cast<Role>(13)},
    {"assets/prefabs/building core/foundation.steps/foundation.steps.prefab",static_cast<Role>(14)},
    {"assets/prefabs/building core/ramp/ramp.prefab",static_cast<Role>(15)},
    {"assets/prefabs/building core/stairs.l/block.stair.lshape.prefab",static_cast<Role>(16)},
    {"assets/prefabs/building core/stairs.u/block.stair.ushape.prefab",static_cast<Role>(17)},
    {"assets/prefabs/building core/stairs.spiral/block.stair.spiral.prefab",static_cast<Role>(18)},
    {"assets/prefabs/building core/stairs.spiral.triangle/block.stair.spiral.triangle.prefab",static_cast<Role>(19)},
};
static int role(const std::string& path){for(const auto& d:definitions)if(path==d.path)return d.role;return -1;}
static bool foundation(int r){return r==Foundation||r==TriangleFoundation;}
static bool triangle(int r){return r==TriangleFoundation||r==TriangleFloor||r==TriangleFloorFrame||r==TriangleRoof||r==TriangleSpiralStairs;}
static int symmetry(int r){return r==Foundation||r==Floor||r==FloorFrame?4:r==TriangleFoundation||r==TriangleFloor||r==TriangleFloorFrame?1:1;}
static int family(int r){if(foundation(r))return 0;if(r==Wall||r==Doorway||r==HalfWall||r==LowWall||r==Window||r==WallFrame)return 1;if(r==Floor||r==FloorFrame)return 2;if(r==TriangleFloor||r==TriangleFloorFrame)return 3;return r+10;}
static int priority(int r){return foundation(r)?0:r==Roof||r==TriangleRoof?30:r==Floor||r==TriangleFloor||r==FloorFrame||r==TriangleFloorFrame?20:10;}
static double height(int r){return r==HalfWall?1.5:r==LowWall?1.0:3.0;}
struct Box {blueprint::Vec3 low,high;};
static std::vector<Box> boxes(int r){
 const double h=height(r);
 switch(r){
 case Foundation:return {{{-1.5,-0.35,-1.5},{1.5,0,1.5}}};
 case Wall:case HalfWall:case LowWall:return {{{-0.12,0,-1.5},{0.12,h,1.5}}};
 case Doorway:return {{{-0.12,0,-1.5},{0.12,3,-0.6}},{{-0.12,0,0.6},{0.12,3,1.5}},{{-0.12,2.1,-0.6},{0.12,3,0.6}}};
 case Window:return {{{-0.12,0,-1.5},{0.12,3,-0.6}},{{-0.12,0,0.6},{0.12,3,1.5}},{{-0.12,0,-0.6},{0.12,1,0.6}},{{-0.12,2.1,-0.6},{0.12,3,0.6}}};
 case WallFrame:return {{{-0.12,0,-1.5},{0.12,3,-1.35}},{{-0.12,0,1.35},{0.12,3,1.5}},{{-0.12,2.85,-1.35},{0.12,3,1.35}}};
 case Floor:return {{{-1.5,-0.08,-1.5},{1.5,0.08,1.5}}};
 case FloorFrame:return {{{-1.5,-0.08,-1.5},{-1.3,0.08,1.5}},{{1.3,-0.08,-1.5},{1.5,0.08,1.5}},{{-1.3,-0.08,-1.5},{1.3,0.08,-1.3}},{{-1.3,-0.08,1.3},{1.3,0.08,1.5}}};
 default:return {};
 }
}
}
