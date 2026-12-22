#pragma once

// Read-only Unity cursor state. The internal-call registration pairs
// UnityEngine.Cursor::get_lockState with RVA B49D0 in the supported UnityPlayer.
// Its complete getter reads ScreenManager (221D1A0), offset 20h.
namespace game_ui_visibility {
inline bool gameplay(unsigned requested,unsigned effective,unsigned overrides){
    return requested==1&&effective==1&&overrides==0;
}
inline bool guard(U unity){
    return capture_test::codeProbe(unity,0xB49D0,{0x48,0x8b,0x05,0xc9,0x87,0x16,0x02,0x8b,0x40,0x20,0xc3},"Unity cursor lock getter");
}
inline bool gameplay(U unity){
    U manager=0,again=0;unsigned values[3]{},check[3]{};
    if(!read(unity+0x221D1A0,manager)||!pointer(manager)||!read(manager+0x20,values)||
       !read(manager+0x20,check)||std::memcmp(values,check,sizeof(values))||
       !read(unity+0x221D1A0,again)||again!=manager)return false;
    return gameplay(values[0],values[1],values[2]);
}
}
