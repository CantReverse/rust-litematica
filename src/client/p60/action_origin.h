#pragma once
namespace action_origin {
inline U imageBase=0,unityBase=0;
using Reader=bool(*)(camera_candidate::Frame&);
inline Reader testReader=nullptr;
static bool configured(){return testReader||(imageBase&&unityBase);}
static bool sample(camera_candidate::Frame& frame) {
    if(testReader)return testReader(frame);
    if(!configured())return false;
    struct Quiet {bool previous=diagnostic::silent;Quiet(){diagnostic::silent=true;}~Quiet(){diagnostic::silent=previous;}} quiet;
    std::string error;
    for(unsigned i=0;i<4;++i)if(camera_candidate::frame(imageBase,unityBase,frame,error,true))return true;
    return false;
}
static bool position(blueprint::Vec3& point){camera_candidate::Frame frame;if(!sample(frame))return false;point=frame.position;return blueprint::finite(point);}
}
