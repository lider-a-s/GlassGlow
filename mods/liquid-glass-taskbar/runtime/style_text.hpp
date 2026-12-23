// Style text (2026-12-23): the key=value tokens of %LOCALAPPDATA%\GlassGlow\style.txt and of '--style' arguments,
// in one place so the session host writes them and the runtime applies a change the panel saved to the file. The
// panel runs with the user's ordinary rights, so it cannot write the session's channel across the integrity boundary
// (it logged "FAIL session not found" at 11:45 on 2026-12-23); the file is the live path instead.
#pragma once
#include "glass_style.hpp"
#include <string>
#include <string_view>
#include <stdexcept>
#include <cwctype>
#include <cmath>
// The fixed presets, offered as read-only style profiles. "default" is another name for taskbar.
inline bool builtin_style(std::wstring_view name,lg_style::GlassStyle& out) {
    std::wstring lower(name); for(auto& c:lower) c=wchar_t(std::towlower(c));
    if(lower==L"taskbar" || lower==L"default") out=lg_style::GlassStyle{}; else if(lower==L"site") out=lg_style::site();
    else if(lower==L"crystal") out=lg_style::crystal(); else if(lower==L"silk") out=lg_style::silk();
    else if(lower==L"liquid") out=lg_style::liquid(); else if(lower==L"prism") out=lg_style::prism(); else return false;
    return true;
}
inline constexpr wchar_t const* builtin_names[]{L"taskbar",L"site",L"crystal",L"silk",L"liquid",L"prism"};
inline void apply_style_argument(lg_style::GlassStyle& s,std::wstring_view argument) {
    if(argument==L"reset") { s=lg_style::GlassStyle{}; return; }
    const auto split=argument.find(L'='); if(split==std::wstring_view::npos) throw std::runtime_error("style argument must be key=value");
    const auto key=argument.substr(0,split); const std::wstring value(argument.substr(split+1));
    if(key==L"preset") {
        // A preset is a look: quality, battery_saver, follow and backdrop stay as they are.
        lg_style::GlassStyle preset; if(!builtin_style(value,preset)) throw std::runtime_error("unknown preset");
        s=lg_style::with_look(s,preset); return;
    }
    if(key==L"backdrop") {
        if(value==L"auto") s.backdrop=lg_style::Backdrop::automatic; else if(value==L"live") s.backdrop=lg_style::Backdrop::live;
        else if(value==L"still") s.backdrop=lg_style::Backdrop::still; else throw std::runtime_error("unknown backdrop (auto, live, still)"); return;
    }
    // With backdrop auto: a screen recording by another application also keeps the still backdrop.
    if(key==L"backdrop_recording" && (value==L"on" || value==L"off")) { s.backdrop_recording=value==L"on"; return; }
    // Taskbar auto-hide support: on keeps the glass through Windows' hide/reveal; off leaves the taskbar native in auto-hide.
    if(key==L"auto_hide" && (value==L"on" || value==L"off")) { s.auto_hide=value==L"on"; return; }
    // Shape presets for the bar and the flyout: round (capsule, hover drop, round highlights) or
    // classic (the native 8 DIP corner, native-shaped hover and highlights).
    if(key==L"corners") {
        if(value==L"round") { s.radius=lg_style::GlassStyle{}.radius; s.hover_drop=1; } else if(value==L"classic") { s.radius=8.0F; s.hover_drop=2; } else throw std::runtime_error("unknown corners"); return;
    }
    // Glass presets for Task View: blurred or unblurred wallpaper behind the glass.
    if(key==L"blur") {
        if(value==L"on") s.backdrop_blur=1; else if(value==L"off") s.backdrop_blur=0; else throw std::runtime_error("unknown blur"); return;
    }
    // Task View trial: the glass follows the windows (on) or waits for the layout to rest (off).
    if(key==L"follow" && (value==L"on" || value==L"off")) { s.follow=value==L"on"; return; }
    // Quality profile (frame cap and Task View follow) and the opt-in switch to power-saver on battery.
    if(key==L"quality") {
        if(value==L"custom") s.quality=lg_style::Quality::custom; else if(value==L"visual-first") s.quality=lg_style::Quality::visual_first;
        // "balanced" is the former name of this profile; styles saved before 2026-11-17 hold it.
        else if(value==L"power-saver" || value==L"balanced") s.quality=lg_style::Quality::power_saver;
        else throw std::runtime_error("unknown quality (custom, visual-first, power-saver)"); return;
    }
    if(key==L"battery_saver" && (value==L"on" || value==L"off")) { s.battery_saver=value==L"on"; return; }
    if(key==L"profile") {
        if(value==L"bevel") s.profile=lg_style::Profile::bevel; else if(value==L"rounded") s.profile=lg_style::Profile::rounded;
        else if(value==L"soft") s.profile=lg_style::Profile::soft; else if(value==L"hyperbolic") s.profile=lg_style::Profile::hyperbolic;
        else throw std::runtime_error("unknown profile"); return;
    }
    if(key==L"tint_mode") {
        if(value==L"inverted") s.inverted_tint=1; else if(value==L"follow-theme") s.inverted_tint=0; else throw std::runtime_error("unknown tint_mode"); return;
    }
    if(key==L"theme") {
        if(value==L"system") s.theme=lg_style::Theme::system; else if(value==L"dark") s.theme=lg_style::Theme::dark;
        else if(value==L"light") s.theme=lg_style::Theme::light; else throw std::runtime_error("unknown theme"); return;
    }
    wchar_t* end{}; const float number=std::wcstof(value.c_str(),&end);
    if(value.empty() || !end || *end) throw std::runtime_error("style value must be a number");
    struct Field { wchar_t const* name; float lg_style::GlassStyle::* member; };
    static constexpr Field fields[]{{L"ior",&lg_style::GlassStyle::ior},{L"thickness",&lg_style::GlassStyle::thickness},
        {L"roughness",&lg_style::GlassStyle::roughness},{L"dispersion",&lg_style::GlassStyle::dispersion},{L"tint",&lg_style::GlassStyle::tint},
        {L"shoulder",&lg_style::GlassStyle::shoulder},{L"edge",&lg_style::GlassStyle::edge},{L"bias",&lg_style::GlassStyle::bias},
        {L"exponent",&lg_style::GlassStyle::exponent},{L"front",&lg_style::GlassStyle::front},{L"scene_distance",&lg_style::GlassStyle::scene_distance},
        {L"radius",&lg_style::GlassStyle::radius},{L"reflection",&lg_style::GlassStyle::reflection},{L"light_x",&lg_style::GlassStyle::light_x},
        {L"light_y",&lg_style::GlassStyle::light_y},{L"compact_roughness",&lg_style::GlassStyle::compact_roughness},
        {L"compact_tint",&lg_style::GlassStyle::compact_tint},{L"light_tint",&lg_style::GlassStyle::light_tint},{L"fake_tint",&lg_style::GlassStyle::fake_tint},{L"island_merge",&lg_style::GlassStyle::island_merge},
        {L"pill_merge",&lg_style::GlassStyle::pill_merge},{L"compact_depth",&lg_style::GlassStyle::compact_depth},{L"island_padding",&lg_style::GlassStyle::island_padding}};
    if(key==L"refraction") { s.refraction=number!=0; return; }
    if(key==L"hover_drop") { s.hover_drop=number>=2 ? 2 : number!=0; return; }
    if(key==L"edge_mirror") { s.edge_mirror=number!=0; return; }
    if(key==L"backdrop_blur") { s.backdrop_blur=number!=0; return; }
    if(key==L"follow") { s.follow=number!=0; return; }
    if(key==L"battery_saver") { s.battery_saver=number!=0; return; }
    if(key==L"backdrop_recording") { s.backdrop_recording=number!=0; return; }
    if(key==L"auto_hide") { s.auto_hide=number!=0; return; }
    for(auto const& field:fields) if(key==field.name) { s.*field.member=number; return; }
    throw std::runtime_error("unknown style key");
}
