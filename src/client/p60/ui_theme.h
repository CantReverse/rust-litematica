#pragma once
#include "drizzy/ui.h"

// Presentation tokens shared by the workspace and its in-game status strip.
namespace builder_ui {
inline const auto background=drizzy::Rgba(28,29,28);
inline const auto sidebar=drizzy::Rgba(23,24,23);
inline const auto surface=drizzy::Rgba(39,40,38);
inline const auto hover=drizzy::Rgba(51,52,48);
inline const auto border=drizzy::Rgba(61,62,56);
inline const auto text=drizzy::Rgba(239,237,229);
inline const auto muted=drizzy::Rgba(166,168,157);
inline const auto accent=drizzy::Rgba(222,161,111);
inline const auto accentHover=drizzy::Rgba(238,180,132);
inline const auto ink=drizzy::Rgba(37,28,22);
inline const auto success=drizzy::Rgba(157,196,159);
inline const auto warning=drizzy::Rgba(232,190,113);
inline const auto error=drizzy::Rgba(239,151,139);
inline const auto previewEdge=drizzy::Rgba(89,87,77);
inline drizzy::Color thumbnailFill(float shade) {
    return drizzy::Rgba(static_cast<uint8_t>(207*shade),static_cast<uint8_t>(195*shade),static_cast<uint8_t>(167*shade),255);
}

inline drizzy::Font* addFont(drizzy::FontAtlas& atlas) {
    // A native Windows UI face; the embedded font remains the portable fallback.
    auto* font=atlas.AddFontFromFile("C:/Windows/Fonts/segoeui.ttf");
    return font?font:atlas.AddFontDefault();
}
inline void apply(drizzy::Ui& ui,drizzy::Font* font) {
    auto& s=ui.Style();s.ApplyTheme(drizzy::UiTheme::Dark);s.ApplyLook(drizzy::UiLook::Flat);
    s.font=font;s.fontSize=15;s.windowPadding={20,18};s.itemSpacing={10,8};s.framePadding={12,8};
    s.windowRounding=8;s.frameRounding=4;s.windowBorderSize=0;s.frameBorderSize=0;
    s.frameShape=drizzy::FrameShape::Filled;s.titleShape=drizzy::TitleShape::Bar;
    s.scrollbarSize=8;s.scrollbarRounding=4;s.grabRounding=3;
    const auto set=[&](drizzy::UiColor c,drizzy::Color value){s.colors[static_cast<std::size_t>(c)]=value;};
    set(drizzy::UiColor::WindowBg,background);set(drizzy::UiColor::ChildBg,background);
    set(drizzy::UiColor::PopupBg,surface);set(drizzy::UiColor::Text,text);set(drizzy::UiColor::TextDisabled,muted);
    set(drizzy::UiColor::TitleBg,sidebar);set(drizzy::UiColor::TitleBgActive,sidebar);
    set(drizzy::UiColor::Border,border);set(drizzy::UiColor::Separator,border);
    for(auto c:{drizzy::UiColor::Button,drizzy::UiColor::FrameBg,drizzy::UiColor::Header})set(c,surface);
    for(auto c:{drizzy::UiColor::ButtonHovered,drizzy::UiColor::FrameBgHovered,drizzy::UiColor::HeaderHovered})set(c,hover);
    for(auto c:{drizzy::UiColor::ButtonActive,drizzy::UiColor::FrameBgActive,drizzy::UiColor::HeaderActive})set(c,drizzy::Rgba(75,63,49));
    for(auto c:{drizzy::UiColor::CheckMark,drizzy::UiColor::SliderGrab,drizzy::UiColor::SliderGrabActive,drizzy::UiColor::PlotHistogram})set(c,accent);
    set(drizzy::UiColor::AccentText,ink);set(drizzy::UiColor::TextSelectedBg,drizzy::Rgba(121,85,57));
    set(drizzy::UiColor::ScrollbarBg,background);set(drizzy::UiColor::ScrollbarGrab,border);
    set(drizzy::UiColor::ScrollbarGrabHovered,muted);set(drizzy::UiColor::ScrollbarGrabActive,accent);
    set(drizzy::UiColor::ResizeGrip,border);set(drizzy::UiColor::ResizeGripHovered,accentHover);set(drizzy::UiColor::ResizeGripActive,accent);
}
inline bool primary(drizzy::Ui& ui,std::string_view label,drizzy::Vec2 size={-1,36}) {
    ui.PushStyleColor(drizzy::UiColor::Button,accent);ui.PushStyleColor(drizzy::UiColor::ButtonHovered,accentHover);
    ui.PushStyleColor(drizzy::UiColor::ButtonActive,drizzy::Rgba(200,139,91));ui.PushStyleColor(drizzy::UiColor::Text,ink);
    const bool clicked=ui.Button(label,size);ui.PopStyleColor(4);return clicked;
}
inline void heading(drizzy::Ui& ui,std::string_view title,std::string_view description) {
    ui.PushFont(ui.Style().font,26);ui.Text(title);ui.PopFont();
    ui.PushStyleColor(drizzy::UiColor::Text,muted);ui.TextWrapped(description);ui.PopStyleColor();ui.Dummy({0,ui.Style().itemSpacing.y<=6?4.0f:10.0f});
}
inline void section(drizzy::Ui& ui,std::string_view title) {
    ui.Dummy({0,ui.Style().itemSpacing.y<=6?4.0f:8.0f});ui.PushFont(ui.Style().font,17);ui.Text(title);ui.PopFont();
}
inline std::string fit(const drizzy::Font& font,std::string value,float size,float width) {
    if(font.MeasureText(value,size).x<=width)return value;
    while(!value.empty()&&font.MeasureText(value+"...",size).x>width){
        // Trim a complete UTF-8 code point, never half of a filename character.
        std::size_t end=value.size()-1;while(end>0&&(static_cast<unsigned char>(value[end])&0xc0)==0x80)--end;value.resize(end);
    }
    return value+"...";
}
inline void status(drizzy::DrawList& draw,const drizzy::Font& font,int width,int height,const std::string& value) {
    std::string display=value;
    const auto rename=[&](std::string_view from,std::string_view to){std::size_t at=0;while((at=display.find(from,at))!=std::string::npos){display.replace(at,from.size(),to);at+=to.size();}};
    rename("Keybinds and Transform in menu","Placement and keybinds in menu");
    rename("Extraction tab","Capture workspace");
    const float panelWidth=(std::min)(790.0f,static_cast<float>(width)-32);
    const float wrap=panelWidth-32;
    const auto split=display.find('\n');const std::string title=display.substr(0,split);
    const std::string detail=split==std::string::npos?"":display.substr(split+1);
    const float titleHeight=font.MeasureText(title,15,wrap,1.2f).y;
    const float detailHeight=detail.empty()?0:font.MeasureText(detail,13,wrap,1.2f).y;
    const float panelHeight=(std::min)(static_cast<float>(height)-32,titleHeight+detailHeight+38);
    draw.AddRectFilled({16,16,16+panelWidth,16+panelHeight},drizzy::Rgba(28,29,28,238),6);
    drizzy::TextStyle titleStyle;titleStyle.color=text;titleStyle.wrapWidth=wrap;titleStyle.lineSpacing=1.2f;
    draw.AddText(font,15,{32,28},title,titleStyle);
    drizzy::TextStyle detailStyle=titleStyle;detailStyle.color=muted;
    if(!detail.empty())draw.AddText(font,13,{32,36+titleHeight},detail,detailStyle);
}
}
