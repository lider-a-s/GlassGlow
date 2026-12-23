// Liquid Glass tray panel (0.2.1-preview.1; docs/tray-panel-plan-2026-12-10.md, S3, and the design note
// tray-panel-s1-2026-12-10.md): the icon in the notification area, its state, and its menu. The settings window
// (window.hpp) is S4 and S5.
//
// It reads, and never copies the logic of, what is there:
//   - the keeper's files in %LOCALAPPDATA%\GlassGlow\always-on (state.json, session.json, consent.json) and the shell
//     glass's (shell-glass\state.json), watched with ReadDirectoryChangesW and read again every 5 s;
//   - the running session's control channel, read-only (P3; control_channel.hpp, whose version check keeps the panel off
//     a channel of another layout);
//   - the DWM adapter's events (Local\LiquidGlassDwm.Refresh and .Blind).
// It changes things only through the existing commands, on a worker thread: session_host.exe --command (the running
// session), session_host.exe --style / --style-profile (the saved style, while paused: P1), always_on.ps1 and
// startup.ps1 (pause, resume, start at sign-in on and off: P4).
//
//   GlassGlow.exe [--sign-in]              the tray icon (one per user session). With nothing set up, a first start opens
//                                         the window on its Set up page (D5). --sign-in: started by startup.ps1 launch
//                                         at sign-in, after its hash check (S7); a second one exits without a word.
//   GlassGlow.exe --do COMMAND [ARG]       sent to the running panel: open, menu, pause, resume, profile NAME,
//                                         backdrop auto|live|still, signin on|off, refresh, quit; the window's
//                                         commands (S4 to S6): close, surface, style, look KEY=VALUE ..., dwm ...,
//                                         profile-save, profile-rename, profile-delete, retry, logs, dumps, report;
//                                         S7: setup fps=N shell=0|1 flyouts=0|1 banners=0|1 jumplists=0|1 dwm=0|1,
//                                         remove, disclosure, folder
// The panel writes %LOCALAPPDATA%\GlassGlow\panel-log.txt.
#include <windows.h>
#include <winhttp.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <knownfolders.h>
#include <commctrl.h>
#include <unknwn.h>
#include <bcrypt.h>
#undef GetCurrentTime
#include <winrt/base.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>
#include "strings.hpp"
#include "control_channel.hpp"
#include "surface_families.hpp"
#include "look_keys.hpp"
#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <cwctype>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace json = winrt::Windows::Data::Json;

// ---- paths and small helpers
static std::wstring g_data, g_state_dir, g_root, g_log_path;
// Started at sign-in (--sign-in): until the keeper is seen, or for 3 minutes, a glass not yet running is starting, not
// off. startup.ps1 launch starts the panel first, then waits for the taskbar and 15 s more before the keeper (S9, the
// 24H2 VM: "off" for 15 s after every sign-in).
static ULONGLONG g_sign_in_until{};
static std::mutex g_log_lock;
static void log_line(std::wstring const& text) {
    std::lock_guard lock(g_log_lock);
    if(g_log_path.empty()) return;
    WIN32_FILE_ATTRIBUTE_DATA info{};
    if(GetFileAttributesExW(g_log_path.c_str(),GetFileExInfoStandard,&info) && info.nFileSizeLow>262144) MoveFileExW(g_log_path.c_str(),(g_log_path+L".old").c_str(),MOVEFILE_REPLACE_EXISTING);
    SYSTEMTIME t{}; GetLocalTime(&t); wchar_t stamp[40]{};
    swprintf_s(stamp,L"%04u-%02u-%02u %02u:%02u:%02u.%03u ",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds);
    const std::wstring line=std::wstring(stamp)+text+L"\r\n";
    const int n=WideCharToMultiByte(CP_UTF8,0,line.c_str(),int(line.size()),nullptr,0,nullptr,nullptr);
    std::string bytes(size_t(n),'\0'); WideCharToMultiByte(CP_UTF8,0,line.c_str(),int(line.size()),bytes.data(),n,nullptr,nullptr);
    const HANDLE f=CreateFileW(g_log_path.c_str(),FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_ALWAYS,0,nullptr);
    if(f!=INVALID_HANDLE_VALUE) { DWORD w{}; WriteFile(f,bytes.data(),DWORD(bytes.size()),&w,nullptr); CloseHandle(f); }
}
static std::wstring widen(std::string const& s) {
    const int n=MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),nullptr,0);
    std::wstring out(size_t(n),L'\0'); MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),out.data(),n); return out;
}
static std::string narrow(std::wstring const& s) {
    const int n=WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);
    std::string out(size_t(n),'\0'); WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),out.data(),n,nullptr,nullptr); return out;
}
static bool exists(std::wstring const& path) { return GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES; }
static std::string read_file(std::wstring const& path,size_t limit=65536) {
    const HANDLE f=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);
    if(f==INVALID_HANDLE_VALUE) return {};
    std::string data; LARGE_INTEGER size{};
    if(GetFileSizeEx(f,&size) && size.QuadPart>0 && size_t(size.QuadPart)<=limit) {
        data.resize(size_t(size.QuadPart)); DWORD r{};
        if(!ReadFile(f,data.data(),DWORD(data.size()),&r,nullptr)) data.clear(); else data.resize(r);
    }
    CloseHandle(f);
    if(data.size()>=3 && (unsigned char)data[0]==0xEF && (unsigned char)data[1]==0xBB && (unsigned char)data[2]==0xBF) data.erase(0,3);
    return data;
}
static json::JsonObject read_json(std::wstring const& path) {
    const auto text=read_file(path); if(text.empty()) return nullptr;
    json::JsonObject value{nullptr};
    return json::JsonObject::TryParse(widen(text),value) ? value : nullptr;
}
static std::wstring jstr(json::JsonObject const& o,wchar_t const* key) {
    if(!o || !o.HasKey(key)) return {}; auto v=o.GetNamedValue(key);
    return v.ValueType()==json::JsonValueType::String ? std::wstring(v.GetString()) : std::wstring();
}
static double jnum(json::JsonObject const& o,wchar_t const* key) {
    if(!o || !o.HasKey(key)) return 0; auto v=o.GetNamedValue(key); return v.ValueType()==json::JsonValueType::Number ? v.GetNumber() : 0;
}
static bool jbool(json::JsonObject const& o,wchar_t const* key) {
    if(!o || !o.HasKey(key)) return false; auto v=o.GetNamedValue(key); return v.ValueType()==json::JsonValueType::Boolean && v.GetBoolean();
}
// An ISO 8601 UTC time as PowerShell writes it ("o": 2026-12-09T13:36:13.0417670Z) in 100 ns units.
static uint64_t parse_utc(std::wstring const& s) {
    SYSTEMTIME t{}; unsigned frac=0; wchar_t digits[8]{};
    if(swscanf_s(s.c_str(),L"%hu-%hu-%huT%hu:%hu:%hu.%7[0-9]",&t.wYear,&t.wMonth,&t.wDay,&t.wHour,&t.wMinute,&t.wSecond,digits,unsigned(std::size(digits)))<6) return 0;
    std::wstring f(digits); while(f.size()<7) f+=L'0'; frac=unsigned(_wtoi(f.c_str()));
    FILETIME ft{}; if(!SystemTimeToFileTime(&t,&ft)) return 0;
    return ((uint64_t(ft.dwHighDateTime)<<32)|ft.dwLowDateTime)+frac;
}
// The process is alive and is the one that started at that time (a reused ID is another process).
static bool process_is(DWORD pid,std::wstring const& started) {
    if(!pid) return false;
    const HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,pid); if(!p) return false;
    const bool running=WaitForSingleObject(p,0)==WAIT_TIMEOUT; const uint64_t start=lg_runtime::process_start(p); CloseHandle(p);
    const uint64_t want=parse_utc(started);
    return running && want && (start>want ? start-want : want-start)<=10000; // within 1 ms
}
static bool event_exists(wchar_t const* name,bool* set=nullptr) {
    const HANDLE e=OpenEventW(SYNCHRONIZE,FALSE,name); if(!e) return false;
    if(set) *set=WaitForSingleObject(e,0)==WAIT_OBJECT_0;
    CloseHandle(e); return true;
}
static std::wstring known_folder(KNOWNFOLDERID const& id) {
    PWSTR path=nullptr; std::wstring out;
    if(SUCCEEDED(SHGetKnownFolderPath(id,0,nullptr,&path))) out=path;
    CoTaskMemFree(path); return out;
}

// ---- the state
enum class IconState { off, starting, on, paused, attention };
struct Profile { std::wstring name; bool builtin{},active{},modified{}; };
struct State {
    bool consent{}, dwm_installed{}, shortcut{};
    bool keeper_alive{}; std::wstring phase, reason, runtime_dir, consent_runtime_dir, keeper_updated;
    bool enabled{true}; // the live session's rendering switch: master OFF disables it and leaves the session up (2026-12-23)
    int sessions{}, early_ends{}, consent_fps{};
    std::wstring session;
    bool live{}; LONG presents{}, refused{}, faulted{}, surfaces_off{}, surfaces_fake{};
    // The session's own record (the channel), for the window's Status page.
    LONG fps_active{}, on_battery{}, backdrop_still{}, display_virtual{}, remote_session{}, screen_capture{}, fullscreen_app{};
    std::wstring quality_active;
    // The style's keys the window shows: live from the channel, or the saved style while paused.
    float radius{70}; std::wstring backdrop=L"auto", theme=L"system", quality=L"custom"; bool battery_saver{}, recording{true};
    lg_style::GlassStyle style; // the whole style, for the Look page (S5)
    std::vector<std::pair<std::wstring,std::wstring>> shell_hosts; // name, phase
    std::vector<std::wstring> shell_last;                           // each host's last reason, in the same order
    bool shell_supervisor{};
    bool shell_search{}, shell_banners{}, shell_jumplists{}; // optional shell targets from shell-targets.txt
    bool dwm_on{true}, dwm_in{}, dwm_blind{}, title_bars{true};
    // The DWM page (S6): the fake glass's look and rules as saved (dwm-look.txt, dwm-rules.txt), and its helper.
    std::wstring dwm_blur, dwm_frost; std::vector<std::wstring> dwm_rules; bool dwm_helper{};
    // The About page (S7): what the consent names.
    std::wstring consent_shell_dir, consent_dwm_dir, consent_panel;
    IconState icon{IconState::off}; std::wstring tip, note;
    std::wstring session_host() const {
        const auto& dir=keeper_alive && !runtime_dir.empty() ? runtime_dir : consent_runtime_dir;
        return dir.empty() ? std::wstring() : dir+L"\\session_host.exe";
    }
};
static std::unique_ptr<lg_runtime::Channel> g_channel; static std::wstring g_channel_session;
static std::wstring family_name(unsigned f) { return widen(lg_surfaces::narrow_keys[f]); }
static std::wstring first_family(LONG bits) { for(unsigned f=0;f<lg_surfaces::family_count;++f) if(bits&lg_surfaces::bit(f)) return family_name(f); return {}; }
static float saved_radius() {
    const auto text=read_file(g_data+L"\\style.txt"); const auto at=text.find(" radius=");
    return at==std::string::npos ? 70.0F : float(std::atof(text.c_str()+at+8));
}
// One key's value in the saved style's line ("style ior=1.45 ... backdrop=auto ..."), or the fallback.
static std::wstring style_token(std::string const& text,char const* key,wchar_t const* fallback) {
    const std::string find=std::string(" ")+key+"="; const auto at=text.find(find);
    if(at==std::string::npos) return fallback;
    const auto from=at+find.size(); const auto end=text.find_first_of(" \r\n",from);
    return widen(text.substr(from,end==std::string::npos ? std::string::npos : end-from));
}
// The saved switches ("surfaces winx=on ... explorer_windows=fake"), as the session host reads them: a family missing is on.
static void saved_surfaces(LONG& off,LONG& fake) {
    off=0; fake=0; const auto text=widen(read_file(g_data+L"\\surfaces.txt"));
    size_t start=0;
    while(start<text.size()) {
        auto end=text.find_first_of(L" \r\n",start); if(end==std::wstring::npos) end=text.size();
        const auto token=text.substr(start,end-start); start=end+1;
        const auto eq=token.find(L'='); unsigned family{}; if(eq==std::wstring::npos || !lg_surfaces::family_of(std::wstring_view(token).substr(0,eq),family)) continue;
        const auto value=token.substr(eq+1);
        if(value==L"off") off|=lg_surfaces::bit(family); else if(value==L"fake" && (lg_surfaces::bit(family)&lg_surfaces::fake_capable)) fake|=lg_surfaces::bit(family);
    }
}

static bool process_running(wchar_t const* name) {
    const HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0); if(snap==INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W e{}; e.dwSize=sizeof(e); bool found=false;
    for(BOOL more=Process32FirstW(snap,&e);more && !found;more=Process32NextW(snap,&e)) found=_wcsicmp(e.szExeFile,name)==0;
    CloseHandle(snap); return found;
}
// The DWM fake glass's saved look and rules, read as dwm_startup.ps1 reads them: blur 1 to 29, frost 1 to 16 or off;
// a rule is "except|take exe=|class=|package=VALUE".
static void read_dwm_files(State& s) {
    const auto look=widen(read_file(g_data+L"\\dwm-look.txt"));
    for(size_t start=0;start<look.size();) {
        auto end=look.find_first_of(L"\r\n",start); if(end==std::wstring::npos) end=look.size();
        const auto line=look.substr(start,end-start); start=end+1;
        wchar_t* stop{}; const double v=line.size()>5 ? std::wcstod(line.c_str()+(line.rfind(L"blur=",0)==0 ? 5 : 6),&stop) : 0;
        const bool number=stop && !*stop;
        if(line.rfind(L"blur=",0)==0 && number && v>=1 && v<30) s.dwm_blur=line.substr(5);
        else if(line==L"frost=off" || (line.rfind(L"frost=",0)==0 && number && v>=1 && v<=16)) s.dwm_frost=line.substr(6);
    }
    const auto rules=widen(read_file(g_data+L"\\dwm-rules.txt"));
    for(size_t start=0;start<rules.size();) {
        auto end=rules.find_first_of(L"\r\n",start); if(end==std::wstring::npos) end=rules.size();
        auto line=rules.substr(start,end-start); start=end+1;
        while(!line.empty() && (line.front()==L' ' || line.front()==L'\t')) line.erase(0,1);
        while(!line.empty() && (line.back()==L' ' || line.back()==L'\t')) line.pop_back();
        if(line.rfind(L"except ",0)==0 || line.rfind(L"take ",0)==0) s.dwm_rules.push_back(line);
    }
    s.dwm_helper=process_running(L"lg_backdrop_helper.exe");
}

static State read_state() {
    State s;
    const auto consent=read_json(g_state_dir+L"\\consent.json");
    s.consent=consent && jnum(consent,L"schema")==1;
    if(s.consent) { s.consent_runtime_dir=jstr(consent,L"runtime_directory"); s.dwm_installed=jbool(consent,L"dwm_fake_glass"); s.consent_fps=int(jnum(consent,L"frames_per_second"));
        s.consent_shell_dir=jbool(consent,L"shell_glass") ? jstr(consent,L"shell_glass_directory") : std::wstring(); s.consent_dwm_dir=jstr(consent,L"dwm_directory"); s.consent_panel=jstr(consent,L"panel_path"); }
    s.shortcut=exists(known_folder(FOLDERID_Startup)+L"\\玻光 GlassGlow 任务栏.lnk");
    const auto keeper=read_json(g_state_dir+L"\\state.json");
    if(keeper) {
        s.phase=jstr(keeper,L"phase"); s.reason=jstr(keeper,L"last_reason"); s.runtime_dir=jstr(keeper,L"runtime_directory");
        s.keeper_updated=jstr(keeper,L"updated"); s.sessions=int(jnum(keeper,L"sessions")); s.early_ends=int(jnum(keeper,L"early_ends"));
        s.keeper_alive=process_is(DWORD(jnum(keeper,L"keeper_pid")),jstr(keeper,L"keeper_start"));
    // state.json can outlive the keeper (its last write said session, then the keeper died, 2026-12-23): a dead keeper
    // means stopped, whatever the file says. The panel never shows a session that is not running.
    if(!s.keeper_alive && s.phase==L"session") s.phase=L"stopped";
    }
    if(s.keeper_alive) s.session=jstr(read_json(g_state_dir+L"\\session.json"),L"session");
    // The channel (P3): kept open while the session is the same.
    if(s.session!=g_channel_session || (g_channel && !g_channel->owner_alive())) { g_channel.reset(); g_channel_session.clear(); }
    if(!g_channel && !s.session.empty()) {
        try { g_channel=std::make_unique<lg_runtime::Channel>(s.session,false); g_channel_session=s.session; }
        catch(std::exception const& e) { log_line(L"channel not opened: "+widen(e.what())); }
    }
    if(g_channel && g_channel->owner_alive()) {
        auto& d=g_channel->data(); s.live=true;
        s.presents=lg_runtime::read32(d.presents); s.refused=lg_runtime::read32(d.surfaces_refused);
        s.enabled=lg_runtime::read32(d.enabled)!=0;
        s.faulted=lg_runtime::read32(d.surfaces_faulted); s.surfaces_off=lg_runtime::read32(d.surfaces_off); s.surfaces_fake=lg_runtime::read32(d.surfaces_fake);
        s.fps_active=lg_runtime::read32(d.fps_active); s.on_battery=lg_runtime::read32(d.on_battery); s.backdrop_still=lg_runtime::read32(d.backdrop_still);
        s.display_virtual=lg_runtime::read32(d.display_virtual); s.remote_session=lg_runtime::read32(d.remote_session);
        s.screen_capture=lg_runtime::read32(d.screen_capture); s.fullscreen_app=lg_runtime::read32(d.fullscreen_app);
        static wchar_t const* const qualities[]{L"custom",L"visual-first",L"power-saver"};
        s.quality_active=qualities[std::min<unsigned>(unsigned(lg_runtime::read32(d.quality_active)),2)];
        const auto style=g_channel->current_style(); s.radius=style.radius; s.style=style;
        static wchar_t const* const backdrops[]{L"auto",L"live",L"still"}; s.backdrop=backdrops[std::min<unsigned>(unsigned(style.backdrop),2)];
        static wchar_t const* const themes[]{L"system",L"dark",L"light"}; s.theme=themes[std::min<unsigned>(unsigned(style.theme),2)];
        s.quality=qualities[std::min<unsigned>(unsigned(style.quality),2)]; s.battery_saver=style.battery_saver!=0; s.recording=style.backdrop_recording!=0;
    } else {
        const auto text=read_file(g_data+L"\\style.txt");
        s.radius=saved_radius(); s.backdrop=style_token(text,"backdrop",L"auto"); s.theme=style_token(text,"theme",L"system");
        s.quality=style_token(text,"quality",L"custom"); s.battery_saver=style_token(text,"battery_saver",L"0")==L"1";
        s.recording=style_token(text,"backdrop_recording",L"on")!=L"off";
        s.style=lg_look::read_text(widen(text));
        saved_surfaces(s.surfaces_off,s.surfaces_fake);
    }
    const auto shell=read_json(g_state_dir+L"\\shell-glass\\state.json");
    const auto shell_targets=read_file(g_state_dir+L"\\shell-targets.txt");
    s.shell_search=shell_targets.find("search=1")!=std::string::npos;
    s.shell_banners=shell_targets.find("banners=1")!=std::string::npos;
    s.shell_jumplists=shell_targets.find("jumplists=1")!=std::string::npos;
    if(shell) {
        s.shell_supervisor=process_is(DWORD(jnum(shell,L"supervisor_pid")),jstr(shell,L"supervisor_start"));
        if(shell.HasKey(L"hosts") && shell.GetNamedValue(L"hosts").ValueType()==json::JsonValueType::Object)
            for(auto const& kv:shell.GetNamedObject(L"hosts")) {
                auto h=kv.Value().try_as<json::JsonObject>(); if(!h && kv.Value().ValueType()==json::JsonValueType::Object) h=kv.Value().GetObject();
                s.shell_hosts.emplace_back(std::wstring(kv.Key()),jstr(h,L"phase")); s.shell_last.push_back(jstr(h,L"last_reason"));
            }
    }
    const auto dwm=read_file(g_data+L"\\dwm.txt"); s.dwm_on=dwm.find("on")!=std::string::npos && dwm.find("off")==std::string::npos;
    const auto titles=read_file(g_data+L"\\dwm-title-bars.txt"); s.title_bars=titles.find("on")!=std::string::npos && titles.find("off")==std::string::npos;
    s.dwm_in=event_exists(L"Local\\LiquidGlassDwm.Refresh"); event_exists(L"Local\\LiquidGlassDwm.Blind",&s.dwm_blind);
    // The window glass part is not part of this release (2026-12-23): nothing to pin.
    read_dwm_files(s);
    // The icon's state (tray-panel-s1, section 2).
    if(s.keeper_alive) g_sign_in_until=0;
    if(!s.consent) { s.icon=IconState::off; s.tip=lg_text::tip_not_set_up; }
    else if(s.keeper_alive) {
        bool starting=!(s.phase==L"session" && s.live && s.presents>0);
        for(auto const& [name,phase]:s.shell_hosts) if(phase==L"starting" || phase==L"waiting") starting=true;
        std::wstring problem;
        if(s.faulted) problem=first_family(s.faulted)+lg_text::faulted;
        else if(s.refused) problem=first_family(s.refused)+lg_text::refused;
        for(auto const& [name,phase]:s.shell_hosts) if(problem.empty() && phase==L"native") problem=name+lg_text::shell_gave_up;
        if(problem.empty() && s.dwm_installed && s.dwm_on && s.dwm_in && s.dwm_blind) problem=lg_text::dwm_blind;
        if(!problem.empty()) { s.icon=IconState::attention; s.tip=std::wstring(lg_text::tip_attention)+problem; }
        // Master OFF leaves the session up and only disables its rendering (2026-12-23; simplify-5): the droplet says
        // paused while the keeper and the connection stay (the connection is one-shot per logon).
        else if(s.live && !s.enabled) { s.icon=IconState::paused; s.tip=lg_text::tip_paused; }
        else if(starting) { s.icon=IconState::starting; s.tip=lg_text::tip_starting; }
        else { s.icon=IconState::on; s.tip=lg_text::tip_on; }
        if(s.dwm_installed && s.dwm_on && !s.dwm_in) s.note=lg_text::dwm_next_sign_in;
    } else if(s.phase==L"native") { s.icon=IconState::attention; s.tip=lg_text::tip_paused; s.note=lg_text::gave_up; }
    else if(s.phase==L"failed") { s.icon=IconState::attention; s.tip=lg_text::tip_paused; s.note=lg_text::keeper_failed; }
    else if(s.phase==L"stopped" && s.reason.rfind(L"stop requested",0)==0) { s.icon=IconState::paused; s.tip=lg_text::tip_paused; }
    else if(s.phase==L"stopped" && s.consent) { s.icon=IconState::paused; s.tip=lg_text::tip_paused; s.note=lg_text::keeper_gone; }
    else if(s.shortcut && GetTickCount64()<g_sign_in_until) { s.icon=IconState::starting; s.tip=lg_text::tip_starting; s.note=lg_text::sign_in_wait; }
    else { s.icon=IconState::off; s.tip=lg_text::tip_off; s.note=lg_text::not_running; }
    return s;
}

// ---- running commands (hidden, output captured, with a time limit)
struct RunResult { DWORD code{}; bool timed_out{}, started{}; std::string out; };
static RunResult run(std::wstring const& exe,std::wstring const& arguments,DWORD timeout_ms) {
    RunResult r; SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE}; HANDLE read{},write{};
    if(!CreatePipe(&read,&write,&sa,0)) return r;
    SetHandleInformation(read,HANDLE_FLAG_INHERIT,0);
    STARTUPINFOW si{}; si.cb=sizeof(si); si.dwFlags=STARTF_USESTDHANDLES|STARTF_USESHOWWINDOW; si.wShowWindow=SW_HIDE;
    si.hStdOutput=write; si.hStdError=write; si.hStdInput=GetStdHandle(STD_INPUT_HANDLE);
    std::wstring line=L"\""+exe+L"\" "+arguments; PROCESS_INFORMATION pi{};
    r.started=CreateProcessW(exe.c_str(),line.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW|CREATE_SUSPENDED,nullptr,nullptr,&si,&pi);
    CloseHandle(write);
    if(!r.started) { CloseHandle(read); r.code=GetLastError(); return r; }
    // The foreground right the window passed on (S6): an administrator prompt the command raises comes up in front
    // rather than as a flashing taskbar button. Refused harmlessly when this process holds no such right.
    AllowSetForegroundWindow(pi.dwProcessId); ResumeThread(pi.hThread);
    const ULONGLONG deadline=GetTickCount64()+timeout_ms; char buffer[4096];
    for(;;) {
        DWORD available=0;
        while(PeekNamedPipe(read,nullptr,0,nullptr,&available,nullptr) && available) {
            DWORD got=0; if(!ReadFile(read,buffer,std::min<DWORD>(available,sizeof(buffer)),&got,nullptr) || !got) break;
            if(r.out.size()<262144) r.out.append(buffer,got);
        }
        if(WaitForSingleObject(pi.hProcess,20)==WAIT_OBJECT_0) {
            while(PeekNamedPipe(read,nullptr,0,nullptr,&available,nullptr) && available) { DWORD got=0; if(!ReadFile(read,buffer,std::min<DWORD>(available,sizeof(buffer)),&got,nullptr) || !got) break; r.out.append(buffer,got); }
            break;
        }
        if(GetTickCount64()>deadline) { r.timed_out=true; TerminateProcess(pi.hProcess,1); break; }
    }
    GetExitCodeProcess(pi.hProcess,&r.code); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); CloseHandle(read);
    return r;
}
static std::wstring last_line(std::string const& out) {
    auto text=widen(out); while(!text.empty() && (text.back()==L'\n' || text.back()==L'\r' || text.back()==L' ')) text.pop_back();
    const auto at=text.find_last_of(L'\n'); auto line=at==std::wstring::npos ? text : text.substr(at+1);
    if(!line.empty() && line.back()==L'\r') line.pop_back(); return line;
}
// A pwsh that lives in another app's sandbox (Doubao's bundled PowerShell, 2026-12-23): starting scripts with it puts
// them under that sandbox's filesystem rules, where %LOCALAPPDATA%\GlassGlow is not writable, so every action failed
// with Access denied. Never pick one.
static bool sandbox_pwsh(std::wstring path) {
    for(auto& c:path) c=static_cast<wchar_t>(towlower(c));
    return path.find(L"\\doubao\\")!=std::wstring::npos || path.find(L"sandbox_runtime")!=std::wstring::npos
        || path.find(L"\\appdata\\local\\doubao")!=std::wstring::npos;
}
static std::wstring find_pwsh() {
    // The official installs first (2026-12-23): the App Paths registry and PATH are consulted after them, because a
    // bundled PowerShell that another app put on PATH must never win.
    for(auto const& candidate:{known_folder(FOLDERID_ProgramFiles)+L"\\PowerShell\\7\\pwsh.exe",
            known_folder(FOLDERID_LocalAppData)+L"\\Microsoft\\WindowsApps\\pwsh.exe",
            known_folder(FOLDERID_ProgramFilesX86)+L"\\PowerShell\\7\\pwsh.exe"})
        if(exists(candidate)) return candidate;
    wchar_t path[MAX_PATH]{};
    if(SearchPathW(nullptr,L"pwsh.exe",nullptr,MAX_PATH,path,nullptr) && !sandbox_pwsh(path)) return path;
    for(HKEY root:{HKEY_LOCAL_MACHINE,HKEY_CURRENT_USER}) {
        DWORD size=sizeof(path);
        if(RegGetValueW(root,L"Software\\Microsoft\\Windows\\CurrentVersion\\App Paths\\pwsh.exe",nullptr,RRF_RT_REG_SZ,nullptr,path,&size)==ERROR_SUCCESS
            && !sandbox_pwsh(path)) return path;
    }
    return std::wstring();
}
// Whether this process already has administrator rights. A keeper needs them (it injects into the taskbar), so a
// panel started with the user's ordinary rights asks Windows for them instead of letting the start fail silently
// (2026-12-23).
static bool elevated() {
    HANDLE token{}; TOKEN_ELEVATION state{}; DWORD size=sizeof(state); bool yes=false;
    if(OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token)) {
        if(GetTokenInformation(token,TokenElevation,&state,sizeof(state),&size)) yes=state.TokenIsElevated!=0;
        CloseHandle(token);
    }
    return yes;
}
// Runs a program as the administrator through Windows' own prompt (UAC), waits for it, and reports its exit code. A
// declined prompt is a false, not a crash.
static bool run_elevated(std::wstring const& exe,std::wstring const& arguments,DWORD& code) {
    // Started and left alone: the keeper inherits the console and the launch can outlive it, so waiting here
    // hung the switch (2026-12-23). The caller polls state.json instead.
    code=0; SHELLEXECUTEINFOW info{};
    info.cbSize=sizeof(info); info.fMask=SEE_MASK_FLAG_NO_UI;
    info.lpVerb=L"runas"; info.lpFile=exe.c_str(); info.lpParameters=arguments.c_str(); info.nShow=SW_SHOWNORMAL;
    if(!ShellExecuteExW(&info)) { code=5; return false; }
    return true;
}
// PowerShell's own failure text sometimes brings ANSI colour codes; the panel shows plain text only (2026-12-23).
static std::wstring strip_ansi(std::wstring text) {
    std::wstring clean; clean.reserve(text.size());
    for(size_t i=0;i<text.size();++i) {
        if(text[i]==L'\x1b' && i+1<text.size() && text[i+1]==L'[') {
            i+=2; while(i<text.size() && !(text[i]>=L'@' && text[i]<=L'~')) ++i; continue;
        }
        clean.push_back(text[i]);
    }
    return clean;
}
// Whether the PowerShell 7 that find_pwsh() named actually RUNS, not only exists (2026-12-22): the 26H2 update left the
// Store package's pwsh.exe alias in place while its activation failed (exit 1920, "the file cannot be accessed by the
// system"), so every script the panel starts was refused before it began. The panel runs pwsh once at start; a failure
// is written to the log and opens a dialog with PowerShell 7's official download.
static std::wstring g_pwsh;
static bool g_pwsh_runs{};
static std::wstring g_pwsh_check_detail;
// The acceptance test points the check at a file that cannot run, without touching the real PowerShell 7 (a build switch
// in spirit; nothing reads it in normal use).
static std::wstring pwsh_check_target() {
    wchar_t path[MAX_PATH]{}; if(GetEnvironmentVariableW(L"GLASSGLOW_PWSH_CHECK",path,MAX_PATH)) return path;
    return std::wstring();
}
static bool check_pwsh() {
    const auto target=pwsh_check_target();
    const auto exe=target.empty() ? g_pwsh : target;
    g_pwsh_runs=false; g_pwsh_check_detail.clear();
    if(exe.empty()) { g_pwsh_check_detail=lg_text::pwsh_check_none; return false; }
    const auto r=run(exe,L"-NoProfile -NonInteractive -Command \"[int]$PSVersionTable.PSVersion.Major\"",20000);
    if(!r.started) { g_pwsh_check_detail=std::wstring(lg_text::pwsh_check_cannot_start)+L" "+std::to_wstring(r.code)+L"）"; return false; }
    if(r.timed_out) { g_pwsh_check_detail=lg_text::pwsh_check_timeout; return false; }
    const auto said=last_line(r.out);
    if(r.code!=0) { g_pwsh_check_detail=std::wstring(lg_text::pwsh_check_exit)+L" "+std::to_wstring(r.code)+(said.empty() ? std::wstring() : L" · "+said); return false; }
    if(said.find(L'7')==std::wstring::npos) { g_pwsh_check_detail=std::wstring(lg_text::pwsh_check_not7)+(said.empty() ? std::wstring() : L"（"+said+L"）"); return false; }
    g_pwsh_runs=true;
    return true;
}

// ---- the worker: one job at a time, in order
static HWND g_window{};
static constexpr UINT msg_tray=WM_APP+1, msg_changed=WM_APP+2, msg_done=WM_APP+3, msg_profiles=WM_APP+4, msg_do=WM_APP+5, msg_pending=WM_APP+6,
    msg_dwm_details=WM_APP+7;
struct Done { std::wstring what; RunResult result; bool ok{}; std::wstring note; };
// A job is counted as a pending change, or not (a read: the profiles, the DWM page's details).
struct Job { std::function<void()> run; bool counted{true}; };
static std::mutex g_jobs_lock; static std::condition_variable g_jobs_cv; static std::deque<Job> g_jobs;
static std::atomic<int> g_pending{0};
static void post_job(std::function<void()> job,bool counted=true) {
    { std::lock_guard lock(g_jobs_lock); g_jobs.push_back(Job{std::move(job),counted}); if(counted) ++g_pending; } g_jobs_cv.notify_one();
}
static void worker() {
    winrt::init_apartment(winrt::apartment_type::multi_threaded);
    for(;;) {
        Job job;
        { std::unique_lock lock(g_jobs_lock); g_jobs_cv.wait(lock,[]{ return !g_jobs.empty(); }); job=std::move(g_jobs.front()); g_jobs.pop_front(); }
        try { job.run(); } catch(...) { log_line(L"a job threw"); }
        if(job.counted) { --g_pending; PostMessageW(g_window,msg_pending,0,0); } // the window is told the queue moved on
    }
}
// A command for the record and the result message, on the worker. ok: exit code 0 and not timed out.
static void run_reported(std::wstring const& what,std::wstring const& exe,std::wstring const& arguments,DWORD timeout_ms) {
    log_line(L"run: "+what);
    auto* done=new Done{what,run(exe,arguments,timeout_ms),false,{}};
    done->ok=done->result.started && !done->result.timed_out && done->result.code==0;
    log_line(L"done: "+what+L": exit "+std::to_wstring(done->result.code)+(done->result.timed_out ? L" (timed out)" : L"")+L": "+last_line(done->result.out));
    if(!PostMessageW(g_window,msg_done,0,LPARAM(done))) delete done;
}
static void command_job(std::wstring const& what,std::wstring exe,std::wstring arguments,DWORD timeout_ms) {
    post_job([what,exe,arguments,timeout_ms]{ run_reported(what,exe,arguments,timeout_ms); });
}
// A Look change, saved where the running session reads it (2026-12-23): the panel runs with the user's ordinary rights
// and cannot write the administrator's session channel — at 11:45 it read "FAIL session not found" — so every change
// goes to %LOCALAPPDATA%\GlassGlow\style.txt, which the runtime applies within 250 ms while a session runs and which the
// next session starts with. The panel saves it itself: the session host under the build directory is refused writes to
// the state directory by the machine's file policy (2026-12-23: the same host copied to %LOCALAPPDATA%\Programs saved
// "style_saved=1"), while the installed panel saves it. Nothing fails when the file cannot be written: the reason is
// logged and named, never the keys.
static std::wstring style_file_path() {
    wchar_t base[MAX_PATH]{}; const auto length=GetEnvironmentVariableW(L"LOCALAPPDATA",base,MAX_PATH);
    if(!length || length>=MAX_PATH) return {};
    return std::wstring(base)+L"\\GlassGlow\\style.txt";
}
static bool save_style_tokens(std::wstring const& values,std::wstring& error) {
    const auto path=style_file_path(); if(path.empty()) { error=L"no local app data folder"; return false; }
    std::vector<std::pair<std::wstring,std::wstring>> wanted;
    { size_t start=0; while(start<values.size()) {
        auto end=values.find(L' ',start); if(end==std::wstring::npos) end=values.size();
        const auto token=values.substr(start,end-start); start=end+1;
        const auto eq=token.find(L'='); if(eq==std::wstring::npos) continue;
        wanted.emplace_back(token.substr(0,eq),token.substr(eq+1));
    } }
    // The file as it stands: the keys the panel does not touch stay exactly as they are. The file is one line of ASCII
    // key=value tokens, so it is read and written as bytes.
    std::vector<std::wstring> tokens;
    { std::ifstream file{std::filesystem::path(path)}; if(file) { std::string line; std::getline(file,line);
      size_t start=0; while(start<line.size()) { auto end=line.find(' ',start); if(end==std::string::npos) end=line.size();
        const auto token=line.substr(start,end-start); start=end+1; if(!token.empty() && token!="style") tokens.emplace_back(token.begin(),token.end()); } } }
    for(auto const& [key,value]:wanted) {
        bool replaced=false;
        for(auto& token:tokens) if(token.size()>key.size() && token.compare(0,key.size(),key)==0 && token[key.size()]==L'=') { token=key+L'='+value; replaced=true; }
        if(!replaced) tokens.push_back(key+L'='+value);
    }
    std::wstring text=L"style"; for(auto const& token:tokens) { text+=L' '; text+=token; } text+=L"\n";
    const std::string bytes(text.begin(),text.end());
    // Written whole to a temporary file and moved over the old one; an in-place write is the way out when the move is
    // refused. The runtime reads the file with sharing allowed, so both work while a session runs.
    const auto temporary=path+L".tmp";
    bool written=false;
    { std::ofstream file{std::filesystem::path(temporary),std::ios::binary|std::ios::trunc}; if(file) { file<<bytes; file.flush(); written=bool(file); } }
    if(written) { if(MoveFileExW(temporary.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING)) return true; DeleteFileW(temporary.c_str()); }
    { std::ofstream file{std::filesystem::path(path),std::ios::binary|std::ios::trunc}; if(!file) { error=L"the saved look file cannot be written"; return false; }
      file<<bytes; file.flush(); if(!file) { error=L"the saved look file cannot be written"; return false; } }
    return true;
}
static void run_look(std::wstring const& values,std::wstring const&) {
    log_line(L"run: look"+((values.empty() || values.front()==L' ') ? values : L" "+values));
    std::wstring error; const bool saved=save_style_tokens(values,error);
    auto* done=new Done{L"look",{},false,{}};
    done->ok=saved; done->note=saved ? std::wstring{} : error;
    log_line(L"done: look"+((values.empty() || values.front()==L' ') ? values : L" "+values)+L": "+(saved ? std::wstring(L"style saved") : L"FAIL "+error));
    if(!PostMessageW(g_window,msg_done,0,LPARAM(done))) delete done;
}

// ---- the panel
static State g_state; static IconState g_shown{IconState::off};
static bool g_shown_dark{}; static int g_shown_size{}; static std::wstring g_shown_tip; static bool g_shown_grey{};
static std::vector<Profile> g_profiles; static UINT g_taskbar_created{}; static bool g_icon_added{};
static std::wstring quote(std::wstring const& s) { return L"\""+s+L"\""; }
static std::wstring script(wchar_t const* relative) { return g_root+L"\\"+relative; }

static bool taskbar_dark() {
    DWORD value=0, size=sizeof(value);
    RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"SystemUsesLightTheme",RRF_RT_REG_DWORD,nullptr,&value,&size);
    return value==0;
}
static int icon_size() {
    const HWND taskbar=FindWindowW(L"Shell_TrayWnd",nullptr);
    const UINT dpi=taskbar ? GetDpiForWindow(taskbar) : GetDpiForSystem();
    return GetSystemMetricsForDpi(SM_CXSMICON,dpi ? dpi : 96);
}
static HICON make_icon(int size) {
    // The application icon embedded from panel/glassglow-icon.ico (RT_GROUP_ICON ID 1).
    const HICON icon=static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1),IMAGE_ICON,size,size,LR_DEFAULTCOLOR));
    if(!icon) log_line(L"application icon failed to load from the executable");
    return icon;
}
// The grey droplet (2026-12-23): the same embedded icon, desaturated. The shape is not redrawn: the icon is drawn
// into a 32-bit surface, each pixel's colour replaced by its luminance, its alpha kept, and an icon made from that
// colour bitmap and the original mask.
static HICON make_grey_icon(int size) {
    const HICON colour=static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1),IMAGE_ICON,size,size,LR_DEFAULTCOLOR));
    if(!colour) return nullptr;
    ICONINFO original{}; if(!GetIconInfo(colour,&original)) { DestroyIcon(colour); return nullptr; }
    BITMAPINFO info{}; info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER); info.bmiHeader.biWidth=size; info.bmiHeader.biHeight=-size;
    info.bmiHeader.biPlanes=1; info.bmiHeader.biBitCount=32; info.bmiHeader.biCompression=BI_RGB;
    void* bits=nullptr; HDC dc=CreateCompatibleDC(nullptr);
    HBITMAP dib=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    HICON grey=nullptr;
    if(dib && bits) {
        HGDIOBJ old=SelectObject(dc,dib);
        DrawIconEx(dc,0,0,colour,size,size,0,nullptr,DI_NORMAL);
        auto* pixels=static_cast<uint32_t*>(bits);
        for(int i=0;i<size*size;++i) {
            const uint32_t pixel=pixels[i];
            const uint8_t b=uint8_t(pixel&0xFF), g=uint8_t((pixel>>8)&0xFF), r=uint8_t((pixel>>16)&0xFF), a=uint8_t((pixel>>24)&0xFF);
            const uint8_t v=uint8_t((r*299+g*587+b*114)/1000);
            pixels[i]=(uint32_t(a)<<24)|(uint32_t(v)<<16)|(uint32_t(v)<<8)|v;
        }
        SelectObject(dc,old);
        ICONINFO grey_info{}; grey_info.fIcon=TRUE; grey_info.hbmColor=dib; grey_info.hbmMask=original.hbmMask;
        grey=CreateIconIndirect(&grey_info);
    }
    if(dib) DeleteObject(dib);
    DeleteDC(dc);
    if(original.hbmColor) DeleteObject(original.hbmColor);
    if(original.hbmMask) DeleteObject(original.hbmMask);
    DestroyIcon(colour);
    if(!grey) log_line(L"grey icon failed to build from the application icon");
    return grey;
}
static std::wstring full_tip() { return g_state.note.empty() ? g_state.tip : g_state.tip+L"\n"+g_state.note; }
static bool g_no_icon{}; // the window's process has no icon of its own
static void show_icon(bool force_add) {
    if(g_no_icon) return;
    const bool dark=taskbar_dark(); const int size=icon_size();
    const auto tip=full_tip();
    // Grey while the glass is not running (2026-12-23): the droplet's silhouette says "the panel is here", its colour
    // says whether the glass behind it is. Keeper alive (the same read_state the rest of the panel uses) is the test.
    const bool grey=!g_state.keeper_alive || !g_state.enabled;
    if(!force_add && g_icon_added && g_shown==g_state.icon && g_shown_dark==dark && g_shown_size==size && g_shown_tip==tip && g_shown_grey==grey) return;
    HICON icon=grey ? make_grey_icon(size) : nullptr;
    if(!icon) icon=make_icon(size);
    NOTIFYICONDATAW nid{}; nid.cbSize=sizeof(nid); nid.hWnd=g_window; nid.uID=1;
    nid.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP|NIF_SHOWTIP; nid.uCallbackMessage=msg_tray; nid.hIcon=icon; wcsncpy_s(nid.szTip,tip.c_str(),_TRUNCATE);
    BOOL ok=FALSE;
    if(force_add || !g_icon_added) {
        Shell_NotifyIconW(NIM_DELETE,&nid);
        ok=Shell_NotifyIconW(NIM_ADD,&nid);
        if(ok) { nid.uVersion=NOTIFYICON_VERSION_4; Shell_NotifyIconW(NIM_SETVERSION,&nid); }
        log_line(std::wstring(L"icon added: ")+(ok ? L"yes" : L"no")+L", "+std::to_wstring(size)+L" px, "+(dark ? L"dark" : L"light")+L" taskbar");
        g_icon_added=ok;
    } else ok=Shell_NotifyIconW(NIM_MODIFY,&nid);
    if(nid.hIcon) DestroyIcon(nid.hIcon);
    if(ok) {
        if(g_shown!=g_state.icon || g_shown_tip!=tip) {
            std::wstring flat=tip; for(auto& c:flat) if(c==L'\n') c=L';';
            log_line(L"state: "+flat+L" (keeper "+(g_state.keeper_alive ? L"running" : L"not running")+L", phase "+g_state.phase+L", "+(grey ? L"grey" : L"colour")+L" droplet)");
        }
        g_shown=g_state.icon; g_shown_dark=dark; g_shown_size=size; g_shown_tip=tip; g_shown_grey=grey;
    }
}
static void balloon(std::wstring const& title,std::wstring const& text) {
    NOTIFYICONDATAW nid{}; nid.cbSize=sizeof(nid); nid.hWnd=g_window; nid.uID=1; nid.uFlags=NIF_INFO;
    wcsncpy_s(nid.szInfoTitle,title.c_str(),_TRUNCATE); wcsncpy_s(nid.szInfo,text.c_str(),_TRUNCATE); nid.dwInfoFlags=NIIF_WARNING;
    Shell_NotifyIconW(NIM_MODIFY,&nid);
}
// PowerShell 7 is there but cannot run: nothing the panel starts would work, so this says so and offers the official
// download (Microsoft's PowerShell install page) rather than a balloon that scrolls away.
static void show_pwsh_dialog() {
    const std::wstring content=std::wstring(lg_text::pwsh_check_body)+L"\n\n"+
        (g_pwsh.empty() ? std::wstring(lg_text::pwsh_check_none) : g_pwsh+L"\n"+g_pwsh_check_detail);
    const TASKDIALOG_BUTTON buttons[]={{1001,lg_text::pwsh_check_download},{1002,lg_text::pwsh_check_later}};
    TASKDIALOGCONFIG config{}; config.cbSize=sizeof(config); config.hInstance=GetModuleHandleW(nullptr);
    config.dwFlags=TDF_ALLOW_DIALOG_CANCELLATION|TDF_SIZE_TO_CONTENT;
    config.pszWindowTitle=lg_text::app; config.pszMainIcon=TD_ERROR_ICON;
    config.pszMainInstruction=lg_text::pwsh_check_title; config.pszContent=content.c_str();
    config.pButtons=buttons; config.cButtons=static_cast<int>(ARRAYSIZE(buttons)); config.nDefaultButton=1001;
    int pressed=0;
    log_line(L"self-check: PowerShell 7 cannot run: showing the reinstall dialog ("+g_pwsh_check_detail+L")");
    if(TaskDialogIndirect(&config,&pressed,nullptr,nullptr)==S_OK && pressed==1001)
        ShellExecuteW(nullptr,L"open",lg_text::setup_pwsh_download_url,nullptr,nullptr,SW_SHOWNORMAL);
}
// Every action here goes through PowerShell 7's scripts: one that cannot run is stopped with the dialog, not a balloon.
static void pwsh_required(std::wstring const& what) {
    if(g_pwsh_runs) return;
    log_line(L"refused: "+what+L": PowerShell 7 cannot run ("+g_pwsh_check_detail+L")");
    balloon(lg_text::failed_title,lg_text::pwsh_missing);
    show_pwsh_dialog();
}
static void publish_view();
static void refresh() { g_state=read_state(); show_icon(false); publish_view(); }

// The profiles, read with the session host (live, or the saved style while paused).
static void read_profiles() {
    const auto host=g_state.session_host(); if(host.empty()) return;
    const auto args=g_state.live ? L"--command "+g_state.session+L" style-profile list" : std::wstring(L"--style-profile list");
    post_job([host,args]{
        const auto r=run(host,args,15000);
        auto* list=new std::vector<Profile>();
        size_t start=0; const auto text=widen(r.out);
        while(start<text.size()) {
            auto end=text.find(L'\n',start); if(end==std::wstring::npos) end=text.size();
            std::wstring line=text.substr(start,end-start); start=end+1; if(!line.empty() && line.back()==L'\r') line.pop_back();
            if(line.rfind(L"profile ",0)!=0 || line.rfind(L"profile_",0)==0) continue;
            Profile p; const auto rest=line.substr(8); const auto sp=rest.find(L' ');
            p.name=rest.substr(0,sp); p.builtin=rest.find(L" builtin")!=std::wstring::npos;
            p.active=rest.find(L" active")!=std::wstring::npos; p.modified=rest.find(L"active-modified")!=std::wstring::npos;
            list->push_back(p);
        }
        if(!PostMessageW(g_window,msg_profiles,0,LPARAM(list))) delete list;
    },false); // a read, not a change: nothing shows as pending
}

// Whether the shell glass supervisor is alive (its state file names the pid and its start; a file that cannot be
// read says no).
static bool s_shell_alive() {
    const auto shell=read_json(g_state_dir+L"\\shell-glass\\state.json");
    return shell && process_is(DWORD(jnum(shell,L"supervisor_pid")),jstr(shell,L"supervisor_start"));
}
// Quit means quit (2026-12-23): the keeper, the shell glass hosts and the panel all go. The keeper's own stop
// request is written by always_on.ps1, which the shell glass's supervisor follows; the shell glass is then stopped
// explicitly for the case where its supervisor outlived the keeper.
static bool g_quit_stopped{}, g_quit_nothing{}; // what the quit did, for the log line at WM_CLOSE
static void act_quit() {
    if(!g_pwsh_runs || (!g_state.keeper_alive && !s_shell_alive())) { g_quit_nothing=true; PostMessageW(g_window,WM_CLOSE,0,0); return; }
    log_line(L"quit: stopping the keeper and the shell glass, then the panel");
    post_job([]{
        run(g_pwsh,L"-NoProfile -NonInteractive -ExecutionPolicy Bypass -File "+quote(script(L"mods\\liquid-glass-taskbar\\runtime\\always_on.ps1"))+L" -Action stop -StateDirectory "+quote(g_state_dir),180000);
        run(g_pwsh,L"-NoProfile -NonInteractive -ExecutionPolicy Bypass -File "+quote(script(L"mods\\liquid-glass-start-menu\\runtime\\shell_glass.ps1"))+L" -Action stop -StateDirectory "+quote(g_state_dir),60000);
        log_line(L"quit: stop finished");
        g_quit_stopped=true;
        PostMessageW(g_window,WM_CLOSE,0,0);
    });
}
// The shell glass hosts, started as the setup consented to them (the same flags act_shell_target uses) and stopped,
// without touching the keeper (2026-12-23; simplify-5).
static std::wstring shell_glass_arguments(wchar_t const* action) {
    std::wstring args=L"-NoProfile -NonInteractive -ExecutionPolicy Bypass -File "+quote(script(L"mods\\liquid-glass-start-menu\\runtime\\shell_glass.ps1"))
        +L" -Action "+action+L" -StateDirectory "+quote(g_state_dir);
    if(wcscmp(action,L"start")!=0) return args;
    const auto consent=read_json(g_state_dir+L"\\consent.json");
    if(!consent || !jbool(consent,L"shell_glass")) return {};
    const std::wstring dir=jstr(consent,L"shell_glass_directory"); if(dir.empty()) return {};
    args+=L" -Directory "+quote(dir)+L" -AllowShellGlass";
    if(jbool(consent,L"shell_flyouts")) args+=L" -AllowShellFlyouts";
    if(jbool(consent,L"shell_banners")) args+=L" -AllowShellBanners";
    if(jbool(consent,L"shell_jumplists")) args+=L" -AllowJumpLists";
    return args;
}
// The actions (the menu's items and --do).
// Master OFF disables rendering only (2026-12-23; simplify-5): the keeper, the session host and the diagnostics
// connection stay up, because the diagnostics connection is one-shot per logon and tearing it down at OFF is exactly
// what made the next ON return ERROR_NOT_FOUND. Resume then enables the same live session: no injection, no prompt.
static void act_pause() {
    if(!g_pwsh_runs) { pwsh_required(L"pause"); return; }
    const std::wstring session=g_state.session, host=g_state.session_host();
    if(!g_state.keeper_alive) { log_line(L"pause path: disable-only (the keeper is not running, nothing to disable)"); PostMessageW(g_window,msg_changed,0,0); return; }
    if(session.empty() || host.empty()) { log_line(L"pause path: disable-only refused (no live session yet); the keeper is left running"); PostMessageW(g_window,msg_changed,0,0); return; }
    log_line(L"pause path: disable-only");
    post_job([session,host]{
        const auto d=run(host,L"--command "+session+L" disable",15000);
        log_line(L"pause: disable the glass: exit "+std::to_wstring(d.code)+(d.timed_out ? L" (timed out)" : L"")+L": "+last_line(d.out));
        const auto stop=shell_glass_arguments(L"stop");
        if(!stop.empty()) {
            const auto s=run(g_pwsh,stop,90000);
            log_line(L"pause: stop the shell glass: exit "+std::to_wstring(s.code)+(s.timed_out ? L" (timed out)" : L"")+L": "+last_line(s.out));
        }
        PostMessageW(g_window,msg_changed,0,0);
    });
}
// The keeper needs administrator rights to inject into the taskbar (26H2). A panel running with the user's ordinary
// rights therefore asks Windows for an administrator start (one UAC prompt) and then waits for the keeper's own
// state, instead of letting startup.ps1 fail on a file it may not write (2026-12-23).
static std::wstring system_exe(wchar_t const* name) { wchar_t dir[MAX_PATH]{}; GetSystemDirectoryW(dir,MAX_PATH); return std::wstring(dir)+L"\\"+name; }
// The keeper's scheduled task (2026-12-23): created by startup.ps1 -Action install with RunLevel Highest. Started with
// schtasks /run it needs no UAC, which is the whole point: a normal panel's "on" must not prompt every time.
static bool keeper_task_exists() {
    const auto r=run(system_exe(L"schtasks.exe"),L"/query /tn \"GlassGlowKeeper\" /fo LIST",20000);
    return r.started && !r.timed_out && r.code==0;
}
// A start that itself holds the administrator rights (the panel already has them): ShellExecute, not run(), because the
// keeper would inherit run()'s stdout pipe and the wait would never end (2026-12-23).
static bool run_direct(std::wstring const& exe,std::wstring const& arguments,DWORD& code) {
    SHELLEXECUTEINFOW info{}; info.cbSize=sizeof(info); info.fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_FLAG_NO_UI;
    info.lpVerb=L"open"; info.lpFile=exe.c_str(); info.lpParameters=arguments.c_str(); info.nShow=SW_HIDE;
    if(!ShellExecuteExW(&info) || !info.hProcess) { code=GetLastError(); return false; }
    WaitForSingleObject(info.hProcess,30000);
    GetExitCodeProcess(info.hProcess,&code);
    CloseHandle(info.hProcess);
    return true;
}
// The task's file (2026-12-23): the panel writes it and registers it with its one administrator prompt, because
// startup.ps1 -Action install must not register anything (install only saves the consent; the tests forbid it there).
static std::wstring user_name() {
    wchar_t domain[256]{}, name[256]{};
    if(GetEnvironmentVariableW(L"USERDOMAIN",domain,static_cast<DWORD>(std::size(domain))) && GetEnvironmentVariableW(L"USERNAME",name,static_cast<DWORD>(std::size(name))))
        return std::wstring(domain)+L"\\"+name;
    return std::wstring();
}
static std::wstring xml_escape(std::wstring const& text) {
    std::wstring out; for(auto c:text) { if(c==L'&') out+=L"&amp;"; else if(c==L'<') out+=L"&lt;"; else if(c==L'>') out+=L"&gt;"; else out.push_back(c); }
    return out;
}
// At this user's logon, 45 s after it (the taskbar is there and has settled), highest privileges, no time limit, one at
// a time, started when the machine missed it, and retried three times thirty seconds apart while the keeper fails to
// come up. A normal panel starts it on demand with schtasks /run, which asks nothing.
static bool write_keeper_task(std::wstring& path) {
    const auto user=user_name(); if(user.empty() || g_pwsh.empty()) return false;
    path=g_state_dir+L"\\keeper-task.xml";
    // Windows' retry takes no shorter than a minute, so the task runs keeper_task_launch.ps1: the launch, and three
    // retries thirty seconds apart while it fails at once.
    const std::wstring launch=L"-NoProfile -NonInteractive -ExecutionPolicy Bypass -File "
        +quote(script(L"mods\\liquid-glass-taskbar\\runtime\\keeper_task_launch.ps1"))
        +L" -Launch "+quote(script(L"mods\\liquid-glass-taskbar\\runtime\\startup.ps1"))
        +L" -StateDirectory "+quote(g_state_dir)+L" -Pwsh "+quote(g_pwsh);
    const std::wstring xml=
        L"<?xml version=\"1.0\" encoding=\"UTF-16\"?>\r\n"
        L"<Task version=\"1.2\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">\r\n"
        L" <RegistrationInfo><Description>玻光 GlassGlow 任务栏守卫</Description></RegistrationInfo>\r\n"
        L" <Triggers><LogonTrigger><Enabled>true</Enabled><UserId>"+user+L"</UserId><Delay>PT45S</Delay></LogonTrigger></Triggers>\r\n"
        L" <Principals><Principal id=\"Author\"><UserId>"+user+L"</UserId><LogonType>InteractiveToken</LogonType><RunLevel>HighestAvailable</RunLevel></Principal></Principals>\r\n"
        L" <Settings>\r\n"
        L"  <MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy>\r\n"
        L"  <DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries><StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>\r\n"
        L"  <AllowHardTerminate>true</AllowHardTerminate><StartWhenAvailable>true</StartWhenAvailable>\r\n"
        L"  <RunOnlyIfNetworkAvailable>false</RunOnlyIfNetworkAvailable>\r\n"
        L"  <IdleSettings><StopOnIdleEnd>false</StopOnIdleEnd><RestartOnIdle>false</RestartOnIdle></IdleSettings>\r\n"
        L"  <AllowStartOnDemand>true</AllowStartOnDemand><Enabled>true</Enabled><Hidden>false</Hidden>\r\n"
        L"  <RunOnlyIfIdle>false</RunOnlyIfIdle><WakeToRun>false</WakeToRun><ExecutionTimeLimit>PT0S</ExecutionTimeLimit><Priority>7</Priority>\r\n"
        L" </Settings>\r\n"
        L" <Actions Context=\"Author\"><Exec><Command>"+xml_escape(g_pwsh)+L"</Command><Arguments>"+xml_escape(launch)+L"</Arguments></Exec></Actions>\r\n"
        L"</Task>\r\n";
    std::ofstream file{std::filesystem::path(path),std::ios::binary|std::ios::trunc};
    if(!file) return false;
    const unsigned char bom[2]={0xFF,0xFE}; file.write(reinterpret_cast<const char*>(bom),2);
    file.write(reinterpret_cast<const char*>(xml.data()),static_cast<std::streamsize>(xml.size()*sizeof(wchar_t)));
    file.flush();
    return bool(file);
}
// The one prompt: schtasks creates the task from that file, then the panel waits for it to appear (the prompt is
// answered by the user, so this waits a minute at most).
static bool create_keeper_task() {
    std::wstring path;
    if(!write_keeper_task(path)) { log_line(L"keeper task: the task file cannot be written"); return false; }
    DWORD code=0;
    const bool asked=run_elevated(system_exe(L"schtasks.exe"),L"/create /f /tn \"GlassGlowKeeper\" /xml \""+path+L"\"",code);
    log_line(std::wstring(L"keeper task: registration ")+(asked ? L"asked Windows for the administrator" : L"was declined")+L" (exit "+std::to_wstring(code)+L")");
    if(!asked) return false;
    for(int i=0;i<120;++i) { Sleep(500); if(keeper_task_exists()) { log_line(L"keeper task: GlassGlowKeeper created"); return true; } }
    log_line(L"keeper task: registration did not appear");
    return false;
}
static void act_resume() {
    if(!g_pwsh_runs) { pwsh_required(L"resume"); return; }
    // Master ON on a session that is still up (2026-12-23; simplify-5): the OFF only disabled its rendering, so ON
    // enables it again on the same connection — no injection, no name, no prompt, no task.
    const std::wstring live_session=g_state.session, live_host=g_state.session_host();
    if(g_state.keeper_alive && g_state.phase==L"session" && !live_session.empty() && !live_host.empty()) {
        log_line(L"resume path: enable-only");
        post_job([live_session,live_host]{
            const auto e=run(live_host,L"--command "+live_session+L" enable --allow-whole-taskbar-capture-exclusion",15000);
            log_line(L"resume: enable the glass: exit "+std::to_wstring(e.code)+(e.timed_out ? L" (timed out)" : L"")+L": "+last_line(e.out));
            const auto start=shell_glass_arguments(L"start");
            if(!start.empty()) {
                const auto s=run(g_pwsh,start,90000);
                log_line(L"resume: start the shell glass: exit "+std::to_wstring(s.code)+(s.timed_out ? L" (timed out)" : L"")+L": "+last_line(s.out));
            }
            PostMessageW(g_window,msg_changed,0,0);
        });
        return;
    }
    const std::wstring arguments=L"-NoProfile -NonInteractive -ExecutionPolicy Bypass -File "
        +quote(script(L"mods\\liquid-glass-taskbar\\runtime\\startup.ps1"))+L" -Action launch -SettleSeconds 0 -StateDirectory "+quote(g_state_dir);
    // Four ways, in order (2026-12-23): an elevated panel starts the launch itself; a normal panel triggers the
    // keeper's task (Highest, no prompt), creating it first with one administrator prompt if it is not there yet;
    // only when that fails does Windows ask for an administrator start. The keeper inherits the panel's stdout pipe and
    // would keep command_job waiting for an exit that never comes, so no launch here goes through command_job.
    const bool direct=elevated();
    post_job([arguments,direct]{
        DWORD code=1; bool asked=false;
        bool task=false, created=false;
        if(!direct) { task=keeper_task_exists(); if(!task) created=task=create_keeper_task(); }
        const std::wstring path=direct ? L"elevated-direct" : task ? (created ? L"uac-register-task" : L"scheduled-task") : L"uac-fallback";
        log_line(L"resume path: "+path);
        if(direct) asked=run_direct(g_pwsh,arguments,code);
        else if(task) { const auto r=run(system_exe(L"schtasks.exe"),L"/run /tn \"GlassGlowKeeper\"",30000); asked=r.started && !r.timed_out && r.code==0; code=r.code; }
        else asked=run_elevated(g_pwsh,arguments,code);
        bool up=false;
        for(int i=0;i<80 && asked;++i) { Sleep(500); const auto now=read_state(); if(now.keeper_alive && now.phase==L"session") { up=true; break; } }
        log_line(std::wstring(L"resume: ")+(direct ? L"elevated-direct" : task ? (created ? L"scheduled-task (created)" : L"scheduled-task") : L"administrator")+L" start "+(asked ? (up ? L"reached session" : L"finished, no session seen") : L"was not taken")+L" (exit "+std::to_wstring(code)+L")");
        if(asked && up) { PostMessageW(g_window,msg_changed,0,0); return; }
        RunResult r; r.code=code; r.started=true;
        r.out=narrow(asked ? lg_text::resume_no_session : lg_text::resume_declined);
        PostMessageW(g_window,msg_done,0,LPARAM(new Done{L"resume",r,false,{}}));
    });
}
static void act_sign_in(bool on) {
    if(!g_pwsh_runs) { pwsh_required(on ? L"start at sign-in on" : L"start at sign-in off"); return; }
    command_job(on ? L"start at sign-in on" : L"start at sign-in off",g_pwsh,L"-NoProfile -NonInteractive -ExecutionPolicy Bypass -File "+quote(script(L"mods\\liquid-glass-taskbar\\runtime\\startup.ps1"))+L" -Action "+(on ? L"enable" : L"disable")+L" -StateDirectory "+quote(g_state_dir),60000);
}
static void act_profile(std::wstring const& name) {
    const auto host=g_state.session_host(); if(host.empty()) return;
    command_job(L"profile "+name,host,g_state.live ? L"--command "+g_state.session+L" style-profile use "+name : L"--style-profile use "+name,15000);
}
static void act_backdrop(std::wstring const& mode) {
    post_job([mode]{ run_look(L"backdrop="+mode,std::wstring{}); });
}
static void act_logs() { ShellExecuteW(nullptr,L"open",g_data.c_str(),nullptr,nullptr,SW_SHOWNORMAL); }
static void act_dumps() {
    const auto dumps=g_data+L"\\dumps";
    ShellExecuteW(nullptr,L"open",(exists(dumps) ? dumps : g_data).c_str(),nullptr,nullptr,SW_SHOWNORMAL);
}
// The window's actions (S4): each value is checked here before it goes on a command line.
static bool valid_name(std::wstring const& n) {
    if(n.empty() || n.size()>32) return false;
    for(auto c:n) if(!((c>=L'a'&&c<=L'z')||(c>=L'A'&&c<=L'Z')||(c>=L'0'&&c<=L'9')||c==L'-'||c==L'_')) return false;
    return true;
}
static void act_surface(std::wstring const& key,std::wstring const& value) {
    unsigned family{}; if(!lg_surfaces::family_of(key,family)) return;
    if(value!=L"on" && value!=L"off" && !(value==L"fake" && (lg_surfaces::bit(family)&lg_surfaces::fake_capable))) return;
    const auto host=g_state.session_host(); if(host.empty()) return;
    command_job(L"surface "+key+L" "+value,host,g_state.live ? L"--command "+g_state.session+L" surfaces "+key+L"="+value : L"--surfaces "+key+L"="+value,15000);
}
static void act_style(std::wstring const& key,std::wstring const& value) {
    const bool ok=(key==L"theme" && (value==L"system" || value==L"dark" || value==L"light"))
        || (key==L"quality" && (value==L"visual-first" || value==L"power-saver" || value==L"custom"))
        || ((key==L"battery_saver" || key==L"backdrop_recording") && (value==L"on" || value==L"off"))
        || (key==L"backdrop" && (value==L"auto" || value==L"live" || value==L"still"));
    if(!ok) return;
    post_job([key,value]{ run_look(key+L"="+value,std::wstring{}); });
}
// The Look page's changes (S5): each KEY=VALUE checked against lg_look::keys and written again from the number or the
// choice, so nothing else reaches a command line. A change that comes while one is waiting in the queue joins it, the
// newest value of a key winning, and they go as one command: a slider sending 10 a second never builds a queue.
static std::mutex g_look_lock; static std::map<std::wstring,std::wstring> g_look_wanted; static bool g_look_queued{};
static bool look_queued() { std::lock_guard lock(g_look_lock); return g_look_queued; }
static void act_look(std::wstring const& arguments) {
    std::vector<std::pair<std::wstring,std::wstring>> checked;
    for(size_t start=0;start<arguments.size();) {
        auto end=arguments.find(L' ',start); if(end==std::wstring::npos) end=arguments.size();
        const std::wstring_view token=std::wstring_view(arguments).substr(start,end-start); start=end+1;
        if(token.empty()) continue;
        const auto eq=token.find(L'='); auto const* key=eq==std::wstring_view::npos ? nullptr : lg_look::find(token.substr(0,eq)); float value{};
        if(!key || !lg_look::parse(*key,token.substr(eq+1),value)) { log_line(L"look: refused: "+std::wstring(token)); return; }
        if(key->key==std::wstring_view(L"text_clarity")) { lg_look::write_text_clarity(value); log_line(L"look: shell text clarity="+lg_look::value_text(*key,value)); continue; }
        checked.emplace_back(key->key,lg_look::value_text(*key,value));
    }
    if(checked.empty()) return;
    const auto host=g_state.session_host(); if(host.empty()) return;
    bool post=false;
    { std::lock_guard lock(g_look_lock); for(auto const& [k,v]:checked) g_look_wanted[k]=v; if(!g_look_queued) post=g_look_queued=true; }
    if(!post) return;
    post_job([host]{
        std::wstring values;
        { std::lock_guard lock(g_look_lock); for(auto const& [k,v]:g_look_wanted) values+=L" "+k+L"="+v; g_look_wanted.clear(); g_look_queued=false; }
        run_look(values,host);
    });
}
// The DWM page's changes (S6), through style.ps1 dwm as a user would type them, each argument checked here:
//   on|off, title_bars=on|off, blur=N frost=N|off, look default, except|take RULE, remove except|take RULE, clear-crash.
// The steps that change what is in DWM (off, title bars off, the look, clear-crash) raise style.ps1's own UAC prompt;
// declined, it keeps what it saved and says "not approved". The job may wait on that prompt, so its limit is long.
static bool rule_value_ok(std::wstring_view v) {
    if(v.empty() || v.size()>200) return false;
    for(auto c:v) if(!((c<128 && std::iswalnum(c)) || std::wstring_view(L"._-+#@!~{}()[]:").find(c)!=std::wstring_view::npos)) return false;
    return true;
}
static std::wstring dwm_number(std::wstring const& text,double low,double high,bool high_open) {
    if(text.empty() || text.size()>12) return {};
    wchar_t* end{}; const double v=std::wcstod(text.c_str(),&end);
    if(!end || *end || !std::isfinite(v) || v<low || (high_open ? v>=high : v>high)) return {};
    wchar_t out[24]{}; swprintf(out,std::size(out),L"%g",v); return out;
}
static void act_dwm(std::wstring const& arguments) {
    // The window glass part is gone from this release (2026-12-23): the module was removed, so a change is refused with
    // the reason, never with a command that cannot work. "remove" still lets Setup take it out of an older install.
    std::vector<std::wstring> a;
    for(size_t start=0;start<arguments.size();) { auto end=arguments.find(L' ',start); if(end==std::wstring::npos) end=arguments.size(); if(end>start) a.push_back(arguments.substr(start,end-start)); start=end+1; }
    if(!(a.size()==1 && a[0]==L"remove")) {
        log_line(L"dwm: refused: the window glass part is not included in this release");
        balloon(lg_text::failed_title,lg_text::dwm_removed);
        return;
    }
    std::wstring args; bool ok=false;
    if(a.size()==1 && (a[0]==L"on" || a[0]==L"off" || a[0]==L"title_bars=on" || a[0]==L"title_bars=off" || a[0]==L"clear-crash")) { ok=true; args=a[0]; }
    else if(a.size()==2 && a[0]==L"look" && a[1]==L"default") { ok=true; args=L"look default"; }
    else if(!a.empty() && a.size()<=2 && std::all_of(a.begin(),a.end(),[](auto const& x){ return x.rfind(L"blur=",0)==0 || x.rfind(L"frost=",0)==0; })) {
        ok=true;
        for(auto const& x:a) {
            const bool blur=x.rfind(L"blur=",0)==0; const auto value=x.substr(blur ? 5 : 6);
            const auto n=blur ? dwm_number(value,1,30,true) : value==L"off" ? std::wstring(L"off") : dwm_number(value,1,16,false);
            if(n.empty()) ok=false; else args+=(args.empty() ? L"" : L" ")+std::wstring(blur ? L"blur=" : L"frost=")+n;
        }
    } else {
        const bool remove=!a.empty() && a[0]==L"remove"; const size_t first=remove ? 1 : 0;
        if(a.size()==first+2 && (a[first]==L"except" || a[first]==L"take")) {
            const auto eq=a[first+1].find(L'='); const auto kind=a[first+1].substr(0,eq==std::wstring::npos ? 0 : eq);
            if(eq!=std::wstring::npos && (kind==L"exe" || kind==L"class" || kind==L"package") && rule_value_ok(std::wstring_view(a[first+1]).substr(eq+1))) {
                ok=true; args=(remove ? L"remove " : L"")+a[first]+L" "+a[first+1];
            }
        }
    }
    if(!ok) { log_line(L"dwm: refused: "+arguments); return; }
    if(!g_pwsh_runs) { pwsh_required(L"dwm"); return; }
    command_job(L"dwm "+args,g_pwsh,L"-NoProfile -NonInteractive -ExecutionPolicy Bypass -File "+quote(script(L"mods\\liquid-glass-taskbar\\runtime\\style.ps1"))+L" dwm "+args,600000);
}
// ---- 界面显示文案：只清洗显示文字，不改内部标识、状态目录名或真实文件路径
static std::wstring ui_replace(std::wstring s,std::wstring_view from,std::wstring_view to) {
    if(from.empty()) return s;
    for(size_t p=0;(p=s.find(from,p))!=std::wstring::npos;p+=to.size()) s.replace(p,from.size(),to);
    return s;
}
static std::wstring leaf_name(std::wstring const& path) {
    std::wstring p=path;
    while(p.size()>1 && (p.back()==L'\\' || p.back()==L'/')) p.pop_back();
    const auto at=p.find_last_of(L"\\/");
    return at==std::wstring::npos ? p : p.substr(at+1);
}
static std::wstring ui_trim(std::wstring s) {
    while(!s.empty() && (s.back()==L' ' || s.back()==L'\t' || s.back()==L'\r')) s.pop_back();
    size_t a=0; while(a<s.size() && (s[a]==L' ' || s[a]==L'\t')) ++a;
    return s.substr(a);
}
static std::wstring ui_seconds(std::wstring s) {
    for(size_t i=0;i+2<s.size();++i) {
        if(!iswdigit(s[i])) continue;
        size_t j=i+1; while(j<s.size() && iswdigit(s[j])) ++j;
        if(j+1<s.size() && s[j]==L' ' && s[j+1]==L's' && (j+2==s.size() || !iswalpha(s[j+2]))) {
            s.replace(j,2,L" 秒"); i=j+1;
        }
    }
    return s;
}
static std::wstring scrub_paths(std::wstring s) {
    for(size_t i=0;i+2<s.size();) {
        const bool drive=((s[i]>=L'A'&&s[i]<=L'Z')||(s[i]>=L'a'&&s[i]<=L'z')) && s[i+1]==L':' && (s[i+2]==L'\\'||s[i+2]==L'/');
        if(!drive) { ++i; continue; }
        const bool program_files=_wcsnicmp(s.c_str()+i,L"C:\\Program Files",16)==0 || _wcsnicmp(s.c_str()+i,L"C:/Program Files",16)==0;
        size_t j=i+3;
        while(j<s.size()) {
            const wchar_t c=s[j];
            if(c==L'\n' || c==L'\r' || c==L')' || c==L'（' || c==L'）' || c==L'；' || c==L';' || c==L',' || c==L'，' || c==L'(') break;
            if(!program_files && (c==L' ' || c==L'\t')) break;
            ++j;
        }
        const auto leaf=leaf_name(s.substr(i,j-i));
        s.replace(i,j-i,leaf.empty() ? L"文件" : leaf);
        i+=(leaf.empty() ? 2 : leaf.size());
    }
    return s;
}
static std::wstring ui_plain(std::wstring s) {
    s=ui_replace(s,L"Liquid Glass DWM",L"玻光窗口玻璃");
    s=ui_replace(s,L"Liquid Glass",L"玻光 GlassGlow");
    s=ui_replace(s,L"LiquidGlass",L"玻光");
    s=ui_replace(s,L"liquid-glass-windows",L"玻光 GlassGlow");
    s=ui_replace(s,L"%LOCALAPPDATA%",L"本机用户目录");
    return scrub_paths(s);
}
static std::wstring plain_phase(std::wstring const& p) {
    if(p==L"session" || p==L"running") return L"运行中";
    if(p==L"starting") return L"正在启动";
    if(p==L"waiting") return L"等待重试";
    if(p==L"native" || p==L"fallback") return L"原生回退";
    if(p==L"stopped") return L"已停止";
    if(p==L"failed") return L"失败";
    if(p==L"off") return L"关闭";
    if(p.empty()) return L"无";
    return ui_plain(p);
}
static std::wstring plain_quality(std::wstring const& q) {
    if(q==L"custom") return L"自定义";
    if(q==L"visual-first") return L"视觉优先";
    if(q==L"power-saver") return L"省电";
    return ui_plain(q);
}
static std::wstring plain_backdrop(std::wstring const& b) {
    if(b==L"auto") return L"自动";
    if(b==L"live") return L"实时";
    if(b==L"still") return L"静态";
    return ui_plain(b);
}
static std::wstring plain_reason(std::wstring s) {
    s=ui_replace(s,L"rebind after a fault:",L"故障后重新启动：");
    s=ui_replace(s,L"fault slot=",L"故障位置 ");
    s=ui_replace(s,L" phase=tick",L"，阶段 计时");
    s=ui_replace(s,L" hr=0x",L"，错误码 0x");
    s=ui_replace(s,L" reason=",L"，原因：");
    s=ui_replace(s,L"capture freshness timeout:",L"捕获画面超时：");
    s=ui_replace(s,L"capture freshness timeout",L"捕获画面超时");
    s=ui_replace(s,L"capture timeout",L"捕获超时");
    s=ui_replace(s,L"no frame",L"未收到画面");
    s=ui_replace(s,L"previous poll",L"距上次轮询");
    s=ui_replace(s,L" after ",L"，等待 ");
    s=ui_replace(s,L"stop requested",L"已请求停止");
    s=ui_replace(s,L"next session in ",L"下次重试等待 ");
    s=ui_replace(s,L"Taskbar.View.dll is not loaded",L"任务栏组件未加载");
    s=ui_replace(s,L"early end",L"提前结束");
    s=ui_replace(s,L"not running",L"未运行");
    s=ui_replace(s,L"failed",L"失败");
    s=ui_replace(s,L"timeout",L"超时");
    s=ui_replace(s,L"stopped",L"已停止");
    s=ui_replace(s,L" ms",L" 毫秒");
    s=ui_replace(s,L" ago",L"前");
    s=ui_seconds(s);
    s=ui_replace(s,L", ",L"，");
    return ui_plain(s);
}
static std::wstring dwm_onoff(std::wstring const& v) {
    if(v==L"on") return L"开启";
    if(v==L"off") return L"关闭";
    return ui_plain(v);
}
static std::wstring translate_dwm_line(std::wstring line) {
    line=ui_trim(line);
    if(line.empty()) return {};
    auto starts=[&](wchar_t const* p){ return line.rfind(p,0)==0; };
    if(starts(L"task: ")) {
        auto v=line.substr(6); const bool missing=v.find(L"not installed")!=std::wstring::npos;
        const auto cut=v.find(L" ("); auto state=cut==std::wstring::npos ? v : v.substr(0,cut);
        if(state==L"Ready") state=L"就绪"; else if(state==L"Running") state=L"运行中";
        else if(state==L"Disabled") state=L"已禁用"; else if(state==L"not installed") state=L"未安装"; else state=ui_plain(state);
        return L"计划任务："+state+(missing ? L"" : L"（玻光窗口玻璃）");
    }
    if(starts(L"copy: ")) return L"安装位置："+leaf_name(ui_trim(line.substr(6)));
    if(starts(L"installed ")) {
        auto v=line.substr(10); const auto at=v.find(L" from ");
        if(at!=std::wstring::npos) return L"安装记录："+ui_trim(v.substr(0,at))+L"；来源："+leaf_name(ui_trim(v.substr(at+6)));
    }
    if(starts(L"switch: dwm=")) {
        auto v=line.substr(12); const auto cut=v.find(L' '); auto state=cut==std::wstring::npos ? v : v.substr(0,cut);
        return L"开关："+dwm_onoff(state)+L"（dwm.txt）";
    }
    if(starts(L"title bars: ")) {
        auto v=line.substr(12); const bool off=v.rfind(L"off",0)==0; const bool running=v.find(L"helper running")!=std::wstring::npos;
        return std::wstring(L"标题栏玻璃：")+(off ? L"关闭" : L"开启")+L"；辅助进程："+(running ? L"运行中" : L"未运行")+L"（dwm-title-bars.txt）";
    }
    if(starts(L"look: ")) {
        auto v=line.substr(6); const auto cut=v.find(L" ("); auto desc=cut==std::wstring::npos ? v : v.substr(0,cut);
        if(desc==L"the defaults") desc=L"默认值（模糊 4，磨砂 15）";
        else {
            desc=ui_replace(desc,L"the defaults",L"默认值");
            desc=ui_replace(desc,L"blur=",L"模糊 ");
            desc=ui_replace(desc,L"frost=off",L"磨砂关闭");
            desc=ui_replace(desc,L"frost=",L"磨砂 ");
        }
        return L"外观："+desc+L"（dwm-look.txt）";
    }
    if(starts(L"rules: ")) {
        auto v=ui_trim(line.substr(7)); const auto cut=v.find(L' ');
        auto count=cut==std::wstring::npos ? v : v.substr(0,cut);
        return L"规则："+count+L" 条（dwm-rules.txt）";
    }
    if(line==L"rules:") return L"规则：";
    if(starts(L"  except ")) return L"  排除窗口："+ui_plain(line.substr(9));
    if(starts(L"  take ")) return L"  整个背景使用："+ui_plain(line.substr(7));
    if(starts(L"log: readable only")) return L"日志：仅管理员 PowerShell 可读取";
    if(starts(L"last sign-in lines:")) return L"上次登录记录：";
    if(starts(L"elevated details")) return L"更多详情：需要管理员权限查看固定信息和系统服务重启记录。";
    std::wstring s=line;
    s=ui_replace(s,L"not approved: saved only (from the next sign-in)",L"未获管理员确认：设置已保存，将在下次登录时生效。");
    s=ui_replace(s,L"not approved: saved only",L"未获管理员确认：仅保存设置");
    s=ui_replace(s,L"not installed: saved only",L"尚未安装：仅保存设置");
    s=ui_replace(s,L"done in DWM",L"已在系统窗口中生效");
    s=ui_replace(s,L"title_bars: off, the helper stopped (windows have their own backdrops back)",L"标题栏玻璃：已关闭，辅助进程已停止（窗口恢复系统默认背景）");
    s=ui_replace(s,L"title_bars: off from the next sign-in; stopping the helper FAILED",L"标题栏玻璃：将在下次登录时关闭；停止辅助进程失败");
    s=ui_replace(s,L"title_bars: off from the next sign-in (the stop was not approved)",L"标题栏玻璃：将在下次登录时关闭（未确认管理员权限）");
    s=ui_replace(s,L"title_bars: on, the task started (it starts the helper)",L"标题栏玻璃：已开启，计划任务已启动");
    s=ui_replace(s,L"title_bars: on from the next sign-in",L"标题栏玻璃：将在下次登录时开启");
    s=ui_replace(s,L"title_bars: saved, but the DWM fake glass is not installed",L"标题栏玻璃：已保存，但窗口玻璃（高级）尚未安装");
    s=ui_replace(s,L"dwm: off, taken out of DWM",L"窗口玻璃（高级）：已关闭，并从系统中移除");
    s=ui_replace(s,L"dwm: off from the next sign-in, but the detach FAILED",L"窗口玻璃（高级）：将在下次登录时关闭，但卸载失败");
    s=ui_replace(s,L"dwm: off from the next sign-in (the detach was not approved)",L"窗口玻璃（高级）：将在下次登录时关闭（未确认管理员权限）");
    s=ui_replace(s,L"dwm: on, the task started (if DWM drew Acrylic since it last started, the fake glass waits for the next sign-in, and title bars keep their own look until then)",L"窗口玻璃（高级）：已开启，计划任务已启动");
    s=ui_replace(s,L"dwm: on from the next sign-in",L"窗口玻璃（高级）：将在下次登录时开启");
    s=ui_replace(s,L"dwm: saved, but the DWM fake glass is not installed (startup.ps1 -Action install ... -AllowDwmFakeGlass -DwmDirectory <build>)",L"窗口玻璃（高级）：已保存设置，但尚未安装");
    s=ui_replace(s,L"dwm: saved, but the DWM fake glass is not installed",L"窗口玻璃（高级）：已保存设置，但尚未安装");
    s=ui_replace(s,L"look saved:",L"外观已保存：");
    s=ui_replace(s,L"blur=",L"模糊 ");
    s=ui_replace(s,L"frost=off",L"磨砂关闭");
    s=ui_replace(s,L"frost=",L"磨砂 ");
    s=ui_replace(s,L": done in DWM",L"；已在系统窗口中生效");
    s=ui_replace(s,L"rule added:",L"规则已添加：");
    s=ui_replace(s,L"rule removed:",L"规则已删除：");
    s=ui_replace(s,L" except ",L" 排除窗口 ");
    s=ui_replace(s,L" take ",L" 整个背景使用 ");
    s=ui_replace(s,L" exe=",L" 程序 ");
    s=ui_replace(s,L" class=",L" 窗口类 ");
    s=ui_replace(s,L" package=",L" 应用包 ");
    s=ui_replace(s,L"clear-crash:",L"已重新允许：");
    s=ui_replace(s,L"no answer in time",L"等待超时，未收到结果");
    s=ui_replace(s,L"DWM fake glass",L"窗口玻璃（高级）");
    s=ui_replace(s,L"DWM",L"窗口玻璃");
    s=ui_replace(s,L"title bars",L"标题栏玻璃");
    s=ui_replace(s,L"not running",L"未运行");
    s=ui_replace(s,L"running",L"运行中");
    return ui_plain(s);
}
static std::wstring translate_dwm_text(std::wstring const& raw,bool keep_lines) {
    std::wstring out;
    for(size_t start=0;start<raw.size();) {
        auto end=raw.find(L'\n',start); if(end==std::wstring::npos) end=raw.size();
        auto line=translate_dwm_line(raw.substr(start,end-start)); start=end+1;
        if(line.empty()) continue;
        if(!out.empty()) out+=keep_lines ? L"\n" : L" ";
        out+=line;
    }
    return out;
}
// The DWM page's details: style.ps1 dwm's own report (the task, the copy, the switch, title bars, look, rules), read
// by the window's process when the page opens and after a change.
static void read_dwm_details() {
    if(g_pwsh.empty()) return;
    const auto exe=g_pwsh; const auto args=L"-NoProfile -NonInteractive -ExecutionPolicy Bypass -File "+quote(script(L"mods\\liquid-glass-taskbar\\runtime\\style.ps1"))+L" dwm";
    post_job([exe,args]{
        const auto r=run(exe,args,60000);
        auto* text=new std::wstring(r.timed_out ? std::wstring(L"等待超时，未收到结果") : translate_dwm_text(widen(r.out),true));
        if(!PostMessageW(g_window,msg_dwm_details,0,LPARAM(text))) delete text;
    },false);
}
// What a DWM change said, for the page: style.ps1's lines but its summary ("dwm=on title_bars=on (installed)").
static std::wstring dwm_said(Done const& done) {
    if(done.result.timed_out) return L"等待超时，未收到结果";
    std::wstring out; const auto text=widen(done.result.out);
    for(size_t start=0;start<text.size();) {
        auto end=text.find(L'\n',start); if(end==std::wstring::npos) end=text.size();
        auto line=text.substr(start,end-start); start=end+1; if(!line.empty() && line.back()==L'\r') line.pop_back();
        if(line.empty() || (line.rfind(L"dwm=",0)==0 && line.find(L" title_bars=")!=std::wstring::npos)) continue;
        line=translate_dwm_line(line);
        if(line.empty()) continue;
        out+=(out.empty() ? L"" : L" ")+line;
    }
    if(out.size()>600) out=out.substr(0,600)+L"…";
    return out.empty() ? L"操作失败（退出码 "+std::to_wstring(done.result.code)+L"）" : out;
}
static void act_profile_verb(std::wstring const& verb,std::wstring const& a,std::wstring const& b=L"") {
    if(!valid_name(a) || (verb==L"rename" && !valid_name(b))) return;
    const auto host=g_state.session_host(); if(host.empty()) return;
    const auto rest=verb+L" "+a+(b.empty() ? L"" : L" "+b);
    command_job(L"profile-"+rest,host,g_state.live ? L"--command "+g_state.session+L" style-profile "+rest : L"--style-profile "+rest,15000);
}
// ---- Setup from the panel (S7, D5) and removal
// The release folder: manifest.json beside mods\ (tools/release/build.ps1) names the build folders, relative to it.
struct Package { std::wstring version, taskbar, shell; bool found{}; };
static Package g_package; static unsigned g_windows_build{};
static bool g_removing{}, g_removed{}, g_uninstalling{}; // removed: its message is up, and nothing but quit is taken
static std::wstring g_last_failure;
static std::wstring package_dir(json::JsonObject const& builds,wchar_t const* key,wchar_t const* file) {
    const auto rel=jstr(builds,key);
    if(rel.empty() || rel.find(L"..")!=std::wstring::npos || rel.find(L':')!=std::wstring::npos || rel.find(L'"')!=std::wstring::npos) return {};
    auto dir=g_root+L"\\"+rel; for(auto& c:dir) if(c==L'/') c=L'\\';
    return exists(dir+L"\\"+file) ? dir : std::wstring();
}
static void read_package() {
    if(g_root.empty()) return;
    const auto manifest=read_json(g_root+L"\\manifest.json");
    if(manifest) {
        g_package.version=jstr(manifest,L"version");
        if(manifest.HasKey(L"builds") && manifest.GetNamedValue(L"builds").ValueType()==json::JsonValueType::Object) {
            const auto builds=manifest.GetNamedObject(L"builds");
            g_package.taskbar=package_dir(builds,L"taskbar",L"taskbar_runtime.dll");
            g_package.shell=package_dir(builds,L"shell",L"shell_glass_tap.dll");
        }
    }
    // One state source: consent.json names the builds actually running; manifest only fills gaps.
    if(const auto consent=read_json(g_state_dir+L"\\consent.json")) {
        const auto runtime=jstr(consent,L"runtime_directory");
        if(!runtime.empty() && exists(runtime+L"\\taskbar_runtime.dll")) g_package.taskbar=runtime;
        const auto shell=jstr(consent,L"shell_glass_directory");
        if(!shell.empty() && exists(shell+L"\\shell_glass_tap.dll")) g_package.shell=shell;
    }
    g_package.found=!g_package.taskbar.empty();
    if(g_package.version.empty()) { auto v=widen(read_file(g_root+L"\\VERSION")); while(!v.empty() && (v.back()==L'\n' || v.back()==L'\r' || v.back()==L' ')) v.pop_back(); g_package.version=v; }
    wchar_t build[16]{}; DWORD size=sizeof(build);
    if(RegGetValueW(HKEY_LOCAL_MACHINE,L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",L"CurrentBuildNumber",RRF_RT_REG_SZ,nullptr,build,&size)==ERROR_SUCCESS) g_windows_build=unsigned(_wtoi(build));
    log_line(L"package: "+(g_package.found ? L"version "+g_package.version+L", taskbar "+g_package.taskbar+(g_package.shell.empty() ? L"" : L", shell "+g_package.shell) : std::wstring(L"none (no manifest.json with builds)"))+L"; Windows build "+std::to_wstring(g_windows_build));
}
static bool windows_supported() { for(unsigned b:{22631U,26100U,26200U,26300U}) if(g_windows_build==b) return true; return false; }
static std::wstring own_exe() { wchar_t exe[MAX_PATH]{}; GetModuleFileNameW(nullptr,exe,MAX_PATH); return exe; }
// One step of a longer job, reported as a command is; true when it exited 0.
static bool run_step(std::wstring const& what,std::wstring const& exe,std::wstring const& arguments,DWORD timeout_ms) {
    log_line(L"run: "+what);
    auto* done=new Done{what,run(exe,arguments,timeout_ms),false,{}};
    done->ok=done->result.started && !done->result.timed_out && done->result.code==0;
    const bool ok=done->ok;
    log_line(L"done: "+what+L": exit "+std::to_wstring(done->result.code)+(done->result.timed_out ? L" (timed out)" : L"")+L": "+last_line(done->result.out));
    if(!PostMessageW(g_window,msg_done,0,LPARAM(done))) delete done;
    return ok;
}
static std::wstring pwsh_file(wchar_t const* relative) { return L"-NoProfile -NonInteractive -ExecutionPolicy Bypass -File "+quote(script(relative)); }
static bool write_ascii_file(std::wstring const& path,std::string const& text) {
    const HANDLE f=CreateFileW(path.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,CREATE_ALWAYS,0,nullptr);
    if(f==INVALID_HANDLE_VALUE) return false;
    DWORD written{}; const bool ok=WriteFile(f,text.data(),DWORD(text.size()),&written,nullptr) && written==text.size();
    CloseHandle(f); return ok;
}
// An optional shell target (search, banners, jumplists): saved to shell-targets.txt, then the supervisor is
// restarted with the same consented flags so the host set changes without touching any rendering code.
static void act_shell_target(std::wstring const& key,std::wstring const& value) {
    if(g_pwsh.empty() || !g_state.consent) return;
    if(key!=L"search" && key!=L"banners" && key!=L"jumplists") return;
    if(value!=L"on" && value!=L"off") return;
    const auto consent=read_json(g_state_dir+L"\\consent.json");
    if(!consent || !jbool(consent,L"shell_glass")) { log_line(L"shell target: refused (shell glass not consented)"); return; }
    const std::wstring shell_dir=jstr(consent,L"shell_glass_directory");
    if(shell_dir.empty()) { log_line(L"shell target: refused (no shell glass directory)"); return; }
    const bool on=value==L"on";
    const auto old=read_file(g_state_dir+L"\\shell-targets.txt");
    bool search=old.find("search=1")!=std::string::npos;
    bool banners=old.find("banners=1")!=std::string::npos;
    bool jumplists=old.find("jumplists=1")!=std::string::npos;
    if(key==L"search") search=on; else if(key==L"banners") banners=on; else jumplists=on;
    const std::string text=std::string("search=")+(search?"1":"0")+"\nbanners="+(banners?"1":"0")+"\njumplists="+(jumplists?"1":"0")+"\n";
    if(!write_ascii_file(g_state_dir+L"\\shell-targets.txt",text)) { log_line(L"shell target: could not write shell-targets.txt"); return; }
    const std::wstring shell=pwsh_file(L"mods\\liquid-glass-start-menu\\runtime\\shell_glass.ps1");
    const std::wstring stop=shell+L" -Action stop -StateDirectory "+quote(g_state_dir);
    std::wstring start=shell+L" -Action start -Directory "+quote(shell_dir)+L" -StateDirectory "+quote(g_state_dir)+L" -AllowShellGlass";
    if(jbool(consent,L"shell_flyouts")) start+=L" -AllowShellFlyouts";
    if(jbool(consent,L"shell_banners")) start+=L" -AllowShellBanners";
    if(jbool(consent,L"shell_jumplists")) start+=L" -AllowJumpLists";
    const std::wstring what=L"shell target "+key+L" "+value;
    log_line(L"shell target: "+key+L" "+value);
    post_job([exe=g_pwsh,what,stop,start]{
        if(!run_step(what+L": stop",exe,stop,90000)) return;
        run_step(what+L": start",exe,start,90000);
    });
}
// setup fps=N shell=0|1 flyouts=0|1 banners=0|1 jumplists=0|1 dwm=0|1, sent by the Set up page once the three
// consents the taskbar glass needs are ticked. The builds come from the release folder's manifest, never from the
// command. As INSTALL.md's lines, in order, stopping at the first that fails: the folder unblocked, the shell glass
// build made readable by the shell hosts, startup.ps1 -Action install with the choices and this panel (a UAC prompt for
// the DWM part), then started.
static void act_setup(std::wstring const& arguments) {
    std::map<std::wstring,std::wstring> v;
    for(size_t start=0;start<arguments.size();) { auto end=arguments.find(L' ',start); if(end==std::wstring::npos) end=arguments.size(); const auto t=arguments.substr(start,end-start); start=end+1; const auto eq=t.find(L'='); if(eq!=std::wstring::npos) v[t.substr(0,eq)]=t.substr(eq+1); }
    auto flag=[&](wchar_t const* k){ return v[k]==L"1"; };
    const auto fps=v[L"fps"];
    if(fps!=L"30" && fps!=L"60" && fps!=L"120" && fps!=L"144" && fps!=L"240") { log_line(L"setup: refused: "+arguments); return; }
    if(g_pwsh.empty() || !g_package.found || g_state.consent) { log_line(L"setup: refused (no pwsh, no release folder, or set up already)"); return; }
    const bool shell=flag(L"shell") && !g_package.shell.empty();
    std::wstring install=pwsh_file(L"mods\\liquid-glass-taskbar\\runtime\\startup.ps1")+L" -Action install -RuntimeDirectory "+quote(g_package.taskbar)
        +L" -FramesPerSecond "+fps+L" -ExclusiveDiagnosticsOwner -AllowWholeTaskbarCaptureExclusion -AllowNativeBackgroundReplacement";
    if(shell) install+=L" -ShellGlassDirectory "+quote(g_package.shell)+L" -AllowShellGlass"+(flag(L"flyouts") ? L" -AllowShellFlyouts" : L"")+(flag(L"banners") ? L" -AllowShellBanners" : L"")+(flag(L"jumplists") ? L" -AllowJumpLists" : L"");
    install+=L" -PanelPath "+quote(own_exe())+L" -StateDirectory "+quote(g_state_dir);
    std::wstring root=g_root; std::wstring escaped; for(auto c:root) { escaped+=c; if(c==L'\'') escaped+=L'\''; }
    const auto unblock=L"-NoProfile -NonInteractive -Command \"Get-ChildItem -LiteralPath '"+escaped+L"' -Recurse -File | Unblock-File\"";
    const auto grant=pwsh_file(L"mods\\liquid-glass-start-menu\\runtime\\grant_access.ps1")+L" -Directory "+quote(g_package.shell);
    const auto start=pwsh_file(L"mods\\liquid-glass-taskbar\\runtime\\startup.ps1")+L" -Action launch -SettleSeconds 0 -StateDirectory "+quote(g_state_dir);
    log_line(L"setup: "+arguments);
    post_job([exe=g_pwsh,unblock,grant,install,start,shell]{
        if(!run_step(L"setup: unblock the folder",exe,unblock,120000)) return;
        if(shell && !run_step(L"setup: the shell glass build readable by the shell hosts",exe,grant,120000)) return;
        if(!run_step(L"setup: install",exe,install,600000)) return;
        run_step(L"setup: start",exe,start,240000);
    });
}
// remove: startup.ps1 -Action remove (the sign-in start, the Start menu entry, the DWM part with a UAC prompt), then
// always_on.ps1 -Action stop. If the removal fails (a declined prompt), nothing is stopped. Done, the panel says to sign
// out before deleting the folder, and quits.
static constexpr UINT msg_removed=WM_APP+8;
static void act_remove() {
    if(g_pwsh.empty() || g_removing) return;
    g_removing=true;
    const auto remove=pwsh_file(L"mods\\liquid-glass-taskbar\\runtime\\startup.ps1")+L" -Action remove -StateDirectory "+quote(g_state_dir);
    const auto stop=pwsh_file(L"mods\\liquid-glass-taskbar\\runtime\\always_on.ps1")+L" -Action stop -StateDirectory "+quote(g_state_dir);
    post_job([exe=g_pwsh,remove,stop]{
        if(!run_step(L"remove",exe,remove,600000)) { PostMessageW(g_window,msg_removed,0,0); return; }
        run_step(L"remove: stop the glass",exe,stop,600000);
        PostMessageW(g_window,msg_removed,1,0);
    });
}
static void act_open_file(std::wstring const& path) { if(exists(path)) ShellExecuteW(nullptr,L"open",path.c_str(),nullptr,nullptr,SW_SHOWNORMAL); }
// uninstall: launch the package root's uninstall.ps1 in a visible console. The script stops the glass, removes
// shortcuts and the install folder, then asks whether to keep %LOCALAPPDATA%\GlassGlow.
static void act_uninstall() {
    if(g_uninstalling) return;
    const std::wstring script=g_root+L"\\uninstall.ps1";
    if(!g_pwsh_runs || !exists(script)) {
        g_last_failure=L"uninstall: uninstall.ps1 or PowerShell 7 not found";
        log_line(g_last_failure);
        return;
    }
    g_uninstalling=true;
    const std::wstring args=L"-NoProfile -ExecutionPolicy Bypass -File \""+script+L"\"";
    const auto result=ShellExecuteW(nullptr,L"open",g_pwsh.c_str(),args.c_str(),g_root.c_str(),SW_SHOWNORMAL);
    if(reinterpret_cast<INT_PTR>(result)<=32) {
        g_uninstalling=false;
        g_last_failure=L"uninstall: could not start uninstall.ps1 (ShellExecute "+std::to_wstring(reinterpret_cast<INT_PTR>(result))+L")";
        log_line(g_last_failure);
        return;
    }
    log_line(L"uninstall: started "+script);
}
static void act_retry() {
    if(!g_state.live) return;
    command_job(L"retry",g_state.session_host(),L"--command "+g_state.session+L" retry",15000);
}

// The state as text: the Status page's cards, and the report copied for an issue.
static std::wstring host_name(std::wstring const& key) {
    for(auto const& [k,v]:lg_text::host_names) if(key==k) return v;
    return key;
}
static std::vector<std::pair<std::wstring,std::wstring>> status_sections(State const& s) {
    namespace t=lg_text;
    std::vector<std::pair<std::wstring,std::wstring>> out;
    std::wstring glass=t::st_keeper+std::wstring(s.keeper_alive ? t::st_running : t::st_not_running)+t::st_phase+plain_phase(s.phase)
        +L"，"+std::to_wstring(s.sessions)+t::st_sessions+std::to_wstring(s.early_ends)+t::st_early;
    if(!s.reason.empty()) glass+=L"\n"+std::wstring(t::st_last)+plain_reason(s.reason);
    if(!s.keeper_updated.empty()) glass+=L"\n"+std::wstring(t::st_since)+s.keeper_updated;
    glass+=L"\n"+std::wstring(t::st_build)+leaf_name(s.runtime_dir.empty() ? s.consent_runtime_dir : s.runtime_dir);
    out.emplace_back(t::card_glass,glass);
    std::wstring session;
    if(s.live) {
        session=t::st_drawing+std::to_wstring(s.presents)+t::st_frames+std::to_wstring(s.fps_active)+t::st_fps_most+plain_quality(s.quality_active)+(s.on_battery ? t::st_on_battery : L"")+L")";
        session+=L"\n"+std::wstring(t::st_backdrop)+(s.backdrop_still ? t::st_still : t::st_live)+t::st_asked+plain_backdrop(s.backdrop)+L")";
        std::wstring why;
        if(s.display_virtual) why+=t::st_why_virtual; if(s.remote_session) why+=t::st_why_remote;
        if(s.screen_capture) why+=t::st_why_recording; if(s.fullscreen_app) why+=t::st_why_fullscreen;
        if(!why.empty()) { why.pop_back(); session+=L"\n"+std::wstring(t::st_still_because)+why; }
    } else session=t::st_no_session;
    out.emplace_back(t::card_session,session);
    std::wstring surfaces;
    for(unsigned f=0;f<lg_surfaces::family_count;++f) {
        const auto b=lg_surfaces::bit(f);
        surfaces+=std::wstring(f ? L"\n" : L"")+t::surface_names[f]+L": "+((s.surfaces_off&b) ? t::off_word : (s.surfaces_fake&b) ? t::mark_fake : t::on_word);
        if(s.faulted&b) surfaces+=std::wstring(L"; ")+t::mark_faulted; else if(s.refused&b) surfaces+=std::wstring(L"; ")+t::mark_refused;
    }
    out.emplace_back(t::card_surfaces,surfaces);
    std::wstring shell;
    for(size_t i=0;i<s.shell_hosts.size();++i) {
        shell+=(i ? L"\n" : L"")+host_name(s.shell_hosts[i].first)+L"："+plain_phase(s.shell_hosts[i].second);
        if(i<s.shell_last.size() && !s.shell_last[i].empty()) shell+=L"（"+plain_reason(s.shell_last[i])+L"）";
    }
    out.emplace_back(t::card_shell,shell.empty() ? std::wstring(t::st_not_started) : shell);
    std::wstring dwm;
    if(!s.dwm_installed) dwm=t::st_not_installed;
    else dwm=std::wstring(t::st_dwm_switch)+(s.dwm_on ? t::on_word : t::off_word)+t::st_dwm_titles+(s.title_bars ? t::on_word : t::off_word)
        +L"\n"+t::st_dwm_in+(s.dwm_in ? t::yes_word : t::no_word)+(s.dwm_blind ? t::st_dwm_blind : L"");
    out.emplace_back(t::card_dwm,dwm);
    out.emplace_back(t::card_sign_in,std::wstring(s.shortcut ? t::on_cap : t::off_cap)+(s.consent ? t::st_consent_saved+std::to_wstring(s.consent_fps)+t::st_fps : std::wstring(t::st_not_set_up)));
    return out;
}
static std::wstring status_report() {
    std::wstring text=std::wstring(lg_text::app)+lg_text::st_report+full_tip()+L"\n";
    for(auto const& [title,body]:status_sections(g_state)) text+=L"\n["+title+L"]\n"+body+L"\n";
    return text;
}
static void act_report() {
    const auto text=status_report();
    if(!OpenClipboard(g_window)) return;
    EmptyClipboard();
    const HGLOBAL memory=GlobalAlloc(GMEM_MOVEABLE,(text.size()+1)*sizeof(wchar_t));
    if(memory) { memcpy(GlobalLock(memory),text.c_str(),(text.size()+1)*sizeof(wchar_t)); GlobalUnlock(memory); if(!SetClipboardData(CF_UNICODETEXT,memory)) GlobalFree(memory); }
    CloseClipboard(); log_line(L"status report copied ("+std::to_wstring(text.size())+L" characters)");
}

// What the window shows, copied under a lock for its own thread.
struct View { State state; std::vector<Profile> profiles; int pending{}; std::wstring last_failure, dwm_result, dwm_details; };
static std::mutex g_view_lock; static View g_view;
static std::wstring g_dwm_result, g_dwm_details; // the last DWM change's words; style.ps1 dwm's report
// The window runs as a process of its own (GlassGlow.exe --window), so the tray never loads XAML (P5). There its
// changes go to the tray's queue, and the tray sends back how many are pending and the last failure.
static bool g_window_process{}; static int g_remote_pending{}; static std::wstring g_remote_failure, g_remote_dwm;
static void notify_window();
static void open_window();
static void close_window();
static void publish_view() {
    { std::lock_guard lock(g_view_lock); g_view.state=g_state; g_view.profiles=g_profiles; g_view.pending=g_pending+g_remote_pending;
      g_view.last_failure=g_remote_failure.empty() ? g_last_failure : g_remote_failure;
      g_view.dwm_result=g_remote_dwm.empty() ? g_dwm_result : g_remote_dwm; g_view.dwm_details=g_dwm_details; }
    notify_window();
}
static void act_open() { open_window(); }

enum : UINT { id_open=1, id_pause, id_resume, id_sign_in, id_logs, id_quit, id_backdrop=20, id_profile=100 };
static void show_menu(POINT at) {
    const HMENU menu=CreatePopupMenu(), profiles=CreatePopupMenu(), backdrop=CreatePopupMenu();
    AppendMenuW(menu,MF_STRING,id_open,lg_text::menu_open); SetMenuDefaultItem(menu,id_open,FALSE);
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    // The glass is running when the keeper is and the session's rendering is on (2026-12-23; simplify-5: OFF leaves
    // the keeper up and only disables rendering, so the menu says "ON" from the switch, not the keeper alone).
    const bool running=g_state.keeper_alive && g_state.enabled;
    AppendMenuW(menu,MF_STRING|(g_state.consent ? 0 : MF_GRAYED),running ? id_pause : id_resume,running ? lg_text::menu_pause : lg_text::menu_resume);
    if(g_profiles.empty()) AppendMenuW(profiles,MF_STRING|MF_GRAYED,0,lg_text::menu_profiles_none);
    for(size_t i=0;i<g_profiles.size();++i) {
        const auto& p=g_profiles[i];
        AppendMenuW(profiles,MF_STRING|(p.active ? MF_CHECKED : 0),id_profile+UINT(i),(p.name+(p.modified ? lg_text::modified : L"")).c_str());
        if(p.builtin && i+1<g_profiles.size() && !g_profiles[i+1].builtin) AppendMenuW(profiles,MF_SEPARATOR,0,nullptr);
    }
    const bool can_style=g_state.consent && !g_state.session_host().empty();
    AppendMenuW(menu,MF_POPUP|(can_style ? 0 : MF_GRAYED),UINT_PTR(profiles),lg_text::menu_profiles);
    wchar_t const* modes[]{L"auto",L"live",L"still"}; wchar_t const* labels[]{lg_text::menu_backdrop_auto,lg_text::menu_backdrop_live,lg_text::menu_backdrop_still};
    for(UINT i=0;i<3;++i) AppendMenuW(backdrop,MF_STRING,id_backdrop+i,labels[i]);
    for(UINT i=0;i<3;++i) if(g_state.backdrop==modes[i]) CheckMenuRadioItem(backdrop,id_backdrop,id_backdrop+2,id_backdrop+i,MF_BYCOMMAND);
    AppendMenuW(menu,MF_POPUP|(can_style ? 0 : MF_GRAYED),UINT_PTR(backdrop),lg_text::menu_backdrop);
    AppendMenuW(menu,MF_STRING|(g_state.consent ? 0 : MF_GRAYED)|(g_state.shortcut ? MF_CHECKED : 0),id_sign_in,lg_text::menu_sign_in);
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING,id_logs,lg_text::menu_logs);
    AppendMenuW(menu,MF_STRING,id_quit,lg_text::menu_quit);
    SetForegroundWindow(g_window);
    const UINT id=UINT(TrackPopupMenuEx(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY|(GetSystemMetrics(SM_MENUDROPALIGNMENT) ? TPM_RIGHTALIGN : TPM_LEFTALIGN),at.x,at.y,g_window,nullptr));
    const DWORD menu_error=id ? 0 : GetLastError();
    PostMessageW(g_window,WM_NULL,0,0);
    log_line(L"menu closed: item "+std::to_wstring(id)+(menu_error ? L", error "+std::to_wstring(menu_error) : std::wstring())+L"; foreground "+(GetForegroundWindow()==g_window ? L"ours" : L"another window"));
    std::vector<Profile> chosen_list=g_profiles;
    DestroyMenu(menu); // destroys the submenus too
    if(!id) return;

    if(g_pending>0 && id!=id_open && id!=id_logs && id!=id_quit) { balloon(lg_text::app,lg_text::busy); return; }
    switch(id) {
    case id_open: act_open(); break;
    case id_pause: act_pause(); break;
    case id_resume: act_resume(); break;
    case id_sign_in: act_sign_in(!g_state.shortcut); break;
    case id_logs: act_logs(); break;
    case id_quit: act_quit(); break;
    default:
        if(id>=id_backdrop && id<id_backdrop+3) act_backdrop(modes[id-id_backdrop]);
        else if(id>=id_profile && id-id_profile<chosen_list.size()) act_profile(chosen_list[id-id_profile].name);
    }
}
static POINT menu_point() {
    POINT p{}; GetCursorPos(&p); return p;
}

// ---- --do commands from a second start (and the gate)
static void do_command(std::wstring const& line) {
    log_line(L"do: "+line);
    const auto sp=line.find(L' '); const auto verb=line.substr(0,sp); const auto arg=sp==std::wstring::npos ? std::wstring() : line.substr(sp+1);
    // Removed (S7): its message's own loop still hands commands here; only quit is taken.
    if(g_removed && verb!=L"quit") { log_line(L"do: not taken: Liquid Glass is removed"); return; }
    if(verb==L"open") act_open();
    else if(verb==L"menu") show_menu(menu_point());
    else if(verb==L"pause") act_pause();
    else if(verb==L"resume") act_resume();
    else if(verb==L"profile" && !arg.empty()) act_profile(arg);
    else if(verb==L"backdrop" && (arg==L"auto" || arg==L"live" || arg==L"still")) act_backdrop(arg);
    else if(verb==L"signin" && (arg==L"on" || arg==L"off")) act_sign_in(arg==L"on");
    else if(verb==L"refresh") { refresh(); read_profiles(); }
    else if(verb==L"quit") act_quit();
    // The window's (S4).
    else if(verb==L"close") close_window();
    else if(verb==L"surface") { const auto sp2=arg.find(L' '); if(sp2!=std::wstring::npos) act_surface(arg.substr(0,sp2),arg.substr(sp2+1)); }
    else if(verb==L"shell-target") { const auto sp2=arg.find(L' '); if(sp2!=std::wstring::npos) act_shell_target(arg.substr(0,sp2),arg.substr(sp2+1)); }
    else if(verb==L"style") { const auto eq=arg.find(L'='); if(eq!=std::wstring::npos) act_style(arg.substr(0,eq),arg.substr(eq+1)); }
    else if(verb==L"look") act_look(arg);
    else if(verb==L"dwm") act_dwm(arg);
    else if(verb==L"setup") act_setup(arg);
    else if(verb==L"remove") act_remove();
    else if(verb==L"uninstall") act_uninstall();
    else if(verb==L"disclosure") act_open_file(g_root+L"\\DISCLOSURE.md");
    else if(verb==L"folder") act_open_file(g_root);
    else if(verb==L"github") ShellExecuteW(nullptr,L"open",L"https://github.com/lider-a-s/GlassGlow",nullptr,nullptr,SW_SHOWNORMAL);
    else if(verb==L"profile-save" || verb==L"profile-delete") act_profile_verb(verb.substr(8),arg);
    else if(verb==L"profile-rename") { const auto sp2=arg.find(L' '); if(sp2!=std::wstring::npos) act_profile_verb(L"rename",arg.substr(0,sp2),arg.substr(sp2+1)); }
    else if(verb==L"retry") act_retry();
    else if(verb==L"logs") act_logs();
    else if(verb==L"dumps") act_dumps();
    else if(verb==L"report") act_report();
    else log_line(L"do: unknown command");
    publish_view();
}

// ---- watching the state folders
static void watch() {
    const HANDLE dir=CreateFileW(g_data.c_str(),FILE_LIST_DIRECTORY,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS,nullptr);
    if(dir==INVALID_HANDLE_VALUE) { log_line(L"watch: the data folder could not be opened"); return; }
    alignas(DWORD) char buffer[16384];
    for(;;) {
        DWORD got=0;
        if(!ReadDirectoryChangesW(dir,buffer,sizeof(buffer),TRUE,FILE_NOTIFY_CHANGE_FILE_NAME|FILE_NOTIFY_CHANGE_LAST_WRITE|FILE_NOTIFY_CHANGE_DIR_NAME,&got,nullptr,nullptr)) { Sleep(1000); continue; }
        bool relevant=got==0; // an overflow: read everything again
        for(auto* p=reinterpret_cast<FILE_NOTIFY_INFORMATION*>(buffer);got;) {
            const std::wstring name(p->FileName,p->FileNameLength/sizeof(wchar_t));
            const bool json_file=name.size()>5 && name.ends_with(L".json");
            if(json_file || name==L"style.txt" || name==L"surfaces.txt" || name==L"shell-targets.txt" || name==L"profile.txt" || name==L"dwm.txt" || name.rfind(L"profiles\\",0)==0) relevant=true;
            if(!p->NextEntryOffset) break; p=reinterpret_cast<FILE_NOTIFY_INFORMATION*>(reinterpret_cast<char*>(p)+p->NextEntryOffset);
        }
        if(relevant) PostMessageW(g_window,msg_changed,0,0);
    }
}

static bool common_start(HINSTANCE instance,wchar_t const* class_name,std::wstring const& what);
static LRESULT CALLBACK window_proc(HWND window,UINT message,WPARAM w,LPARAM l);
#include "window.hpp"

static constexpr UINT_PTR timer_poll=1, timer_debounce=2, timer_startup_folder=3, timer_selfcheck=4;
static LRESULT CALLBACK window_proc(HWND window,UINT message,WPARAM w,LPARAM l) {
    if(message==g_taskbar_created && g_taskbar_created) { log_line(L"the taskbar was made again (Explorer restarted)"); show_icon(true); return 0; }
    switch(message) {
    case msg_tray:
        switch(LOWORD(l)) {
        case NIN_SELECT: case NIN_KEYSELECT: act_open(); return 0;
        case WM_CONTEXTMENU: show_menu(POINT{GET_X_LPARAM(w),GET_Y_LPARAM(w)}); return 0;
        }
        return 0;
    case msg_changed: SetTimer(window,timer_debounce,300,nullptr); return 0;
    case msg_done: {
        std::unique_ptr<Done> done(reinterpret_cast<Done*>(l));
        std::wstring reason=strip_ansi(last_line(done->result.out));
        if(reason.rfind(L"FAIL ",0)==0) reason=reason.substr(5);
        // The Look page's own message: the reason first, never the long list of keys (2026-12-23).
        const auto said=done->what==L"look" ? std::wstring(L"外观参数：")+(!done->note.empty() ? done->note : done->result.timed_out ? std::wstring(L"没有按时回答") : reason.empty() ? std::wstring(L"命令没有回答") : reason)
            : done->what+L": "+(done->result.timed_out ? L"no answer in time" : reason);
        if(!done->ok) balloon(lg_text::failed_title,said);
        g_last_failure=done->ok ? std::wstring() : said;
        if(done->what.rfind(L"dwm ",0)==0) g_dwm_result=dwm_said(*done);
        refresh();
        // The profiles again: after a look change too (the active one is marked changed), once no other is waiting.
        if(done->what.rfind(L"profile",0)==0 || done->what==L"resume" || (done->what.rfind(L"look",0)==0 && !look_queued())) read_profiles();
        return 0;
    }
    case msg_profiles: { std::unique_ptr<std::vector<Profile>> list(reinterpret_cast<std::vector<Profile>*>(l)); if(!list->empty()) g_profiles=*list; publish_view(); return 0; }
    case WM_COPYDATA: {
        auto const* data=reinterpret_cast<COPYDATASTRUCT const*>(l);
        // Run after the sender has its answer: a menu or a dialog inside another process's sent message misbehaves.
        if(data && data->dwData==0x4C47 && data->cbData<=8192) { // a Look page's Revert holds every key
            auto* text=new std::wstring(static_cast<wchar_t const*>(data->lpData),data->cbData/sizeof(wchar_t));
            if(!PostMessageW(window,msg_do,0,LPARAM(text))) delete text;
        }
        return TRUE;
    }
    case msg_do: { std::unique_ptr<std::wstring> text(reinterpret_cast<std::wstring*>(l)); do_command(*text); return 0; }
    case msg_pending: publish_view(); return 0;
    case msg_removed: {
        g_removing=false;
        if(!w) { refresh(); return 0; } // not removed: the failure is shown as any other
        g_removed=true; log_line(L"removed: the panel quits");
        close_window();
        NOTIFYICONDATAW nid{}; nid.cbSize=sizeof(nid); nid.hWnd=window; nid.uID=1; Shell_NotifyIconW(NIM_DELETE,&nid);
        MessageBoxW(nullptr,lg_text::removed_text,lg_text::removed_title,MB_OK|MB_ICONINFORMATION|MB_SETFOREGROUND|MB_TOPMOST);
        PostMessageW(window,WM_CLOSE,0,0); return 0;
    }
    case msg_dwm_details: {
        std::unique_ptr<std::wstring> text(reinterpret_cast<std::wstring*>(l));
        while(!text->empty() && (text->back()==L'\n' || text->back()==L'\r' || text->back()==L' ')) text->pop_back();
        std::wstring clean; for(auto c:*text) if(c!=L'\r') clean+=c;
        g_dwm_details=clean; publish_view(); return 0;
    }
    case WM_TIMER:
        if(w==timer_debounce) { KillTimer(window,timer_debounce); const bool profiles_before=!g_profiles.empty(); refresh(); if(profiles_before) read_profiles(); }
        else if(w==timer_poll) refresh();
        else if(w==timer_startup_folder) { KillTimer(window,timer_startup_folder); refresh(); }
        else if(w==timer_selfcheck) { KillTimer(window,timer_selfcheck); if(!g_pwsh_runs) show_pwsh_dialog(); }
        return 0;
    case WM_SETTINGCHANGE:
        if(l && std::wstring_view(reinterpret_cast<wchar_t const*>(l))==L"ImmersiveColorSet") show_icon(false);
        return 0;
    case WM_DISPLAYCHANGE: case WM_DPICHANGED: show_icon(false); return 0;
    case WM_ENDSESSION: if(w) { NOTIFYICONDATAW nid{}; nid.cbSize=sizeof(nid); nid.hWnd=window; nid.uID=1; Shell_NotifyIconW(NIM_DELETE,&nid); } return 0;
    case WM_CLOSE: {
        NOTIFYICONDATAW nid{}; nid.cbSize=sizeof(nid); nid.hWnd=window; nid.uID=1; Shell_NotifyIconW(NIM_DELETE,&nid);
        log_line(g_quit_stopped ? L"quit (keeper and shell stopped)" : g_quit_nothing ? L"quit (the glass was not running)" : L"quit (the glass runs on)"); DestroyWindow(window); return 0;
    }
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(window,message,w,l);
}

// The package root: the folder holding mods\liquid-glass-taskbar\runtime\startup.ps1, above the panel's own folder.
static std::wstring find_root() {
    wchar_t path[MAX_PATH]{}; GetModuleFileNameW(nullptr,path,MAX_PATH);
    std::wstring dir(path);
    for(int up=0;up<6;++up) {
        const auto at=dir.find_last_of(L'\\'); if(at==std::wstring::npos) break; dir.resize(at);
        if(exists(dir+L"\\mods\\liquid-glass-taskbar\\runtime\\startup.ps1")) return dir;
    }
    return {};
}

// State directory migration: %LOCALAPPDATA%\LiquidGlass -> %LOCALAPPDATA%\GlassGlow. The whole tree is copied only
// when the new directory is absent and the legacy one exists; the legacy directory is kept. A private staging tree is
// renamed into place so an interrupted copy cannot leave a half-filled new directory.
static bool copy_state_tree(std::wstring const& from,std::wstring const& to) {
    if(!CreateDirectoryW(to.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS) return false;
    WIN32_FIND_DATAW entry{};
    const HANDLE find=FindFirstFileW((from+L"\\*").c_str(),&entry);
    if(find==INVALID_HANDLE_VALUE) return GetLastError()==ERROR_FILE_NOT_FOUND;
    bool ok=true;
    do {
        if(std::wstring(entry.cFileName)==L"." || std::wstring(entry.cFileName)==L"..") continue;
        const std::wstring source=from+L"\\"+entry.cFileName, target=to+L"\\"+entry.cFileName;
        if(entry.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) ok=copy_state_tree(source,target);
        else ok=CopyFileW(source.c_str(),target.c_str(),TRUE)!=FALSE;
        if(!ok) break;
    } while(FindNextFileW(find,&entry));
    FindClose(find);
    return ok;
}
static bool migrate_state_directory(std::wstring const& legacy,std::wstring const& current,std::wstring& note,bool& migrated) {
    migrated=false;
    if(exists(current)) return true;
    if(!exists(legacy)) return true;
    const HANDLE mutex=CreateMutexW(nullptr,FALSE,L"Local\\GlassGlow.StateMigration");
    if(!mutex) return false;
    const DWORD waited=WaitForSingleObject(mutex,10000);
    bool ok=waited==WAIT_OBJECT_0 || waited==WAIT_ABANDONED;
    if(!ok) note=L"state migration FAILED: lock timeout";
    else if(!exists(current) && exists(legacy)) {
        const std::wstring stage=current+L".migrating."+std::to_wstring(GetCurrentProcessId());
        if(exists(stage) || !copy_state_tree(legacy,stage) || !MoveFileExW(stage.c_str(),current.c_str(),0)) ok=false;
        else { migrated=true; note=L"state migration: copied "+legacy+L" to "+current+L"; legacy directory kept"; }
        if(!ok) note=L"state migration FAILED: "+legacy+L" to "+current;
    }
    if(waited==WAIT_OBJECT_0 || waited==WAIT_ABANDONED) ReleaseMutex(mutex);
    CloseHandle(mutex);
    return ok;
}

// What the tray and the window's process share: the paths, the log, the hidden window that the worker's results and
// commands come to (class: LiquidGlassPanel for the tray, LiquidGlassPanelWorker in the window's process), the worker
// and the watcher.
static bool common_start(HINSTANCE instance,wchar_t const* class_name,std::wstring const& what) {
    winrt::init_apartment(winrt::apartment_type::single_threaded);
    wchar_t local[MAX_PATH]{}; GetEnvironmentVariableW(L"LOCALAPPDATA",local,MAX_PATH);
    const std::wstring base(local), legacy=base+L"\\LiquidGlass";
    g_data=base+L"\\GlassGlow"; g_state_dir=g_data+L"\\always-on"; g_log_path=g_data+L"\\panel-log.txt";
    std::wstring migration_note; bool migrated=false;
    if(!migrate_state_directory(legacy,g_data,migration_note,migrated)) return false;
    CreateDirectoryW(g_data.c_str(),nullptr);
    if(migrated) log_line(migration_note);
    g_root=find_root(); g_pwsh=find_pwsh();
    log_line(L"===== "+what+L" (pid "+std::to_wstring(GetCurrentProcessId())+L"); root "+(g_root.empty() ? L"NOT FOUND" : g_root)+L"; pwsh "+(g_pwsh.empty() ? L"not found" : g_pwsh));
    // The self-check: pwsh.exe found is not enough; it has to run (2026-12-22, the 26H2 update's broken alias).
    check_pwsh();
    log_line(std::wstring(L"pwsh self-check: ")+(g_pwsh_runs ? L"ok" : L"FAILED")+(g_pwsh.empty() ? std::wstring() : L" · "+g_pwsh)+
        (g_pwsh_runs ? std::wstring() : L" · "+g_pwsh_check_detail));
    read_package();
    {   // Compat self-check (2026-12-23): say why the glass may stay native, instead of failing silently.
        unsigned monitors{};
        EnumDisplayMonitors(nullptr,nullptr,[](HMONITOR,HDC,LPRECT,LPARAM v)->BOOL {++*reinterpret_cast<unsigned*>(v); return TRUE;},reinterpret_cast<LPARAM>(&monitors));
        const bool admin=IsUserAnAdmin()!=FALSE;
        log_line(L"compat self-check: Windows build "+std::to_wstring(g_windows_build)
            +(windows_supported() ? L" supported" : L" NOT supported (22631/26100/26200/26300); taskbar glass stays native")
            +L"; monitors "+std::to_wstring(monitors)+(monitors==1 ? L"" : L" (multi-display: taskbar glass stays native)")
            +L"; admin "+(admin ? L"yes" : L"no")
            +(g_windows_build==26300 && !admin ? L" (26H2 may need admin for taskbar glass)" : L""));
    }
    g_taskbar_created=RegisterWindowMessageW(L"TaskbarCreated");
    WNDCLASSEXW wc{}; wc.cbSize=sizeof(wc); wc.lpfnWndProc=window_proc; wc.hInstance=instance; wc.lpszClassName=class_name;
    RegisterClassExW(&wc);
    g_window=CreateWindowExW(WS_EX_TOOLWINDOW,wc.lpszClassName,lg_text::app,WS_POPUP,0,0,0,0,nullptr,nullptr,instance,nullptr);
    if(!g_window) { log_line(L"no window"); return false; }
    ChangeWindowMessageFilterEx(g_window,WM_COPYDATA,MSGFLT_ALLOW,nullptr);
    std::thread(worker).detach();
    std::thread(watch).detach();
    return true;
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int) {
    int argc=0; wchar_t** argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    std::wstring command, window_theme; bool sign_in=false, window_mode=false;
    for(int i=1;i<argc;++i) {
        const std::wstring_view a=argv[i];
        if(a==L"--do") { for(int j=i+1;j<argc;++j) { if(!command.empty()) command+=L' '; command+=argv[j]; } break; }
        if(a==L"--sign-in") sign_in=true;
        if(a==L"--window-theme" && i+1<argc) window_theme=argv[++i];
        if(a==L"--window") window_mode=true;
    }
    LocalFree(argv);
    if(window_theme==L"dark" || window_theme==L"light") lg_window::g_theme_option=window_theme;
    if(window_mode) return lg_window::process_main(instance);
    // One panel per user session: a second start passes its command (or "open") to the first.
    const HANDLE single=CreateMutexW(nullptr,TRUE,L"Local\\LiquidGlassPanel");
    if(GetLastError()==ERROR_ALREADY_EXISTS) {
        if(sign_in && command.empty()) return 0; // started again at sign-in or by Resume: the running one stays as it is
        const HWND first=FindWindowW(L"LiquidGlassPanel",nullptr);
        if(!first) return 3;
        const std::wstring text=command.empty() ? std::wstring(L"open") : command;
        COPYDATASTRUCT data{0x4C47,DWORD(text.size()*sizeof(wchar_t)),const_cast<wchar_t*>(text.c_str())};
        DWORD_PTR result=0; SendMessageTimeoutW(first,WM_COPYDATA,0,LPARAM(&data),SMTO_ABORTIFHUNG,5000,&result);
        return 0;
    }
    if(!command.empty()) return 2; // --do with no panel running
    if(!common_start(instance,L"LiquidGlassPanel",sign_in ? L"panel start at sign-in" : L"panel start")) return 1;
    if(sign_in) g_sign_in_until=GetTickCount64()+180000;
    g_state=read_state(); show_icon(true); read_profiles();
    SetTimer(g_window,timer_poll,3000,nullptr); // every 3 s (2026-12-23): the icon's colour follows the keeper
    if(!g_pwsh_runs) SetTimer(g_window,timer_selfcheck,500,nullptr); // once the tray is up: the reinstall dialog
    if(!g_state.consent && !sign_in) { log_line(L"not set up: the window opens on its Set up page"); open_window(); } // D5
    MSG msg{};
    while(GetMessageW(&msg,nullptr,0,0)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    close_window();
    g_channel.reset();
    if(single) { ReleaseMutex(single); CloseHandle(single); }
    log_line(L"===== panel end");
    ExitProcess(0); // the worker and the watcher are blocked threads; nothing of theirs needs finishing
}
