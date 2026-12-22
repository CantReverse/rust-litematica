#pragma once
namespace frame_continuity {
static bool transient(const std::string& error) {
    return error=="CAMERA_INPUTS_CHANGED"||error=="CAMERA_PROJECTION_CHANGED"||error=="CAMERA_NONJITTERED_PROJECTION_CHANGED"||
        error=="CAMERA_TRANSFORM_CHANGED"||error=="CAMERA_TRANSFORM_HEADER_CHANGED"||
        error=="CAMERA_TRANSFORM_PENDING_OR_UNAVAILABLE"||error=="CAMERA_LENS_MODE_UNSUPPORTED_OR_INVALID";
}
struct Camera {
    camera_candidate::Frame value; ULONGLONG tick=0; bool present=false;
    void accept(const camera_candidate::Frame& frame,ULONGLONG now){value=frame;tick=now;present=true;}
    bool fallback(const std::string& error,ULONGLONG now,camera_candidate::Frame& result) {
        if (!transient(error)) {present=false;return false;}
        if (!present||now<tick||now-tick>150) return false;
        result=value;return true;
    }
    void clear(){present=false;}
};
static bool worldFresh(bool present,ULONGLONG tick,ULONGLONG now){return present&&now>=tick&&now-tick<=1200;}
}
