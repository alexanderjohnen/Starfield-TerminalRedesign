// Terminal Background Bridge - SFSE companion for the Terminal Redesign.
//
// The terminal menu (GenesisTerminalMenu) has no world behind it. When the
// movie is created the UI is hidden for a moment, the screen is saved as a
// small DDS (livebg.cpp, same capture as the Skills Menu Bridge) and the
// UI comes back. The menu SWF asks TerminalBridgeBg() every frame:
//   ""        no picture (feature off, capture failed) - show the menu as is
//   "pending" the capture is running - keep the menu invisible
//   else      file name under Data\textures\interface, to be laid blurred
//             behind the terminal frame

#include "livebg.h"
#include <psapi.h>

namespace
{
    [[nodiscard]] std::filesystem::path GameDir()
    {
        wchar_t exe[MAX_PATH]{};
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        return std::filesystem::path(exe).parent_path();
    }

    [[nodiscard]] int IniInt(const wchar_t* section, const wchar_t* key, int def)
    {
        const auto ini = (GameDir() / L"Data\\SFSE\\Plugins\\TerminalBgBridge.ini").wstring();
        return static_cast<int>(GetPrivateProfileIntW(section, key, def, ini.c_str()));
    }

    [[nodiscard]] int IniLive(const wchar_t* key, int def) { return IniInt(L"Live", key, def); }

    [[nodiscard]] bool Readable(const void* p, std::size_t n) { return p && !IsBadReadPtr(p, n); }

    [[nodiscard]] bool Is(const RE::BSFixedString& n, std::string_view s)
    {
        const char* c = n.c_str();
        return c && s == c;
    }

    // the game's own window: foreground if it is ours, else the largest
    // visible top-level window of this process
    [[nodiscard]] HWND FindGameWindow()
    {
        const HWND fg = GetForegroundWindow();
        DWORD      pid = 0;
        if (fg) {
            GetWindowThreadProcessId(fg, &pid);
            if (pid == GetCurrentProcessId()) {
                return fg;
            }
        }
        struct Ctx
        {
            HWND best = nullptr;
            long area = 0;
        } ctx;
        EnumWindows(
            [](HWND h, LPARAM l) -> BOOL {
                auto*  c = reinterpret_cast<Ctx*>(l);
                DWORD  p = 0;
                GetWindowThreadProcessId(h, &p);
                if (p != GetCurrentProcessId() || !IsWindowVisible(h)) {
                    return TRUE;
                }
                RECT r{};
                GetClientRect(h, &r);
                const long a = (r.right - r.left) * (r.bottom - r.top);
                if (a > c->area) {
                    c->area = a;
                    c->best = h;
                }
                return TRUE;
            },
            reinterpret_cast<LPARAM>(&ctx));
        return ctx.best;
    }

    std::mutex       g_bgMutex;
    std::string      g_bgName;  // under Data\textures\interface
    std::atomic_bool g_bgBusy{ false };
    std::atomic_bool g_hudBack{ false };
    // a trader menu show (with data) is held for the world picture, the UI stays hidden until it opens
    std::atomic_bool g_barterSession{ false };
    // a container menu (a mod's, opened by a terminal option) runs in the terminal screen: the terminal is hidden meanwhile
    std::atomic_bool g_containerTerm{ false };
    // when a sub menu (inventory, skills ...) opened: the same quick key closes it only after iCloseBlockMs
    std::atomic<std::int64_t> g_subOpenMs{ -100000 };
    std::atomic<std::int64_t> g_barterSinceMs{ 0 };
    std::atomic_bool g_captureRequest{ false };  // hook/menu event -> Heartbeat: take the picture now
    std::atomic<std::int64_t> g_capDoneMs{ -100000 };  // steady ms when the last capture finished
    std::atomic<std::int64_t> g_hudBackSinceMs{ 0 };  // when the Heartbeat first saw g_hudBack
    std::atomic<std::int64_t> g_dataMenuClosedMs{ -100000 };
    std::atomic_bool          g_quickSession{ false };  // see QuickKeyTick
    std::atomic_bool          g_tabDownAtClose{ false };  // Tab was down when the last menu closed
    std::atomic_bool          g_mapOverFrame{ false };  // the map was opened over a scaled menu (database): cover off meanwhile
    std::atomic_bool          g_frameSession{ false };  // a vanilla menu sits in the terminal screen (scaled by us)
    std::atomic<int>          g_quickSub{ 0 };  // quick key: 0 none, else index into kQuickNames
    std::atomic<std::int64_t> g_quickShipAtMs{ -100000 };  // ship quick key: no cover on the data menu's switch

    // ---- live world: the game keeps rendering the 3D world behind the terminal ---------------------
    // MainSubmitFrame skips the world while a modal menu is up, unless Main+0x44B is set (the engine uses
    // that flag itself when a game starts and around loading screens). We set it for the duration of the
    // call only, so the engine's own checks (cell loaded, renderer ready) stay in force. The world terminals
    // and PowersMenu / AlmanacMenu are not modal: there the SWFs only have to leave the border open.
    // All of this is written once by InitLiveWorld(), before the hook is installed.
    std::atomic_bool         g_liveWorld{ true };
    std::string              g_liveToken = "live";  // what the SWFs get instead of a picture name
    std::vector<std::string> g_liveMenus;           // modal menus that may have the world behind them

    [[nodiscard]] bool MayShowWorldBehind(std::string_view a_menu)
    {
        return std::ranges::contains(g_liveMenus, a_menu) && (a_menu != "ContainerMenu" || g_containerTerm.load());
    }

    // the test MainSubmitFrame itself uses to skip the world (1.16.244)
    [[nodiscard]] bool HidesWorld(const RE::IMenu& a_menu)
    {
        const auto* bytes = reinterpret_cast<const std::uint8_t*>(&a_menu);
        const bool  drawn = bytes[0xCD] != 0;    // both names are ours, CommonLibSF has none
        const bool  visible = bytes[0xCE] != 0;
        const bool  modal = (a_menu.flags & (1u << 8)) != 0;
        return drawn && visible && modal;
    }

    // true if modal menus hide the world and all of them sit in the terminal
    [[nodiscard]] bool ShouldForceWorld()
    {
        const auto* ui = RE::UI::GetSingleton();
        if (!ui) {
            return false;
        }
        bool hidden = false;
        for (const auto& menu : ui->menuArray) {
            if (!menu || !HidesWorld(*menu)) {
                continue;
            }
            if (!MayShowWorldBehind(menu->menuName)) {
                return false;
            }
            hidden = true;
        }
        return hidden;
    }

    // One call of MainSubmitFrame (ID 99417). Built when installed, not at load: the IDs are only valid for 1.16.244.
    template <std::uint64_t Function, std::ptrdiff_t Offset>
    struct SubmitFrameHook
    {
        static void Modified(RE::Main* a_main)
        {
            if (!a_main || !g_liveWorld.load() || !ShouldForceWorld()) {
                Original()(a_main);
                return;
            }
            auto&      forceWorld = reinterpret_cast<std::uint8_t*>(a_main)[0x44B];  // 3 bytes behind isGameMenuPaused
            const auto previous = std::exchange(forceWorld, std::uint8_t{ 1 });
            Original()(a_main);
            forceWorld = previous;
        }

        static REL::THook<void(RE::Main*)>& Original()
        {
            static REL::THook<void(RE::Main*)> hook{ REL::EHookStep::None, REL::ID(Function), Offset, &Modified };
            return hook;
        }

        [[nodiscard]] static bool Install() { return Original().Init() && Original().Enable(); }
    };

    [[nodiscard]] bool InstallSubmitFrameHooks()
    {
        return SubmitFrameHook<97717, 0x37>::Install() &&   // the frame's own job
               SubmitFrameHook<99398, 0xC2>::Install() &&   // the main thread, if that job did not run
               SubmitFrameHook<99406, 0x42A>::Install() &&  // extra frames while Main::Update waits
               SubmitFrameHook<99406, 0xA11>::Install();
    }

    // What is around the terminal frame: "live" / "live:<1..100>" (darkened by that many percent), "pending" = a
    // picture is being taken, "" = nothing, else the picture's file name under textures/interface
    [[nodiscard]] std::string BgAnswer()
    {
        if (g_liveWorld.load()) {
            return g_liveToken;
        }
        if (g_bgBusy.load()) {
            return "pending";
        }
        std::lock_guard lock(g_bgMutex);
        return g_bgName;
    }

    // all UI hidden for the capture, like the console's ToggleMenus
    // (1.16.244, same addresses as the Skills Menu Bridge / Astral Grid
    // Bridge): UI at [base+0x5fd9b80], shown flag UI +0x53a,
    // +0x253f810(ui, show) for the menus, +0x2551240([base+0x61e2708], show)
    // for the 3D scenes
    bool g_hudHidByUs = false;

    void Hud(bool visible)
    {
        const auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
        auto**     uiSlot = reinterpret_cast<char**>(base + 0x5fd9b80);
        if (!Readable(uiSlot, 8)) {
            return;
        }
        auto* ui = *uiSlot;
        auto* scenes = *reinterpret_cast<void**>(base + 0x61e2708);
        if (!ui || !Readable(ui + 0x53a, 1)) {
            return;
        }
        const bool shown = *(ui + 0x53a) != 0;
        if (visible == shown || (visible && !g_hudHidByUs)) {
            return;  // never show what the player hid himself
        }
        using show_t = void (*)(void*, bool);
        reinterpret_cast<show_t>(base + 0x253f810)(ui, visible);
        if (scenes) {
            reinterpret_cast<show_t>(base + 0x2551240)(scenes, *(ui + 0x53a) != 0);
        }
        g_hudHidByUs = !visible;
    }

    // A picture is only ever shown in the menu session it was taken for: a world picture from
    // somewhere else breaks the illusion more than none. Every picture gets a name of its own
    // (the engine keeps loaded images by file name, a reused name could bring back an old
    // picture), it is deleted once the player is back in the game, and leftovers of an earlier
    // session are deleted at the start.
    void DeleteBgFile(const std::string& a_name)
    {
        std::error_code ec;
        std::filesystem::remove(GameDir() / "Data" / "textures" / "interface" / a_name, ec);
        REX::INFO("terminal bg {} deleted{}", a_name, ec ? " (failed: " + ec.message() + ")" : "");
    }

    void LoadNewestBg()  // start of the game: no picture yet, clear out old ones
    {
        std::error_code ec;
        const auto      dir = GameDir() / "Data" / "textures" / "interface";
        std::filesystem::create_directories(dir, ec);  // manual installs may not have it
        ec.clear();
        int             n = 0;
        for (const auto& e : std::filesystem::directory_iterator(dir, ec)) {
            const auto name = e.path().filename().string();
            if (name.rfind("TerminalBg", 0) == 0 && e.path().extension() == ".dds") {
                std::error_code rec;
                std::filesystem::remove(e.path(), rec);
                n += rec ? 0 : 1;
            }
        }
        REX::INFO("terminal bg: {} old picture(s) removed, none until the first key press", n);
    }

    // main thread: the terminal movie was just created
    void StartCapture()
    {
        if (g_liveWorld.load() || IniLive(L"bTerminalBg", 1) == 0 || g_bgBusy.exchange(true)) {
            return;
        }
        // the previous picture is gone right away: never show an old one (a failed capture shows
        // the plain frame colour instead)
        std::string old;
        {
            std::lock_guard lock(g_bgMutex);
            old.swap(g_bgName);
        }
        if (!old.empty()) {
            DeleteBgFile(old);
        }
        const HWND game = FindGameWindow();
        if (!game) {
            REX::WARN("terminal bg: no game window");
            g_bgBusy.store(false);
            return;
        }
        Hud(false);
        static int        counter = 0;
        const std::string name = std::format("TerminalBg_{:04}.dds", ++counter);
        const auto        path = GameDir() / "Data" / "textures" / "interface" / name;
        const int         delay = IniLive(L"iDelay", 40);
        const auto        shrink = static_cast<std::uint32_t>(IniLive(L"iShrink", 4));
        std::thread([path, name, game, delay, shrink] {
            const auto t0 = std::chrono::steady_clock::now();
            // a couple of frames for the hidden UI to reach the screen
            std::this_thread::sleep_for(std::chrono::milliseconds(delay));
            const std::string err = livebg::CaptureToDds(game, path, shrink);
            const auto        ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
            {
                std::lock_guard lock(g_bgMutex);
                if (err.empty()) {
                    g_bgName = name;
                }
            }
            REX::INFO("terminal bg {} ({} ms)", err.empty() ? name : "failed: " + err, ms);
            g_capDoneMs.store(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
            g_bgBusy.store(false);
            g_hudBack.store(true);
        }).detach();
    }

    // The data menu stops rendering the world as it opens, so a picture taken
    // when its movie is created is black. A key press that opens a menu from
    // plain gameplay (sPreKeys, virtual key codes) takes the picture first;
    // OnMovieCreated then reuses it instead of capturing again.
    std::atomic<std::int64_t> g_preAtMs{ -100000 };
    std::atomic<std::int64_t> g_menuClosedMs{ -100000 };

    // Carrier on top: the UI hides every menu below the topmost 0x100 menu, but not the
    // ones above it. The CursorMenu sits on top while the data menu and its sub menus are open, keeps
    // its movie for the whole session and has no 0x100. [Live] bCursorCover=1: a full screen
    // sprite at the bottom of the CursorMenu movie, shown for iCursorCoverMs after the data
    // menu opens and after the data menu's CloseShort (switch to a sub menu).
    [[nodiscard]] std::int64_t SteadyMs();

    std::atomic<RE::IMenu*>   g_cursorMenu{ nullptr };
    std::atomic<std::int64_t> g_coverUntilMs{ 0 };
    // switch to the status page: the cover's flat screen would hide the doll for the ~20 ms until the page is fitted
    // (video 15-25-03: 2 video frames without doll). The screen comes back after this moment unless the page was fitted.
    std::atomic<std::int64_t> g_deferScreenAtMs{ 0 };
    RE::Scaleform::GFx::Value g_coverSprite;
    bool                      g_coverMade = false;
    bool                      g_coverShown = false;

    // shows/hides the terminal cover in the cursor menu SWF right away (the trigger may come in the very
    // frame the screen would go black, waiting for the next task tick is one frame too late)
    // The cover is our own file Interface\terminalcover.swf (overrides nothing), loaded at runtime as a
    // child into two menus that stay drawn above the data menu: HUDMessagesMenu (open in the game
    // already, so it covers the very first frame when a menu opens from the game) and CursorMenu
    // (on top of every menu). Both copies get the same calls.
    struct CoverHost
    {
        RE::IMenu*                menu{ nullptr };
        RE::Scaleform::GFx::Value loader;
        std::string               prepared{ "?" };
        const char*               tag{ "" };
        bool                      staged{ false };
    };
    CoverHost g_coverHosts[2] = { { .tag = "HUDMessagesMenu" }, { .tag = "CursorMenu" } };

    void CoverAttach(RE::IMenu* a_menu, CoverHost& a_host, bool a_bottom)
    {
        if (!a_menu || !a_menu->uiMovie || !a_menu->uiMovie->asMovieRoot || !a_menu->menuObj.IsObject()) {
            return;
        }
        auto*                     root = a_menu->uiMovie->asMovieRoot.get();
        RE::Scaleform::GFx::Value loader, req;
        root->CreateObject(&loader, "flash.display.Loader");
        RE::Scaleform::GFx::Value url("terminalcover.swf");
        root->CreateObject(&req, "flash.net.URLRequest", &url, 1);
        if (!loader.IsObject() || !req.IsObject()) {
            REX::WARN("cover: could not make a loader in {}", a_host.tag);
            return;
        }
        // own class domain (measured 18.10.: does not stop class names resolving to the host's, hence
        // a shell whose class names the hosts do not have - kept as it costs nothing)
        RE::Scaleform::GFx::Value domain, ctx;
        root->CreateObject(&domain, "flash.system.ApplicationDomain");
        if (domain.IsObject()) {
            RE::Scaleform::GFx::Value ctxArgs[2] = { RE::Scaleform::GFx::Value(false), domain };
            root->CreateObject(&ctx, "flash.system.LoaderContext", ctxArgs, 2);
        }
        bool loading = false;
        if (ctx.IsObject()) {
            RE::Scaleform::GFx::Value loadArgs[2] = { req, ctx };
            loading = loader.Invoke("load", nullptr, loadArgs, 2);
        } else {
            REX::WARN("cover: no own class domain in {} (ApplicationDomain/LoaderContext not available)", a_host.tag);
            loading = loader.Invoke("load", nullptr, &req, 1);
        }
        bool       added = false;
        if (a_bottom) {  // cursor menu: below the pointer
            RE::Scaleform::GFx::Value args[2] = { loader, RE::Scaleform::GFx::Value(0.0) };
            added = a_menu->menuObj.Invoke("addChildAt", nullptr, args, 2);
        } else {
            added = a_menu->menuObj.Invoke("addChild", nullptr, &loader, 1);
        }
        a_host.menu = a_menu;
        a_host.loader = loader;
        a_host.prepared = "?";
        REX::INFO("cover: terminalcover.swf into {} (load {}, added {})", a_host.tag, loading, added);
    }

    // calls a function of the loaded cover (false while terminalcover.swf is still loading)
    bool CoverCall(CoverHost& a_host, const char* a_fn, const RE::Scaleform::GFx::Value& a_arg)
    {
        if (!a_host.menu || !a_host.loader.IsObject()) {
            return false;
        }
        // terminalcover.swf: its timeline holds exactly one object, our cover (class HailComponent)
        RE::Scaleform::GFx::Value content, cover, idx(0.0);
        if (!a_host.loader.GetMember("content", &content) || !content.IsObject() || !content.Invoke("getChildAt", &cover, &idx, 1) || !cover.IsObject()) {
            return false;
        }
        return cover.Invoke(a_fn, nullptr, &a_arg, 1);
    }

    // Vanilla menus the bridge puts into the terminal screen when they open from the data menu ([Live]
    // sFitMenus, menu names; default: database and status page - the status page name is a guess from the
    // event DataMenu_SelectedStatusMenu, check "menu open" in the log). The inventory is handled apart.
    [[nodiscard]] bool IsFitMenu(std::string_view a_name)
    {
        // the skills menu of the Skills Menu Redesign has its own terminal layer (SkillsMenuBridge.dll): not fitted from here
        static const bool skillsMod = GetModuleHandleW(L"SkillsMenuBridge.dll") != nullptr;
        if (skillsMod && a_name == "SkillsMenu") {
            return false;
        }
        const auto ini = (GameDir() / L"Data" / L"SFSE" / L"Plugins" / L"TerminalBgBridge.ini").wstring();
        wchar_t    buf[256]{};
        GetPrivateProfileStringW(L"Live", L"sFitMenus", L"AlmanacMenu,StatusMenu,SkillsMenu", buf, 256, ini.c_str());
        std::string list;
        for (const wchar_t* c = buf; *c; ++c) {
            list.push_back(static_cast<char>(*c));
        }
        std::size_t pos = 0;
        while (pos <= list.size()) {
            auto end = list.find(',', pos);
            if (end == std::string::npos) {
                end = list.size();
            }
            if (list.substr(pos, end - pos) == a_name) {
                return true;
            }
            pos = end + 1;
        }
        return false;
    }

    // the cover in this host has loaded the current picture
    [[nodiscard]] bool CoverHostReady(CoverHost& a_host)
    {
        if (!a_host.menu || !a_host.loader.IsObject() || g_bgBusy.load()) {
            return false;
        }
        {
            std::lock_guard lock(g_bgMutex);
            if (g_bgName.empty() || a_host.prepared != g_bgName) {
                return false;  // the cover has not been given the current picture yet
            }
        }
        RE::Scaleform::GFx::Value content, cover, idx(0.0), ready, none;
        return a_host.loader.GetMember("content", &content) && content.IsObject() && content.Invoke("getChildAt", &cover, &idx, 1) &&
               cover.IsObject() && cover.Invoke("TerminalCoverIsReady", &ready, &none, 0) && ready.IsBoolean() && ready.GetBoolean();
    }

    // Screen of the cover while a sub menu loads = that menu's own background with its vignette: centre,
    // middle, corner (hex), measured 19.10. from video 06-00-52 (radial median of the background,
    // corrected for the video encoding). [Colors] <menu name>=hex,hex,hex overrides. "" = none.
    [[nodiscard]] std::string MenuScreenColors(std::string_view a_menu)
    {
        static const std::pair<std::string_view, const char*> kDefaults[] = {
            { "BSMissionMenu", "17202F,111722,0D131A" }, { "InventoryMenu", "0E1C24,0D1B23,0A1418" }, { "BarterMenu", "0E1C24,0D1B23,0A1418" },
            { "SkillsMenu", "212D34,202A39,0C1219" }, { "PowersMenu", "112232,0B1520,060C0F" }
        };
        std::string c;
        for (const auto& [n, v] : kDefaults) {
            if (n == a_menu) {
                c = v;
            }
        }
        const auto   ini = (GameDir() / L"Data" / L"SFSE" / L"Plugins" / L"TerminalBgBridge.ini").wstring();
        std::wstring key(a_menu.begin(), a_menu.end());
        wchar_t      buf[64]{};
        GetPrivateProfileStringW(L"Colors", key.c_str(), L"", buf, 64, ini.c_str());
        if (buf[0]) {
            c.clear();
            for (const wchar_t* p = buf; *p; ++p) {
                c.push_back(static_cast<char>(*p));
            }
        }
        return c;
    }

    void CoverScreen(const std::string& a_colors)
    {
        RE::Scaleform::GFx::Value arg(a_colors.c_str());
        for (auto& h : g_coverHosts) {
            static_cast<void>(CoverCall(h, "TerminalCoverScreen", arg));
        }
    }

    void CoverFrame(bool a_on)
    {
        RE::Scaleform::GFx::Value arg(a_on);
        // HUDMessagesMenu draws the frame; the CursorMenu copy (its root follows the mouse and shook)
        // stays off while the frame stands
        static_cast<void>(CoverCall(g_coverHosts[0], "TerminalCoverFrame", arg));
        static_cast<void>(CoverCall(g_coverHosts[1], "TerminalCoverSuppress", arg));
        if (a_on) {
            RE::Scaleform::GFx::Value on(true);
            static_cast<void>(CoverCall(g_coverHosts[0], "TerminalCoverShow", on));
        }
    }

    void CoverFull(bool a_on)
    {
        RE::Scaleform::GFx::Value arg(a_on);
        for (auto& h : g_coverHosts) {
            static_cast<void>(CoverCall(h, "TerminalCoverFull", arg));
        }
    }

    void CoverApply(bool a_want)
    {
        if (a_want == g_coverShown) {
            return;
        }
        RE::Scaleform::GFx::Value arg(a_want);
        bool                      any = false;
        for (auto& h : g_coverHosts) {
            any = CoverCall(h, "TerminalCoverShow", arg) || any;
        }
        g_coverShown = a_want;
        if (!a_want) {
            g_quickSession.store(false);
            CoverScreen("");  // next time the plain screen colour again
        }
        REX::INFO("cover {}{}", a_want ? "on" : "off", any ? "" : " (no cover loaded yet)");
    }

    // the sub menu that ends the cover once it reports GridTermReady() (inventory, skills; a sub menu
    // of the Terminal-Redesign ends it with its "DM done" log line)
    std::atomic<RE::IMenu*> g_coverSub{ nullptr };
    // vanilla menu fitted into the terminal screen whose prompts/background are still to be done (main thread)
    std::atomic<RE::IMenu*> g_fitPending{ nullptr };
    double                  g_fitK = 0.77, g_fitSw = 1920, g_fitSh = 1080, g_fitShiftMenu = 25;
    void                    FitContentTick();
    std::atomic<std::int64_t> g_coverSinceMs{ 0 };
    std::atomic_bool          g_dmTransient{ false };  // data menu opened by F2/F4, no window layer yet

    // keeps the cover up for at least a_ms from now (a_ms < 0: [Live] iCursorCoverMs)
    void CoverRequest(int a_ms = -1)
    {
        const auto ini = (GameDir() / L"Data" / L"SFSE" / L"Plugins" / L"TerminalBgBridge.ini").wstring();
        if (IniLive(L"bCursorCover", 1) == 0) {
            return;
        }
        const auto ms = a_ms >= 0 ? a_ms : IniLive(L"iCursorCoverMs", 500);
        const auto now = SteadyMs();
        if (!g_coverShown) {
            g_coverSinceMs.store(now);
        }
        if (now + ms > g_coverUntilMs.load()) {
            g_coverUntilMs.store(now + ms);
        }
        CoverApply(true);
    }

    // the menu behind the cover has drawn its first full picture: take the cover away
    void CoverDone(const char* a_why)
    {
        if (g_coverShown) {
            REX::INFO("cursor cover done after {} ms ({})", SteadyMs() - g_coverSinceMs.load(), a_why);
            g_coverUntilMs.store(0);
            CoverApply(false);
        }
    }

    std::mutex                g_openMenusMutex;
    std::set<std::string>     g_openMenus;

    [[nodiscard]] std::int64_t SteadyMs()
    {
        return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }

    [[nodiscard]] bool BarterTerminalOn();
    [[nodiscard]] bool ContainerTerminalOn();
    void               SetGenesisVisible(bool a_visible);

    class MenuEventSink final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
    {
    public:
        RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent& e, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
        {
            const char* name = e.menuName.c_str();
            if (name && *name) {
                static const bool trace = IniLive(L"bTraceUI", 0) != 0;
                if (trace) {
                    PROCESS_MEMORY_COUNTERS_EX pmc{};
                    pmc.cb = sizeof(pmc);
                    if (e.opening && GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc))) {
                        // measuring (27.10.): crashes opening the inventory after a long session - does memory grow?
                        REX::INFO("menu open {} (private {} MB, working set {} MB)", name, pmc.PrivateUsage >> 20, pmc.WorkingSetSize >> 20);
                    } else {
                        REX::INFO("menu {} {}", e.opening ? "open" : "close", name);
                    }
                }
                if (!e.opening && std::string_view(name) == "HUDMessagesMenu") {
                    // its movie may go away (loading screen): drop our reference to the cover in it,
                    // a new movie gets a new cover (OnMovieCreated)
                    g_coverHosts[0].loader = RE::Scaleform::GFx::Value();
                    g_coverHosts[0].menu = nullptr;
                }
                {
                    const std::string_view n = name;
                    // a fit menu (database) sits in the terminal over the data menu and over the star map
                    // (from the map it was left full screen and only the cover showed the frame, 07.11. 19:08:47)
                    bool fitInTerminal = false;
                    if (IsFitMenu(n)) {
                        std::lock_guard lock(g_openMenusMutex);
                        fitInTerminal = g_openMenus.contains("DataMenu") || g_openMenus.contains("GalaxyStarMapMenu");
                    }
                    // container menu while a terminal is open (a mod's container from a terminal option): the screen of the
                    // terminal, the terminal itself is hidden until the container closes
                    const bool containerTerm = n == "ContainerMenu" && (e.opening ? ContainerTerminalOn() : g_containerTerm.load());
                    if (n == "ContainerMenu") {
                        if (e.opening && containerTerm) {
                            g_containerTerm.store(true);
                            SetGenesisVisible(false);
                            // the terminal stays on top for the keys even when hidden (test 21.11.: the first TAB closed the
                            // invisible terminal): close it now, so the container takes TAB / hold TAB itself
                            if (auto* queue = RE::UIMessageQueue::GetSingleton(); queue && IniLive(L"bContainerCloseTerminal", 1) != 0) {
                                queue->AddMessage(RE::BSFixedString("GenesisTerminalMenu"), RE::UI_MESSAGE_TYPE::kHide);
                            }
                            REX::INFO("container in the terminal screen: terminal hidden and closed");
                        } else if (!e.opening && g_containerTerm.exchange(false)) {
                            SetGenesisVisible(true);
                            REX::INFO("container closed: terminal shown again");
                        }
                    }
                    const bool sub = n == "InventoryMenu" || n == "SkillsMenu" || n == "PowersMenu" || n == "BSMissionMenu" || fitInTerminal ||
                                     (n == "BarterMenu" && BarterTerminalOn()) || containerTerm;
                    if (e.opening && n == "BarterMenu") {
                        g_barterSession.store(false);
                    }
                    if (e.opening && n == "DataMenu") {
                        g_coverSub.store(nullptr);
                        // only when one of our keys opened it (sPreKeys): the ship key (F3) or
                        // another way to a full screen menu also passes the data menu
                        if (g_quickSub.load() == 3) {
                            REX::INFO("quick ship: no cover at the data menu's start");
                        } else if (SteadyMs() - g_preAtMs.load() < 1000) {
                            CoverRequest();
                        }
                        if (g_hudBack.load() && IniLive(L"bPreCoverAtOpen", 1) != 0) {
                            g_hudBack.store(false);
                            g_hudBackSinceMs.store(0);
                            Hud(true);
                            REX::INFO("UI back at data menu open, under the cover");
                        }
                    } else if (e.opening && sub) {
                        // the sub menu exists now and draws in a few frames (ends the cover when ready)
                        g_subOpenMs.store(SteadyMs());
                        g_quickSession.store(false);
                        CoverRequest(400);
                    } else if (!e.opening && sub) {
                        g_coverSub.store(nullptr);
                        g_fitPending.store(nullptr);
                        if (g_frameSession.exchange(false)) {
                            CoverFrame(false);
                            CoverDone("scaled menu closed");
                        }
                        // back into the data menu that came with F2/F4: it builds its window layer
                        // only now and stays black until its picture is in ("DM done" ends the cover)
                        if (g_dmTransient.load()) {
                            CoverRequest(400);
                        }
                    } else if (!e.opening && n == "DataMenu") {
                        // back into the game (also F2 -> close: sub menu and data menu go together)
                        g_dmTransient.store(false);
                        CoverDone("data menu closed");
                        g_dataMenuClosedMs.store(SteadyMs());
                    }
                }
                std::lock_guard lock(g_openMenusMutex);
                if (e.opening) {
                    g_openMenus.emplace(name);
                } else {
                    g_openMenus.erase(std::string(name));
                    g_menuClosedMs.store(SteadyMs());
                    g_tabDownAtClose.store((GetAsyncKeyState(VK_TAB) & 0x8000) != 0);
                }
            }
            return RE::BSEventNotifyControl::kContinue;
        }
    };

    [[nodiscard]] bool OtherMenuOpen()
    {
        static const std::set<std::string_view> kGameplay{ "HUDMenu", "HUDMessagesMenu", "CursorMenu", "FaderMenu",
        // in the pilot seat (landed / flying) these stay open: the data menu is opened from the game all the same
        "TakeoffMenu", "SpaceshipHudMenu" };
        std::lock_guard lock(g_openMenusMutex);
        for (const auto& n : g_openMenus) {
            if (!kGameplay.contains(n)) {
                return true;
            }
        }
        return false;
    }

    // Addon menus ([Live] sAddonMenus, names separated by ";"): their window layer is not in the (vanilla) menu SWF but
    // in Interface	erminaladdon.swf, which the bridge loads into the menu's own movie when it is created. Until the addon
    // reports the layer is up (it removes the black cover the bridge put into the movie); the cover (CursorMenu)
    // hides the opening anyway. If the addon never gets there the root is shown again after [Live] iAddonTimeoutMs.
    [[nodiscard]] bool IsAddonMenu(const RE::BSFixedString& a_name)
    {
        const char* n = a_name.c_str();
        if (!n || !*n) {
            return false;
        }
        const auto ini = (GameDir() / L"Data" / L"SFSE" / L"Plugins" / L"TerminalBgBridge.ini").string();
        char       buf[512]{};
        GetPrivateProfileStringA("Live", "sAddonMenus", "", buf, sizeof(buf), ini.c_str());
        std::stringstream ss(buf);
        std::string       item;
        while (std::getline(ss, item, ';')) {
            while (!item.empty() && item.front() == ' ') {
                item.erase(item.begin());
            }
            while (!item.empty() && item.back() == ' ') {
                item.pop_back();
            }
            if (item == n) {
                return true;
            }
        }
        return false;
    }

    // only the menu NAME is kept: a raw IMenu* dangled when the menu closed before the entry was done (crash 18.11.,
    // AddonTick getChildByName on a freed menu). AddonTick fetches the menu fresh (ref-counted) every time.
    struct AddonPending
    {
        std::string  name;
        std::int64_t sinceMs{ 0 };
    };
    std::mutex                g_addonMutex;
    std::vector<AddonPending> g_addonPending;

    // terminals in the world (no data menu before them): until the window layer is up the menu is hidden with alpha 0 (the
    // live world stays visible, as the old patched SWFs did) instead of the black cover
    [[nodiscard]] bool IsWorldTerminal(const RE::BSFixedString& n)
    {
        return Is(n, "MissionBoard") || Is(n, "ResearchMenu") || Is(n, "GenesisTerminalMenu");
    }

    void AddonAttach(RE::IMenu* a_menu)
    {
        if (!a_menu || !a_menu->uiMovie || !a_menu->uiMovie->asMovieRoot || !a_menu->menuObj.IsObject()) {
            return;
        }
        auto*                     root = a_menu->uiMovie->asMovieRoot.get();
        RE::Scaleform::GFx::Value loader, req;
        root->CreateObject(&loader, "flash.display.Loader");
        RE::Scaleform::GFx::Value url("terminaladdon.swf");
        root->CreateObject(&req, "flash.net.URLRequest", &url, 1);
        if (!loader.IsObject() || !req.IsObject()) {
            REX::WARN("addon: could not make a loader in {}", a_menu->menuName.c_str());
            return;
        }
        // own class domain like the cover (the shell's class name must not meet the menu's classes)
        RE::Scaleform::GFx::Value domain, ctx;
        root->CreateObject(&domain, "flash.system.ApplicationDomain");
        if (domain.IsObject()) {
            RE::Scaleform::GFx::Value ctxArgs[2] = { RE::Scaleform::GFx::Value(false), domain };
            root->CreateObject(&ctx, "flash.system.LoaderContext", ctxArgs, 2);
        }
        // a black cover inside the movie until the addon has put the window layer in place (it removes it): the engine draws
        // its own background for some menus (BSMissionMenu: light grey) in the first frame, only something opaque in the movie
        // hides that (the carrier class used to add exactly this; alpha 0 on the root hid it too, video 17-43-37: one grey frame)
        // with the live world there is no such background, and black would flash over the world
        const bool world = IsWorldTerminal(a_menu->menuName) || g_liveWorld.load();
        if (world) {
            static_cast<void>(a_menu->menuObj.SetMember("alpha", RE::Scaleform::GFx::Value(0.0)));
        }
        {
            RE::Scaleform::GFx::Value black, g;
            root->CreateObject(&black, "flash.display.Sprite");
            if (black.IsObject() && black.GetMember("graphics", &g) && g.IsObject()) {
                // world terminal: the cover only marks "addon not there yet" (transparent), the root's alpha hides the menu
                RE::Scaleform::GFx::Value fillArgs[2] = { RE::Scaleform::GFx::Value(0.0), RE::Scaleform::GFx::Value(world ? 0.0 : 1.0) };
                RE::Scaleform::GFx::Value rectArgs[4] = { RE::Scaleform::GFx::Value(-3000.0), RE::Scaleform::GFx::Value(-3000.0),
                    RE::Scaleform::GFx::Value(8000.0), RE::Scaleform::GFx::Value(8000.0) };
                g.Invoke("beginFill", nullptr, fillArgs, 2);
                g.Invoke("drawRect", nullptr, rectArgs, 4);
                g.Invoke("endFill", nullptr, nullptr, 0);
                static_cast<void>(black.SetMember("name", RE::Scaleform::GFx::Value("TerminalAddonBlack")));
                static_cast<void>(black.SetMember("mouseEnabled", RE::Scaleform::GFx::Value(false)));
                a_menu->menuObj.Invoke("addChild", nullptr, &black, 1);
            }
        }
        bool loading = false;
        if (ctx.IsObject()) {
            RE::Scaleform::GFx::Value loadArgs[2] = { req, ctx };
            loading = loader.Invoke("load", nullptr, loadArgs, 2);
        } else {
            loading = loader.Invoke("load", nullptr, &req, 1);
        }
        const bool added = a_menu->menuObj.Invoke("addChild", nullptr, &loader, 1);
        {
            std::lock_guard lock(g_addonMutex);
            const std::string name = a_menu->menuName.c_str();
            std::erase_if(g_addonPending, [&](const AddonPending& p) { return p.name == name; });  // menu made anew
            g_addonPending.push_back({ name, SteadyMs() });
        }
        REX::INFO("addon: terminaladdon.swf into {} (load {}, added {})", a_menu->menuName.c_str(), loading, added);
    }

    // Movie-Created queue (09.12.): the SFSE callback runs on the IOManager thread while Main advances the same Scaleform
    // state - GFx::Value calls there (AddRef/Invoke/SetMember/Release) are the suspect of the AS3-GC crashes and the load hang
    // (notes 25.11./29.11./02.12.). The callback only stores the menu NAME; MovieTick (heartbeat, Main) does the work.
    struct MovieQueued
    {
        std::string  name;
        std::int64_t sinceMs;
    };
    std::mutex               g_movieMutex;
    std::vector<MovieQueued> g_movieQueue;
    void                     MovieTick();

    // heartbeat (behind the menu advance): a menu whose addon did not report in time is shown anyway
    void AddonTick()
    {
        std::lock_guard lock(g_addonMutex);
        if (g_addonPending.empty()) {
            return;
        }
        const auto now = SteadyMs();
        const auto timeout = IniLive(L"iAddonTimeoutMs", 600);
        auto* ui = RE::UI::GetSingleton();
        for (auto it = g_addonPending.begin(); it != g_addonPending.end();) {
            bool done = now - it->sinceMs > 3000;
            if (!done) {
                // fresh, ref-counted pointer: alive while we use it. Null = not registered yet (the first ms after the
                // movie was made) or already closed: give it 400 ms before the entry is dropped.
                const auto menu = ui ? ui->GetMenu(RE::BSFixedString(it->name.c_str())) : RE::Scaleform::Ptr<RE::IMenu>{};
                if (!menu) {
                    done = now - it->sinceMs > 400;
                } else if (menu->menuObj.IsObject()) {
                    RE::Scaleform::GFx::Value cover, nm("TerminalAddonBlack");
                    const bool                have = menu->menuObj.Invoke("getChildByName", &cover, &nm, 1) && cover.IsObject();
                    if (!have) {
                        REX::INFO("addon: {} shown after {} ms", it->name, now - it->sinceMs);
                        done = true;
                    } else if (now - it->sinceMs > timeout) {
                        menu->menuObj.Invoke("removeChild", nullptr, &cover, 1);
                        static_cast<void>(menu->menuObj.SetMember("alpha", RE::Scaleform::GFx::Value(1.0)));
                        REX::WARN("addon: {} did not report in {} ms - shown without it", it->name, timeout);
                        done = true;
                    }
                }
            }
            it = done ? g_addonPending.erase(it) : it + 1;
        }
    }

    [[nodiscard]] bool BarterMenuOpen()
    {
        std::lock_guard lock(g_openMenusMutex);
        return g_openMenus.contains("BarterMenu");
    }

    // [Live] bTerminalBarter: trader menu in the terminal screen (needs the world picture)
    [[nodiscard]] bool BarterTerminalOn()
    {
        // the trader menu runs in the terminal screen only with the Inventory Menu UI Overhaul (its SWF has the terminal
        // layer); the vanilla trader stays full screen and is not held, covered or waited for
        static const bool invMod = GetModuleHandleW(L"InventoryMenuUIOverhaul.dll") != nullptr;
        return invMod && IniLive(L"bTerminalBarter", 1) != 0 && IniLive(L"bTerminalBg", 1) != 0;
    }

    // [Live] bTerminalContainer: a container menu opened while a terminal is open runs in the terminal screen (IMUO draws it)
    [[nodiscard]] bool ContainerTerminalOn()
    {
        static const bool invMod = GetModuleHandleW(L"InventoryMenuUIOverhaul.dll") != nullptr;
        if (!invMod || IniLive(L"bTerminalContainer", 1) == 0 || IniLive(L"bTerminalBg", 1) == 0) {
            return false;
        }
        std::lock_guard lock(g_openMenusMutex);
        return g_openMenus.contains("GenesisTerminalMenu");
    }

    void SetGenesisVisible(bool a_visible)
    {
        auto* ui = RE::UI::GetSingleton();
        if (!ui) {
            return;
        }
        // fresh, ref-counted pointer (a raw IMenu* dangles when the terminal closes meanwhile)
        const auto menu = ui->GetMenu(RE::BSFixedString("GenesisTerminalMenu"));
        if (menu && menu->menuObj.IsObject()) {
            // alpha, not "visible": a hidden movie did not take the exit key any more (test 21.11. 12:53, stuck in the container)
            static_cast<void>(menu->menuObj.SetMember("alpha", RE::Scaleform::GFx::Value(a_visible ? 1.0 : 0.0)));
        }
    }

    [[nodiscard]] bool GameForeground()
    {
        DWORD pid = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        return pid == GetCurrentProcessId();
    }

    // a menu may wait until the world picture is taken (not needed with the live world)
    [[nodiscard]] bool CanHoldForPicture()
    {
        return !g_liveWorld.load() && IniLive(L"bDelayOpen", 1) != 0 && IniLive(L"bTerminalBg", 1) != 0 && GameForeground() && !g_bgBusy.load();
    }

    // ---- delayed menu open (18.10.) ----------------------------------------------------------------
    // The game asks for a menu with UIMessageQueue::AddMessage(name, kShow) (1.16.244: ID 130659,
    // +0x25556a0; it only appends to the queue under a lock, so a message can be added later from
    // another thread). A kShow for the data menu from the game is held back here: the world picture
    // is taken first and the message (with everything queued behind it, in order) goes on once the
    // cover in HUDMessagesMenu has the picture. Keys and input stay untouched - the game decides
    // tap/hold (Tab = data menu / map) itself. Replaces the raw input hook (key hold) of the same day.
    using AddMessage_t = std::int64_t (*)(void*, const RE::BSFixedString&, std::uint32_t);
    AddMessage_t g_origAddMessage = nullptr;  // trampoline: the original function

    struct PendingMessage
    {
        void*               queue;
        RE::BSFixedString   name;
        std::uint32_t       type;
    };
    std::mutex                  g_msgMutex;
    std::vector<PendingMessage> g_pending;
    std::atomic<std::int64_t>   g_pendingSinceMs{ 0 };
    thread_local bool           t_flushing = false;

    [[nodiscard]] bool LoggedMenu(std::string_view n)
    {
        return n == "DataMenu" || n == "InventoryMenu" || n == "SkillsMenu" || n == "PowersMenu" || n == "BSMissionMenu" ||
               n == "SpaceshipEditorMenu" || n == "GalaxyStarMapMenu" || n == "ContainerMenu" || n == "BarterMenu";
    }

    // a terminal sub menu (not the status page) was asked for just now: its show message can come before the data menu's
    // CloseShortAnimFast label (powers) or after it (missions, inventory, skills)
    std::atomic<std::int64_t> g_subShowAtMs{ -100000 };

    // MissionBoard closes at once (vanilla CloseMenu in a private callback, no close animation): its hide is held here,
    // the addon fades the terminal out (TerminalBridgeFade) and gives it back; at the latest after iFadeCloseMaxMs
    std::optional<PendingMessage> g_fadeHide;
    std::atomic_bool              g_fadeAsk{ false };    // the SWF has not taken the request yet
    std::atomic_bool              g_fadeDone{ false };   // the SWF finished its fade
    std::atomic<std::int64_t>     g_fadeSinceMs{ 0 };

    // Tab held to exit a menu and still held after it closed: the same press would open the map
    // (14:14:15 log, 23 ms after the close). A new press needs a release first.
    [[nodiscard]] bool MapHoldBlocked()
    {
        return g_tabDownAtClose.load() && !OtherMenuOpen() && SteadyMs() - g_menuClosedMs.load() < IniLive(L"iHoldExitBlockMs", 1500) &&
               (GetAsyncKeyState(VK_TAB) & 0x8000) != 0;
    }

    std::int64_t HookedAddMessage(void* a_queue, const RE::BSFixedString& a_name, std::uint32_t a_type)
    {
        if (t_flushing) {
            return g_origAddMessage(a_queue, a_name, a_type);
        }
        const char*            c = a_name.c_str();
        const std::string_view n = c ? c : "";
        const char*            what = a_type == 0 ? "show" : (a_type == 2 ? "hide" : "update");
        {
            std::lock_guard lock(g_msgMutex);
            if (!g_pending.empty()) {  // keep the order behind a held message
                g_pending.push_back({ a_queue, a_name, a_type });
                REX::INFO("ui message {} {}: queued behind the held data menu", n, what);
                return 0;
            }
        }
        if (a_type == 0 && n == "GalaxyStarMapMenu" && MapHoldBlocked()) {
            REX::INFO("ui message GalaxyStarMapMenu show dropped: Tab held since a menu closed");
            return 0;
        }
        if (a_type == 0 && n == "GalaxyStarMapMenu" && !OtherMenuOpen() && IniLive(L"bMapPicture", 1) != 0) {
            // the map opened from the game: its missions menu sits in the terminal, but with the map open no picture of
            // the world can be taken any more (navy behind the terminal, 07.11.) - take it before the map, it stays while
            // the map is open (BgCleanupTick waits for all menus to close)
            if (CanHoldForPicture()) {
                std::lock_guard lock(g_msgMutex);
                g_pending.push_back({ a_queue, a_name, a_type });
                g_pendingSinceMs.store(SteadyMs());
                g_captureRequest.store(true);
                REX::INFO("ui message GalaxyStarMapMenu show held until the world picture is there");
                return 0;
            }
        }
        if (a_type == 0 && n == "DataMenu" && !OtherMenuOpen()) {
            // closing a menu with a key: the menu is gone at once (instant close) and the release of the
            // key reached the game as a new tap - the data menu opened again (15:52:54 log, 44-112 ms)
            if (SteadyMs() - g_dataMenuClosedMs.load() < IniLive(L"iReopenBlockMs", 300)) {
                REX::INFO("ui message DataMenu show dropped: {} ms after it closed", SteadyMs() - g_dataMenuClosedMs.load());
                return 0;
            }
            if (CanHoldForPicture()) {
                std::lock_guard lock(g_msgMutex);
                g_pending.push_back({ a_queue, a_name, a_type });
                g_pendingSinceMs.store(SteadyMs());
                g_captureRequest.store(true);
                REX::INFO("ui message DataMenu show held until the world picture is there");
                return 0;
            }
        }
        if (a_type == 0 && n == "DataSlateMenu" && !OtherMenuOpen()) {
            // a data slate read in the world: the same held open as the data menu's, so the slate gets its own
            // picture of the world (from the inventory it lies over the inventory's picture, no hold there)
            if (CanHoldForPicture()) {
                std::lock_guard lock(g_msgMutex);
                g_pending.push_back({ a_queue, a_name, a_type });
                g_pendingSinceMs.store(SteadyMs());
                g_captureRequest.store(true);
                REX::INFO("ui message DataSlateMenu show held until the world picture is there");
                return 0;
            }
        }
        if (a_type == 2 && n == "MissionBoard" && IniLive(L"bFadeClose", 1) != 0) {
            std::lock_guard lock(g_msgMutex);
            if (!g_fadeHide) {
                g_fadeHide = PendingMessage{ a_queue, a_name, a_type };
                g_fadeSinceMs.store(SteadyMs());
                g_fadeDone.store(false);
                g_fadeAsk.store(true);
                REX::INFO("ui message MissionBoard hide held for the fade");
            }
            return 0;
        }
        if ((LoggedMenu(n) || n == "DataSlateMenu") && a_type != 1) {
            REX::INFO("ui message {} {}", n, what);
        }
        if (a_type == 0) {
            if (const auto col = MenuScreenColors(n); !col.empty()) {
                CoverScreen(col);
            }
            // the switch from the data menu (click) opened the cover to its frame only for ~80 ms (the status page keeps its
            // doll in the open screen); the target is known now: any other terminal sub menu gets the flat screen at once, the
            // engine's black first frame of the new menu otherwise shows through the open screen (video 17-55-15: 1-8 black frames)
            if (g_deferScreenAtMs.load() != 0 && g_coverShown && !IsFitMenu(n) &&
                (n == "InventoryMenu" || n == "SkillsMenu" || n == "BSMissionMenu" || n == "PowersMenu")) {
                g_deferScreenAtMs.store(0);
                CoverFrame(false);
                REX::INFO("cover: flat screen at once for {} (target known)", n);
            }
            if (!IsFitMenu(n) && (n == "InventoryMenu" || n == "SkillsMenu" || n == "BSMissionMenu" || n == "PowersMenu")) {
                g_subShowAtMs.store(SteadyMs());
            }
        }
        return g_origAddMessage(a_queue, a_name, a_type);
    }


    // ---- trader menu (BarterMenu) open ------------------------------------------------------------------------------
    // The trader menu is not opened through AddMessage(name, type) (no "show" in the log, only the "hide"): the game calls
    // the function at +0xa41050 (queue, name*, ?, data*), which builds a kShow message with a 4 byte value (the vendor
    // handle) and adds it. A dialogue stays open below, the engine then draws the menu on black, so a picture of the
    // world has to be taken BEFORE the menu shows: this show is held back like the data menu's (UI hidden, picture,
    // message goes on). Read 24.10. with capstone: callers +0x1f21df7 and +0x1fca8f9 pass the BarterMenu name.
    using AddShowData_t = std::int64_t (*)(void*, const RE::BSFixedString*, std::uint64_t, const std::uint32_t*);
    AddShowData_t g_origAddShowData = nullptr;

    struct HeldShow
    {
        void*             queue;
        RE::BSFixedString name;
        std::uint64_t     r8;
        std::uint32_t     data;
    };
    std::optional<HeldShow>   g_heldShow;
    std::atomic<std::int64_t> g_heldShowSinceMs{ 0 };
    thread_local bool         t_flushShow = false;

    std::int64_t HookedAddShowData(void* a_queue, const RE::BSFixedString* a_name, std::uint64_t a_r8, const std::uint32_t* a_data)
    {
        // the map held open with Tab has no AddMessage show (log 07.11. 01:21:26, 01:21:48): measured here whether it comes this way
        if (!t_flushShow && a_name) {
            const char*            c = a_name->c_str();
            const std::string_view n = c ? c : "";
            if (n != "BarterMenu") {
                REX::INFO("ui message {} show with data", n);
            }
            if (n == "GalaxyStarMapMenu" && MapHoldBlocked()) {
                REX::INFO("ui message GalaxyStarMapMenu show with data dropped: Tab held since a menu closed");
                return 0;
            }
        }
        if (!t_flushShow && a_name && a_data) {
            const char*            c = a_name->c_str();
            const std::string_view n = c ? c : "";
            if (n == "BarterMenu") {
                REX::INFO("ui message BarterMenu show (data {})", *a_data);
                if (BarterTerminalOn() && CanHoldForPicture() && !BarterMenuOpen()) {
                    if (const auto col = MenuScreenColors(n); !col.empty()) {
                        CoverScreen(col);
                    }
                    {
                        std::lock_guard lock(g_msgMutex);
                        g_heldShow = HeldShow{ a_queue, *a_name, a_r8, *a_data };
                    }
                    g_heldShowSinceMs.store(SteadyMs());
                    g_barterSinceMs.store(SteadyMs());
                    g_barterSession.store(true);
                    g_captureRequest.store(true);
                    REX::INFO("ui message BarterMenu show held until the world picture is there");
                    return 0;
                }
            }
        }
        return g_origAddShowData(a_queue, a_name, a_r8, a_data);
    }

    [[nodiscard]] bool InstallShowDataHook()
    {
        static constexpr std::uint8_t kPrologue[16] = { 0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x20, 0x44, 0x89, 0x44, 0x24, 0x18, 0x56 };
        const auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
        const auto target = base + 0xa41050;
        if (!Readable(reinterpret_cast<void*>(target), 16) || std::memcmp(reinterpret_cast<void*>(target), kPrologue, 16) != 0) {
            REX::WARN("ui message hook: unexpected bytes at the show-with-data function {:#x}, no trader hold", target);
            return false;
        }
        auto* tramp = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        if (!tramp) {
            return false;
        }
        auto absJump = [](std::uint8_t* a_at, std::uintptr_t a_to) {
            a_at[0] = 0xFF;
            a_at[1] = 0x25;
            std::memset(a_at + 2, 0, 4);
            std::memcpy(a_at + 6, &a_to, 8);
        };
        std::memcpy(tramp, kPrologue, 16);
        absJump(tramp + 16, target + 16);
        g_origAddShowData = reinterpret_cast<AddShowData_t>(tramp);
        std::uint8_t patch[16];
        absJump(patch, reinterpret_cast<std::uintptr_t>(&HookedAddShowData));
        patch[14] = 0x90;
        patch[15] = 0x90;
        REL::WriteSafe(target, patch, sizeof(patch));
        REX::INFO("trader menu hook installed at +{:#x}", target - base);
        return true;
    }

    // 14-byte absolute jump over the first 16 bytes (4 whole instructions, none RIP-relative, read
    // 18.10. with capstone): mov [rsp+10],rbx / mov [rsp+20],rbp / mov [rsp+18],r8d / push rsi
    [[nodiscard]] bool InstallAddMessageHook()
    {
        static constexpr std::uint8_t kPrologue[16] = { 0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c, 0x24, 0x20, 0x44, 0x89, 0x44, 0x24, 0x18, 0x56 };
        const auto target = RE::ID::UIMessageQueue::AddMessage.address();
        if (!Readable(reinterpret_cast<void*>(target), 16) || std::memcmp(reinterpret_cast<void*>(target), kPrologue, 16) != 0) {
            REX::WARN("ui message hook: unexpected bytes at AddMessage {:#x}, no hook", target);
            return false;
        }
        auto* tramp = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        if (!tramp) {
            return false;
        }
        auto absJump = [](std::uint8_t* a_at, std::uintptr_t a_to) {
            a_at[0] = 0xFF;
            a_at[1] = 0x25;
            std::memset(a_at + 2, 0, 4);
            std::memcpy(a_at + 6, &a_to, 8);
        };
        std::memcpy(tramp, kPrologue, 16);
        absJump(tramp + 16, target + 16);
        g_origAddMessage = reinterpret_cast<AddMessage_t>(tramp);
        std::uint8_t patch[16];
        absJump(patch, reinterpret_cast<std::uintptr_t>(&HookedAddMessage));
        patch[14] = 0x90;
        patch[15] = 0x90;
        REL::WriteSafe(target, patch, sizeof(patch));
        const auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
        REX::INFO("ui message hook installed at +{:#x}", target - base);
        return true;
    }

    // Own quick keys ([Keys], virtual key codes; the game's Quick-* bindings are unbound). The game's own
    // quick keys open the data menu directly and hidden (no queue message, log 16:25): black/navy
    // frames and no picture in time. Here the key only asks for the data menu like Tab (held until
    // the picture is there); the data menu SWF then picks the sub menu itself (TerminalBridgeQuick, the
    // same event as a click) and closes straight into the game when the sub menu closes.
    // Only reads the key state.
    std::atomic<std::int64_t> g_quickAtMs{ -100000 };
    constexpr const char*     kQuickNames[] = { "", "Missions", "Inventory", "Ship", "Skills", "Powers" };
    constexpr const wchar_t*  kQuickKeys[] = { L"", L"iMissions", L"iInventory", L"iShip", L"iSkills", L"iPowers" };
    constexpr int             kQuickDefaults[] = { 0, 112, 113, 114, 115, 130 };
    constexpr const char*     kQuickMenus[] = { "", "BSMissionMenu", "InventoryMenu", "SpaceshipEditorMenu", "SkillsMenu", "PowersMenu" };
    // the data menu of a quick key is only a way through: the cover stays up from its start until the
    // sub menu is there (video 05-52-55: the data menu showed while it switched): g_quickSession

    void QuickKeyTick()
    {
        static int          keys[6]{};
        static bool         down[6]{};
        static std::int64_t readAt = -100000;
        if (SteadyMs() - readAt > 2000) {
            readAt = SteadyMs();
            for (int i = 1; i < 6; ++i) {
                keys[i] = IniInt(L"Keys", kQuickKeys[i], kQuickDefaults[i]);
            }
        }
        int pressed = 0;
        // Missions key with a hold: the game keeps its own Quick-Missions binding on [Keys] iMissionsNative (hold = pick
        // the active mission). A short press is ours (world picture first, decided on release); once the key has been
        // down for iMissionsHoldMs the native key is pressed for the game and released with ours.
        static std::int64_t missionsDownAt = 0;
        static bool         missionsPending = false;
        static bool         missionsNativeDown = false;
        const int           holdMs = IniInt(L"Keys", L"iMissionsHoldMs", 0);
        const int           nativeKey = IniInt(L"Keys", L"iMissionsNative", 0);
        auto                sendNative = [&](bool a_down) {
            INPUT in{};
            in.type = INPUT_KEYBOARD;
            in.ki.wVk = static_cast<WORD>(nativeKey);
            in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(static_cast<UINT>(nativeKey), MAPVK_VK_TO_VSC));
            in.ki.dwFlags = KEYEVENTF_SCANCODE | (a_down ? 0 : KEYEVENTF_KEYUP);
            SendInput(1, &in, sizeof(in));
        };
        for (int i = 1; i < 6; ++i) {
            const bool d = keys[i] > 0 && keys[i] < 256 && (GetAsyncKeyState(keys[i]) & 0x8000) != 0;
            if (i == 1 && holdMs > 0 && nativeKey > 0 && nativeKey < 256) {
                bool missionsOpen = false;
                {
                    std::lock_guard lock(g_openMenusMutex);
                    missionsOpen = g_openMenus.contains(kQuickMenus[1]);
                }
                if (d && !down[i]) {
                    if (missionsOpen) {
                        pressed = i;  // closes the menu right away
                    } else {
                        missionsDownAt = SteadyMs();
                        missionsPending = true;
                    }
                } else if (d && missionsPending && SteadyMs() - missionsDownAt >= holdMs) {
                    missionsPending = false;
                    missionsNativeDown = true;
                    sendNative(true);
                    REX::INFO("quick key {}: held {} ms, native key {} pressed", keys[i], holdMs, nativeKey);
                } else if (!d && down[i]) {
                    if (missionsNativeDown) {
                        missionsNativeDown = false;
                        sendNative(false);
                        REX::INFO("quick key {}: released, native key {} released", keys[i], nativeKey);
                    } else if (missionsPending) {
                        missionsPending = false;
                        pressed = i;  // short press: ours
                    }
                }
                down[i] = d;
                continue;
            }
            if (d && !down[i]) {
                pressed = i;
            }
            down[i] = d;
        }
        auto* queue = RE::UIMessageQueue::GetSingleton();
        if (pressed == 0 || !queue || !GameForeground()) {
            return;
        }
        // the same key again in its menu: straight back into the game (like the game's quick keys)
        bool subOpen = false;
        {
            std::lock_guard lock(g_openMenusMutex);
            subOpen = g_openMenus.contains(kQuickMenus[pressed]);
        }
        if (subOpen && SteadyMs() - g_subOpenMs.load() < IniLive(L"iCloseBlockMs", 500)) {
            // a double press: closing the data menu while it was still playing its opening left it at the label
            // CloseShortAnimFast, every later quick key then opened it as an empty pass-through (log 25.10. 09:55:54)
            REX::INFO("quick key {}: ignored, {} opened {} ms ago", keys[pressed], kQuickMenus[pressed], SteadyMs() - g_subOpenMs.load());
            return;
        }
        if (subOpen) {
            REX::INFO("quick key {}: closing {} and the data menu", keys[pressed], kQuickMenus[pressed]);
            queue->AddMessage(RE::BSFixedString(kQuickMenus[pressed]), RE::UI_MESSAGE_TYPE::kHide);
            if (pressed != 3) {
                queue->AddMessage(RE::BSFixedString("DataMenu"), RE::UI_MESSAGE_TYPE::kHide);
            }
            return;
        }
        if (OtherMenuOpen() || g_bgBusy.load()) {
            return;
        }
        if (pressed == 3) {
            // ship: full screen menu, no terminal, no picture - ask for it directly like the game does for
            // the star map (no data menu, no cover)
            REX::INFO("quick key {}: ship menu directly", keys[pressed]);
            queue->AddMessage(RE::BSFixedString("SpaceshipEditorMenu"), RE::UI_MESSAGE_TYPE::kShow);
            return;
        }
        g_quickSub.store(pressed);
        g_quickAtMs.store(SteadyMs());
        REX::INFO("quick key {}: data menu, then {}", keys[pressed], kQuickNames[pressed]);
        queue->AddMessage(RE::BSFixedString("DataMenu"), RE::UI_MESSAGE_TYPE::kShow);
    }

    // heartbeat (behind the menu advance): take the picture for a held message, let the messages go once the cover has it
    void FadeTick()
    {
        std::optional<PendingMessage> go;
        {
            std::lock_guard lock(g_msgMutex);
            if (!g_fadeHide) {
                return;
            }
            const auto ms = SteadyMs() - g_fadeSinceMs.load();
            const bool done = g_fadeDone.load();
            if (!done && ms < IniLive(L"iFadeCloseMaxMs", 600)) {
                return;
            }
            go = g_fadeHide;
            g_fadeHide.reset();
            g_fadeAsk.store(false);
            REX::INFO("MissionBoard hide given back after {} ms ({})", ms, done ? "faded" : "time-out");
        }
        t_flushing = true;
        g_origAddMessage(go->queue, go->name, go->type);
        t_flushing = false;
    }

    void PendingTick()
    {
        QuickKeyTick();
        FadeTick();
        if (g_captureRequest.exchange(false) && !g_bgBusy.load()) {
            g_preAtMs.store(SteadyMs());
            StartCapture();
        }
        {
            std::optional<HeldShow> go;
            // no menu open below the trader (the dialogue was closed first, e.g. Akila): when the menu opens the engine stops
            // drawing the world and the cover, which was not up yet (UI hidden, CursorMenu just reopened), came 240 ms
            // later - black in between (video 25.10. 09-26-52). With a dialogue below (New Atlantis) the world stays.
            const bool barterNoMenu = !OtherMenuOpen();
            static std::int64_t barterLeadAt = 0;
            {
                std::lock_guard lock(g_msgMutex);
                if (g_heldShow) {
                    const auto now = SteadyMs();
                    const auto since = g_heldShowSinceMs.load();
                    const auto done = g_capDoneMs.load();
                    const bool busy = g_bgBusy.load();
                    const bool ready = CoverHostReady(g_coverHosts[0]) ||
                                       (!busy && done >= since && now - done >= IniLive(L"iDelayFallbackMs", 150)) ||
                                       (!busy && done < since && now - since >= 300) || now - since >= IniLive(L"iDelayMaxMs", 600);
                    if (ready && barterNoMenu) {
                        if (barterLeadAt == 0) {
                            barterLeadAt = now;
                            // [Live] bBarterFullCover=1 (default): picture over the WHOLE screen first. 0 = off (tested 18.11.: the navy full
                            // screen before the frame stays, it comes from the trader menu SWF, not from this cover)
                            if (IniLive(L"bBarterFullCover", 1) != 0) {
                                CoverFull(true);
                            }
                            CoverRequest(IniLive(L"iBarterLeadMs", 100) + IniLive(L"iBarterCoverMs", 400));
                            if (g_hudBack.exchange(false)) {
                                g_hudBackSinceMs.store(0);
                                Hud(true);
                            }
                            REX::INFO("trader menu: UI back and picture over the screen first, menu in {} ms", IniLive(L"iBarterLeadMs", 100));
                        }
                        if (now - barterLeadAt < IniLive(L"iBarterLeadMs", 100)) {
                            return;
                        }
                    }
                    if (ready) {
                        barterLeadAt = 0;
                        go = g_heldShow;
                        g_heldShow.reset();
                    }
                }
            }
            if (go) {
                t_flushShow = true;
                g_origAddShowData(go->queue, &go->name, go->r8, &go->data);
                t_flushShow = false;
                REX::INFO("trader menu show given back after {} ms", SteadyMs() - g_heldShowSinceMs.load());
            }
        }
        std::vector<PendingMessage> out;
        {
            std::lock_guard lock(g_msgMutex);
            if (g_pending.empty()) {
                return;
            }
            const auto now = SteadyMs();
            const auto since = g_pendingSinceMs.load();
            const auto done = g_capDoneMs.load();
            const bool busy = g_bgBusy.load();
            const bool ready = CoverHostReady(g_coverHosts[0]) ||
                               (!busy && done >= since && now - done >= IniLive(L"iDelayFallbackMs", 150)) ||
                               (!busy && done < since && now - since >= 300) ||  // no picture was taken
                               now - since >= IniLive(L"iDelayMaxMs", 600);
            if (!ready) {
                return;
            }
            // a data slate: the picture goes up first and the menu follows a few frames later - the engine draws one
            // black frame when the menu opens and the cover set in the same moment came one frame too late (video 23-30-02)
            static std::int64_t leadAt = 0;
            bool                slate = false;
            for (const auto& m : g_pending) {
                slate = slate || (m.type == 0 && m.name.c_str() && std::string_view(m.name.c_str()) == "DataSlateMenu");
            }
            if (slate) {
                if (leadAt == 0) {
                    leadAt = now;
                    CoverFull(true);
                    CoverRequest(static_cast<int>(IniLive(L"iSlateLeadMs", 100) + IniLive(L"iSlateCoverMs", 350)));
                    // the UI (and with it the cover in HUDMessagesMenu/CursorMenu) is still hidden from the picture-taking until a
                    // menu opens - the cover stayed invisible and the black frame of the opening menu showed (video 23-33-56)
                    if (g_hudBack.exchange(false)) {
                        g_hudBackSinceMs.store(0);
                        Hud(true);
                    }
                    REX::INFO("data slate: UI back and picture over the screen first, menu in {} ms", IniLive(L"iSlateLeadMs", 100));
                }
                if (now - leadAt < IniLive(L"iSlateLeadMs", 100)) {
                    return;
                }
                leadAt = 0;
            }
            out.swap(g_pending);
        }
        t_flushing = true;
        for (auto& m : out) {
            if (m.type == 0 && m.name.c_str() && std::string_view(m.name.c_str()) == "DataSlateMenu") {
                // the menu opens a few frames later and the engine draws one black frame first (video 23-23-07,
                // HUDMessagesMenu is gone by then): the picture over the whole screen from the CursorMenu copy, the
                // slate's own picture (same file) is up under it by the time this ends
                CoverRequest(IniLive(L"iSlateCoverMs", 350));
            }
            g_origAddMessage(m.queue, m.name, m.type);
        }
        t_flushing = false;
        REX::INFO("ui messages given back after {} ms ({})", SteadyMs() - g_pendingSinceMs.load(), out.size());
    }

    // heartbeat behind the menu advance (InstallPostAdvanceHeartbeat), every frame: bring the UI back after the capture, take the
    // picture on the open key
    class Heartbeat final : public SFSE::ITaskDelegate
    {
    public:
        void Destroy() override {}  // static, never freed
        void Run() override
        {
            // the picture is taken: show the UI again only once the menu is open (it covers the
            // HUD, so switching back is invisible) - showing it right away let the HUD blink up
            // between the picture and the menu. A key that opened no menu: after 300 ms.
            // the picture is taken: the UI comes back together with the cover when the data menu opens
            // (menu-open event) - it covers the HUD there. No menu after 500 ms: back anyway.
            if (g_hudBack.load()) {
                if (g_hudBackSinceMs.load() == 0) {
                    g_hudBackSinceMs.store(SteadyMs());
                }
                // trader menu held for its picture: the dialogue UI stays hidden until the menu is open
                const bool barterWait = g_barterSession.load() && SteadyMs() - g_barterSinceMs.load() < 2500;
                if (barterWait ? BarterMenuOpen() : (OtherMenuOpen() || SteadyMs() - g_hudBackSinceMs.load() > 500)) {
                    g_hudBack.store(false);
                    g_hudBackSinceMs.store(0);
                    Hud(true);
                }
            }
            MovieTick();
            PendingTick();
            BgCleanupTick();
            FitContentTick();
            CursorCoverTick();
            AddonTick();
        }

        // back in the game (no menu but HUD/cursor/fader for 1.5 s): the picture was only for that
        // menu session - delete it, the next key press takes a new one
        static void BgCleanupTick()
        {
            // (not right after a key press either: its menu opens only a moment after the picture)
            if (g_bgBusy.load() || OtherMenuOpen() || SteadyMs() - g_menuClosedMs.load() < 1500 || SteadyMs() - g_preAtMs.load() < 1500) {
                return;
            }
            std::string old;
            {
                std::lock_guard lock(g_bgMutex);
                old.swap(g_bgName);
            }
            if (!old.empty()) {
                DeleteBgFile(old);
            }
        }

        static void CursorCoverTick()
        {
            if (const auto t = g_deferScreenAtMs.load(); t != 0 && SteadyMs() >= t) {
                g_deferScreenAtMs.store(0);
                if (g_coverShown && !g_frameSession.load()) {
                    CoverFrame(false);  // not the status page: the flat screen as before
                }
            }
            // terminalcover.swf (in HUDMessagesMenu and CursorMenu) draws the terminal: world picture
            // border, frame and an empty screen; give each copy the current picture to preload
            const auto name = BgAnswer();
            if (name != "pending") {  // "" resets the cover to the plain frame colour
                for (auto& h : g_coverHosts) {
                    if (h.prepared != name) {
                        RE::Scaleform::GFx::Value arg(name.c_str());
                        if (CoverCall(h, "TerminalCoverPrepare", arg)) {
                            REX::INFO("cover picture '{}' in {}", name, h.tag);
                            h.prepared = name;
                            if (&h == &g_coverHosts[1] && !h.staged) {
                                // the CursorMenu's root follows the mouse and is moved by the input, not in step with
                                // the cover's own placement: with the mouse moving the whole terminal image jumped
                                // back and forth (video 19-56-25, 25.7 s). The layer goes to the stage instead.
                                RE::Scaleform::GFx::Value on(true);
                                h.staged = CoverCall(h, "TerminalCoverStage", on);
                                REX::INFO("cover layer of {} moved to the stage: {}", h.tag, h.staged);
                            }
                        }
                    }
                }
            }
            if (!g_coverShown) {
                return;
            }
            // inventory / skills: their SWF says when its own first picture is up (black cover gone)
            if (auto* sub = g_coverSub.load(); sub && sub->uiMovie && sub->menuObj.IsObject()) {
                RE::Scaleform::GFx::Value ready;
                if (sub->menuObj.Invoke("GridTermReady", &ready) && ready.IsBoolean() && ready.GetBoolean()) {
                    CoverDone(sub->menuName.c_str());
                    return;
                }
            }
            // a picture still being taken keeps the cover (at most 1 s)
            const auto since = SteadyMs() - g_coverSinceMs.load();
            if (!g_frameSession.load() && SteadyMs() >= g_coverUntilMs.load() && (!g_bgBusy.load() || since > 1000)) {
                REX::INFO("cursor cover timeout after {} ms", since);
                CoverApply(false);
            }
        }

    };

    using Params = RE::Scaleform::GFx::FunctionHandler::Params;

    void ReturnString(const Params& p, const std::string& s)
    {
        if (p.ret && p.movie && p.movie->asMovieRoot) {
            p.movie->asMovieRoot->CreateString(p.ret, s.c_str());
        }
    }

    // TerminalBridgeBg() -> String: see BgAnswer
    class BgHandler final : public RE::Scaleform::GFx::FunctionHandler
    {
    public:
        void Call(const Params& p) override
        {
            ReturnString(p, BgAnswer());
        }
    };

    [[nodiscard]] bool IsDbList(const std::string& header);

    // TerminalBridgeQuick() -> String: sub menu asked for by a quick key ("Inventory", ...), "" = none.
    // Taken once.
    class QuickHandler final : public RE::Scaleform::GFx::FunctionHandler
    {
    public:
        void Call(const Params& p) override
        {
            const int  i = g_quickSub.exchange(0);
            const bool ok = i > 0 && i < 6 && SteadyMs() - g_quickAtMs.load() < 3000;
            if (ok && i == 3) {
                // full screen menu: the world picture alone until the ship is drawn (~1.7 s after the
                // menu opens, video 12-48-03: black until then); the plain cover time-out ends it
                g_quickShipAtMs.store(SteadyMs());
                g_quickSession.store(true);
                CoverFull(true);
                CoverRequest(IniLive(L"iShipCoverMs", 1900));
            } else if (ok) {
                g_quickSession.store(true);
                CoverScreen(MenuScreenColors(kQuickMenus[i]));
                CoverRequest(1500);
            }
            ReturnString(p, ok ? kQuickNames[i] : "");
        }
    };

    // TerminalBridgeTest() -> String: "1" if the kiosk test mode (F8) is enabled in the ini
    // TerminalBridgeTest(header) -> String: "1" if [Database] Headers= lists this kiosk list
    // (a second member name did not attach to the menu object, so the query shares this one)
    class TestHandler final : public RE::Scaleform::GFx::FunctionHandler
    {
    public:
        void Call(const Params& p) override
        {
            if (p.argCount >= 1 && p.args[0].IsString()) {
                const bool yes = IsDbList(p.args[0].GetString());
                ReturnString(p, yes ? "1" : "0");
                return;
            }
            ReturnString(p, IniInt(L"Kiosk", L"bTestMode", 1) != 0 ? "1" : "0");
        }
    };

    // TerminalBridgeFade() -> String: "1" once when a close is held for the fade (MissionBoard)
    // TerminalBridgeFade("done"): the fade is over, the held close goes on
    class FadeHandler final : public RE::Scaleform::GFx::FunctionHandler
    {
    public:
        void Call(const Params& p) override
        {
            if (p.argCount >= 1 && p.args[0].IsString()) {
                g_fadeDone.store(true);
                ReturnString(p, "");
                return;
            }
            ReturnString(p, g_fadeAsk.exchange(false) ? "1" : "");
        }
    };

    // TerminalBridgeLog(String): the SWF writes a line into the plugin log (diagnostics)
    class LogHandler final : public RE::Scaleform::GFx::FunctionHandler
    {
    public:
        void Call(const Params& p) override
        {
            if (p.argCount >= 1 && p.args[0].IsString()) {
                REX::INFO("SWF: {}", p.args[0].GetString());
                // earliest moment of a switch to a sub menu (when the data menu plays it); the engine
                // hide in DataMenuUnk0E covers the ways without it
                // CloseShortAnimFast: the data menu's content is faded (CloseShort plays first, keep it
                // visible); the switch to the sub menu comes right after
                const std::string_view line = p.args[0].GetString();
                if (line.find("label=CloseShortAnimFast") != std::string_view::npos) {
                    if (SteadyMs() - g_quickShipAtMs.load() < 2000) {
                        REX::INFO("quick ship: no cover for the switch");
                    } else {
                        CoverRequest(400);
                        // not for a quick key: its target is known (never the status page) and the open screen showed
                        // the data menu's content for ~80 ms (video 25.10. 08-27-15, frame with moon and ship)
                        if (g_coverShown && !g_quickSession.load() && SteadyMs() - g_subShowAtMs.load() > 150) {
                            CoverFrame(true);  // frame only, the screen stays open (doll) until the target is known
                            g_deferScreenAtMs.store(SteadyMs() + 80);
                        }
                    }
                } else if (line.find("transient data menu (quick entry)") != std::string_view::npos) {
                    g_dmTransient.store(true);
                } else if (line.find("DM done") != std::string_view::npos) {
                    // data menu, powers or missions: window layer and picture are up
                    g_dmTransient.store(false);
                    if (g_quickSession.load()) {
                        REX::INFO("quick: cover stays until the sub menu is up");
                    } else if (!g_coverSub.load()) {
                        CoverDone("terminal menu done");
                    }
                }
            }
        }
    };

    // [Database] Headers=A;B in the ini: kiosk lists (by their header text) that open in the
    // database view (list + detail, search, compare). TerminalBridgeDbView(header) -> "1"/"0"
    [[nodiscard]] std::string Trim(std::string s)
    {
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) {
            s.erase(s.begin());
        }
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {
            s.pop_back();
        }
        return s;
    }

    [[nodiscard]] std::string Lower(std::string s)
    {
        std::ranges::transform(s, s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    }

    [[nodiscard]] bool IsDbList(const std::string& header)
    {
        const auto ini = (GameDir() / L"Data" / L"SFSE" / L"Plugins" / L"TerminalBgBridge.ini").string();
        char       buf[2048]{};
        GetPrivateProfileStringA("Database", "Headers", "", buf, sizeof(buf), ini.c_str());
        const std::string want = Lower(Trim(header));
        if (want.empty()) {
            return false;
        }
        std::stringstream ss(buf);
        std::string       item;
        while (std::getline(ss, item, ';')) {
            if (Lower(Trim(item)) == want) {
                return true;
            }
        }
        return false;
    }

    // Test 18.10.: which menus are drawn is set in IMenu virtual 0x0E (1.16.244 +0x2551d70, the same
    // function for every menu). The UI calls it on each menu with the name of the topmost menu that has
    // flag 0x100 and whether the menu is that one or above it; menus below it get +0xCD = 0 (not drawn).
    // The hook puts the cursor menu cover up when the data menu is about to be hidden under a sub menu.
    using Unk0E_t = bool (*)(RE::IMenu*, RE::BSFixedString*, bool);
    Unk0E_t                  g_unk0EOrig = nullptr;

    bool DataMenuUnk0E(RE::IMenu* self, RE::BSFixedString* top, bool isTop)
    {
        // the data menu is about to be hidden under a sub menu: from here on the screen would go black
        // until the sub menu draws - put the cursor menu cover up (every way into the data menu)
        // (only for the sub menus shown in the terminal - not the full screen ship menu etc.)
        if (!isTop && top && top->c_str() && *(reinterpret_cast<std::uint8_t*>(self) + 0xcd) != 0) {
            const std::string_view t = top->c_str();
            if (t == "InventoryMenu" || t == "SkillsMenu" || t == "PowersMenu" || t == "BSMissionMenu") {
                CoverRequest(400);
            }
        }
        return g_unk0EOrig(self, top, isTop);
    }

    void InstallDataMenuBelow()
    {
        if (IniLive(L"bCursorCover", 1) == 0) {
            return;
        }
        const auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
        const auto slot = base + 0x4c8f360;  // DataMenu vtable + 0x70
        auto*      cur = reinterpret_cast<std::uintptr_t*>(slot);
        if (!Readable(cur, 8) || *cur != base + 0x2551d70) {
            REX::WARN("data menu below: unexpected vtable slot, no hook");
            return;
        }
        g_unk0EOrig = reinterpret_cast<Unk0E_t>(base + 0x2551d70);
        const auto hook = reinterpret_cast<std::uintptr_t>(&DataMenuUnk0E);
        REL::WriteSafe(slot, &hook, sizeof(hook));
        REX::INFO("data menu hook installed");
    }

    void LogFlags(RE::IMenu* menu)
    {
        if (!menu || !menu->menuName.c_str()) {
            return;
        }
        REX::INFO("flags {} f={:#010x} c4={:#x} c8={:#x} cc={:#x} d0={:#x} d4={:#x} upd={}", menu->menuName.c_str(), menu->flags,
            menu->unk0C4, menu->unk0C8, menu->unk0CC, menu->unk0D0, menu->unk0D4, menu->flagsUpdated);
        const bool dm = Is(menu->menuName, "DataMenu");
        if (dm) {
            const auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
            REX::INFO("DataMenu object vtable rva {:#x} cd={}", *reinterpret_cast<std::uintptr_t*>(menu) - base,
                *(reinterpret_cast<std::uint8_t*>(menu) + 0xcd));
        }
        const bool inv = Is(menu->menuName, "InventoryMenu");
        if (dm || inv) {
            // The engine paints its own full-screen background for the inventory (blue)
            // until the movie draws; bit 24 (set on the data menu) makes it black. Only
            // with the Inventory Menu UI Overhaul, whose layout covers the screen.
            static const bool invMod = GetModuleHandleW(L"InventoryMenuUIOverhaul.dll") != nullptr;
            if (inv && invMod) {
                menu->SetFlags(0x1000000u);
                REX::INFO("flags {} changed: +0x1000000 -> {:#010x}", menu->menuName.c_str(), menu->flags);
            }
        }
    }

    // menus whose window layer sits in the child ButtonBar_mc (sealed menu classes that
    // FFDec cannot rewrite): the bridge functions are attached there, and the world
    // picture comes from the key press before the menu (the world is gone afterwards)
    [[nodiscard]] bool IsChildHooked(const RE::BSFixedString& n)
    {
        return Is(n, "DataMenu") || Is(n, "BSMissionMenu") || Is(n, "PowersMenu");
    }

    // Database / status page: the menu's own background and vignette are hidden and replaced by ours, drawn
    // into the menu (under its content) over exactly the terminal screen - like the other terminal menus.
    // Colours middle, edge, corner (measured 23.10. on the status page's empty background);
    // [Colors] FitScreen=hex,hex,hex overrides.
    void FitScreenBackground(RE::IMenu* menu, double a_shiftMenuPx)
    {
        if (!menu->uiMovie || !menu->uiMovie->asMovieRoot) {
            return;
        }
        auto*                     root = menu->uiMovie->asMovieRoot.get();
        auto&                     o = menu->menuObj;
        RE::Scaleform::GFx::Value v;
        // the vanilla background: database FullBG_mc + Gradient_mc, status page the unnamed child 0
        for (const char* n : { "FullBG_mc", "Gradient_mc" }) {
            RE::Scaleform::GFx::Value mc;
            if (o.GetMember(n, &mc) && mc.IsObject()) {
                static_cast<void>(mc.SetMember("visible", RE::Scaleform::GFx::Value(false)));
            }
        }
        if (Is(menu->menuName, "StatusMenu") || Is(menu->menuName, "SkillsMenu")) {
            return;  // the status page keeps its own background and vignette (the engine's doll is behind it); the skills too
        }
        std::uint32_t col[3] = { 0x0A171E, 0x081319, 0x060F14 };
        {
            const auto ini = (GameDir() / L"Data" / L"SFSE" / L"Plugins" / L"TerminalBgBridge.ini").wstring();
            wchar_t    buf[64]{};
            GetPrivateProfileStringW(L"Colors", L"FitScreen", L"", buf, 64, ini.c_str());
            unsigned a = 0, b = 0, c = 0;
            if (swscanf_s(buf, L"%x,%x,%x", &a, &b, &c) == 3) {
                col[0] = a;
                col[1] = b;
                col[2] = c;
            }
        }
        RE::Scaleform::GFx::Value spr, g, m, cols, alphas, ratios;
        root->CreateObject(&spr, "flash.display.Sprite");
        root->CreateObject(&m, "flash.geom.Matrix");
        root->CreateArray(&cols);
        root->CreateArray(&alphas);
        root->CreateArray(&ratios);
        if (!spr.IsObject() || !m.IsObject() || !spr.GetMember("graphics", &g) || !g.IsObject()) {
            REX::WARN("fit background: could not make a sprite in {}", menu->menuName.c_str());
            return;
        }
        static constexpr double kRatios[3] = { 0, 108, 255 };
        for (int i = 0; i < 3; ++i) {
            cols.PushBack(RE::Scaleform::GFx::Value(static_cast<double>(col[i])));
            alphas.PushBack(RE::Scaleform::GFx::Value(1.0));
            ratios.PushBack(RE::Scaleform::GFx::Value(kRatios[i]));
        }
        // the terminal screen in the menu's own coordinates: 1920 x 1080 from -shift (the root was moved by it)
        constexpr double W = 1920.0, H = 1080.0;
        const double     x0 = -a_shiftMenuPx;
        RE::Scaleform::GFx::Value ma[5] = { RE::Scaleform::GFx::Value(W * 1.42), RE::Scaleform::GFx::Value(H * 1.42), RE::Scaleform::GFx::Value(0.0),
            RE::Scaleform::GFx::Value(x0 + W / 2 - W * 0.71), RE::Scaleform::GFx::Value(H / 2 - H * 0.71) };
        static_cast<void>(m.Invoke("createGradientBox", nullptr, ma, 5));
        RE::Scaleform::GFx::Value fa[5] = { RE::Scaleform::GFx::Value("radial"), cols, alphas, ratios, m };
        static_cast<void>(g.Invoke("beginGradientFill", nullptr, fa, 5));
        RE::Scaleform::GFx::Value ra[4] = { RE::Scaleform::GFx::Value(x0), RE::Scaleform::GFx::Value(0.0), RE::Scaleform::GFx::Value(W), RE::Scaleform::GFx::Value(H) };
        static_cast<void>(g.Invoke("drawRect", nullptr, ra, 4));
        static_cast<void>(g.Invoke("endFill", nullptr, nullptr, 0));
        static_cast<void>(spr.SetMember("mouseEnabled", RE::Scaleform::GFx::Value(false)));
        RE::Scaleform::GFx::Value ca[2] = { spr, RE::Scaleform::GFx::Value(0.0) };
        static_cast<void>(o.Invoke("addChildAt", nullptr, ca, 2));
        REX::INFO("fit background drawn in {} (shift {:.0f}, colours {:06X},{:06X},{:06X})", menu->menuName.c_str(), a_shiftMenuPx, col[0], col[1], col[2]);
    }

    // The vanilla inventory (without our Inventory Menu UI Overhaul) opened from the terminal data menu:
    // scaled and moved into the terminal screen by the bridge, the cover shows only frame and picture border
    // (test 19.10.). Terminal screen in the 1920 x 1080 layout: x 220, y 110, 1480 x 832.
    // Prompts like in the other terminal menus: bottom right of the screen (their button bar ends 53 px
    // before the screen's right edge, text row 890 px from the top in the 1920 x 1080 layout). The menu's own
    // bar sits in the middle; moved by its bounds (menu coordinates), only the position is changed.
    void MovePromptsBottomRight(RE::IMenu* menu, double a_k, double a_sw, double a_sh, double a_shiftMenuPx)
    {
        auto&                     o = menu->menuObj;
        RE::Scaleform::GFx::Value bar, rect, v;
        static constexpr const char* kNames[] = { "ButtonBar_mc", "ButtonBarContainer_mc", "ButtonBarMC", "AlmanacButtonBar_mc" };
        bool found = false;
        for (const char* n : kNames) {
            if (o.GetMember(n, &bar) && bar.IsObject()) {
                found = true;
                break;
            }
        }
        if (!found) {
            REX::INFO("prompts: no button bar found in {}", menu->menuName.c_str());
            return;
        }
        // the database's bar is centre-justified and re-centres when its buttons change (page, selection): set it
        // right-justified, then its right edge stays where it is put
        // (the bar redraws only in the next frame, so its bounds right now are the old ones: the right edge of a
        // right-justified bar is its own origin, that is what is placed)
        RE::Scaleform::GFx::Value inner, dummy, measure = bar;
        double                    innerX = 0;
        bool                      almanac = false;
        if (bar.GetMember("ButtonBar_mc", &inner) && inner.IsObject() && Is(menu->menuName, "AlmanacMenu")) {
            almanac = true;
            measure = inner;
            if (inner.GetMember("x", &v) && v.IsNumber()) innerX = v.GetNumber();
            // CLOSE is the last entry like BACK in the other terminal menus: take the first button (the back
            // button, added first) out and put it in again at the end
            RE::Scaleform::GFx::Value mgr, btn, nm;
            const RE::Scaleform::GFx::Value zero(0.0);
            if (inner.GetMember("MyButtonManager", &mgr) && mgr.IsObject() && mgr.Invoke("GetButtonByIndex", &btn, &zero, 1) && btn.IsObject() &&
                btn.GetMember("name", &nm) && nm.IsString() && std::string_view(nm.GetString()) == "BackButton") {
                static_cast<void>(mgr.Invoke("RemoveButton", &dummy, &btn, 1));
                static_cast<void>(mgr.Invoke("AddButton", &dummy, &btn, 1));
            } else {
                REX::INFO("prompts of {}: back button not found, order unchanged", menu->menuName.c_str());
            }
            RE::Scaleform::GFx::Value args[2]{ RE::Scaleform::GFx::Value(1.0), RE::Scaleform::GFx::Value(15.0) };
            static_cast<void>(inner.Invoke("Initialize", &dummy, args, 2));
            static_cast<void>(inner.Invoke("RefreshButtons", &dummy, nullptr, 0));
            REX::INFO("prompts of {} set right-justified", menu->menuName.c_str());
        }
        if (!measure.Invoke("getBounds", &rect, &o, 1) || !rect.IsObject()) {
            REX::INFO("prompts: no bounds of the button bar");
            return;
        }
        double bx = 0, by = 0, bw = 0, bh = 0, x0 = 0, y0 = 0;
        if (rect.GetMember("x", &v) && v.IsNumber()) bx = v.GetNumber();
        if (rect.GetMember("y", &v) && v.IsNumber()) by = v.GetNumber();
        if (rect.GetMember("width", &v) && v.IsNumber()) bw = v.GetNumber();
        if (rect.GetMember("height", &v) && v.IsNumber()) bh = v.GetNumber();
        if (bar.GetMember("x", &v) && v.IsNumber()) x0 = v.GetNumber();
        if (bar.GetMember("y", &v) && v.IsNumber()) y0 = v.GetNumber();
        if (bw < 1 || bh < 1) {
            return;
        }
        // target in the menu's own coordinates (root scaled by a_k, moved to 220/110 of the layout)
        // (the root was moved right by iFitShiftX menu pixels: the bar must not move with it)
        const double tx = ((1700.0 - 53.0 - 220.0) / a_k) / 1920.0 * a_sw - a_shiftMenuPx;
        const double ty = ((890.0 - 110.0) / a_k) / 1080.0 * a_sh;
        const double dx = almanac ? tx - innerX - x0 : tx - (bx + bw);
        const double dy = ty - (by + bh / 2.0);
        static_cast<void>(bar.SetMember("x", RE::Scaleform::GFx::Value(almanac ? tx - innerX : x0 + dx)));
        static_cast<void>(bar.SetMember("y", RE::Scaleform::GFx::Value(y0 + dy)));
        REX::INFO("prompts of {} moved by {:.0f}/{:.0f} (bounds {:.0f},{:.0f} {:.0f}x{:.0f})", menu->menuName.c_str(), dx, dy, bx, by, bw, bh);
    }

    void FitContentTick()
    {
        auto* menu = g_fitPending.exchange(nullptr);
        if (!menu || !menu->uiMovie || !menu->menuObj.IsObject()) {
            return;
        }
        MovePromptsBottomRight(menu, g_fitK, g_fitSw, g_fitSh, g_fitShiftMenu);
        FitScreenBackground(menu, g_fitShiftMenu);
    }

    void FitIntoTerminal(RE::IMenu* menu, bool a_prompts = false)
    {
        auto& o = menu->menuObj;
        if (!o.IsObject()) {
            return;
        }
        double sw = 1920.0, sh = 1080.0;
        RE::Scaleform::GFx::Value stage, v;
        if (o.GetMember("stage", &stage) && stage.IsObject()) {
            if (stage.GetMember("stageWidth", &v) && v.IsNumber() && v.GetNumber() > 100) {
                sw = v.GetNumber();
            }
            if (stage.GetMember("stageHeight", &v) && v.IsNumber() && v.GetNumber() > 100) {
                sh = v.GetNumber();
            }
        }
        const double k = 1480.0 / 1920.0;
        static_cast<void>(o.SetMember("scaleX", RE::Scaleform::GFx::Value(k)));
        static_cast<void>(o.SetMember("scaleY", RE::Scaleform::GFx::Value(k)));
        // database / status page: left margin (tab bar) 50, right margin 101 px of 1920 in the vanilla layout
        // (measured on the full screen picture 19.10.): move right by half the difference so both are equal
        // ([Live] iFitShiftX, menu pixels, 0 = off)
        const double shift = a_prompts && Is(menu->menuName, "AlmanacMenu") ? IniLive(L"iFitShiftX", 25) * k : 0.0;
        static_cast<void>(o.SetMember("x", RE::Scaleform::GFx::Value(220.0 / 1920.0 * sw + shift)));
        static_cast<void>(o.SetMember("y", RE::Scaleform::GFx::Value(110.0 / 1080.0 * sh)));
        if (g_liveWorld.load() && Is(menu->menuName, "SkillsMenu") && menu->uiMovie && menu->uiMovie->asMovieRoot) {
            // its 3324 px wide backdrop would reach past the frame onto the live world
            RE::Scaleform::GFx::Value       rect;
            const RE::Scaleform::GFx::Value size[4] = { RE::Scaleform::GFx::Value(0.0), RE::Scaleform::GFx::Value(0.0), RE::Scaleform::GFx::Value(sw), RE::Scaleform::GFx::Value(sh) };
            menu->uiMovie->asMovieRoot->CreateObject(&rect, "flash.geom.Rectangle", size, 4);
            static_cast<void>(o.SetMember("scrollRect", rect));
        }
        if (a_prompts) {
            // prompts + background are done in the heartbeat behind the menu advance (FitContentTick): this runs on the
            // loader thread, and touching the movie there while its script machine runs crashed the game
            // (23.10., Starfield.exe+0x33890C4 on the main thread, right after this line)
            g_fitK = k;
            g_fitSw = sw;
            g_fitSh = sh;
            g_fitShiftMenu = shift / k;
            g_fitPending.store(menu);
        }
        g_frameSession.store(true);
        CoverFrame(true);
        REX::INFO("vanilla {} fitted into the terminal (stage {}x{}, scale {:.3f})", menu->menuName.c_str(), sw, sh, k);
    }

    void ProcessMovie(RE::IMenu* menu)
    {
        LogFlags(menu);
        // Vanilla menus that sit in the terminal screen: the inventory (only without our own Inventory Menu UI
        // Overhaul, which has a terminal layer itself) and the database (AlmanacMenu)
        const bool fitInv = menu && Is(menu->menuName, "InventoryMenu") && GetModuleHandleW(L"InventoryMenuUIOverhaul.dll") == nullptr;
        const bool fitDb = menu && menu->menuName.c_str() && IsFitMenu(menu->menuName.c_str());
        // only with "Terminals + menus" (DataMenu in sAddonMenus): with "Terminals only" the data menu family stays vanilla (or
        // another inventory mod such as StarUI) - the frame stayed on the data menu after the fitted inventory closed (23.11.)
        if ((fitInv || fitDb) && IniLive(L"bVanillaInTerminal", 1) != 0 && IsAddonMenu(RE::BSFixedString("DataMenu"))) {
            bool dataOpen = false;
            {
                std::lock_guard lock(g_openMenusMutex);
                // the database also comes from the star map: in the terminal there too
                dataOpen = g_openMenus.contains("DataMenu") || (fitDb && g_openMenus.contains("GalaxyStarMapMenu"));
            }
            if (dataOpen) {
                FitIntoTerminal(menu, fitDb);
            }
        }
        if (menu && Is(menu->menuName, "DataMenu") && g_quickSub.load() == 3 && menu->menuObj.IsObject()) {
            static_cast<void>(menu->menuObj.SetMember("visible", RE::Scaleform::GFx::Value(false)));
            // the engine draws the 3D previews whatever the movie's visibility (video 11-53-12: planet and
            // the weapon box on navy for ~0.5 s): holders off, scene backgrounds transparent
            static constexpr std::pair<const char*, const char*> kScenes[] = { { "PlayerPaperDoll_mc", "PlayerTextureHolder_mc" },
                { "InventoryWeaponPreview_mc", "InventoryTextureHolder_mc" }, { "PlanetPreview_mc", "PlanetTextureHolder_mc" },
                { "ShipPreview_mc", nullptr } };
            for (const auto& [holder, tex] : kScenes) {
                RE::Scaleform::GFx::Value h, t, zero(0.0);
                if (menu->menuObj.GetMember(holder, &h) && h.IsObject()) {
                    static_cast<void>(h.SetMember("visible", RE::Scaleform::GFx::Value(false)));
                    if (tex && h.GetMember(tex, &t) && t.IsObject()) {
                        // the engine reads bVisible from the texture holder itself (BSAnimating3DSceneRect:
                        // this.visible), the parent's visibility does not count (test 12:27)
                        static_cast<void>(t.SetMember("visible", RE::Scaleform::GFx::Value(false)));
                        static_cast<void>(t.Invoke("SetBackgroundColor", nullptr, &zero, 1));
                    }
                }
            }
            REX::INFO("quick ship: data menu and its 3D previews hidden from its first frame");
        }
        if (menu && Is(menu->menuName, "CursorMenu")) {
            g_cursorMenu.store(menu);
            CoverAttach(menu, g_coverHosts[1], true);
        }
        if (menu && Is(menu->menuName, "HUDMessagesMenu")) {
            CoverAttach(menu, g_coverHosts[0], false);
        }
        if (menu && (Is(menu->menuName, "InventoryMenu") || (Is(menu->menuName, "SkillsMenu") && !IsFitMenu("SkillsMenu")) ||
                     (Is(menu->menuName, "BarterMenu") && BarterTerminalOn()) ||
                     (Is(menu->menuName, "ContainerMenu") && g_containerTerm.load()))) {
            g_coverSub.store(menu);
        }
        if (!menu || !(Is(menu->menuName, "GenesisTerminalMenu") || Is(menu->menuName, "MissionBoard") || Is(menu->menuName, "ResearchMenu") || IsChildHooked(menu->menuName))) {
            return;
        }
        if (!menu->uiMovie || !menu->uiMovie->asMovieRoot || !menu->menuObj.IsObject()) {
            return;
        }
        // start first: the SWF finds "pending" from its very first frame; a picture
        // the open key already took a moment ago is reused (data menu: the world
        // is already gone when the movie is created)
        // The data menu is never captured here: once its movie exists the world
        // is gone, only the key press before it can take a picture.
        if (SteadyMs() - g_preAtMs.load() > 1500 && !IsChildHooked(menu->menuName)) {
            StartCapture();
        }
        auto*                    root = menu->uiMovie->asMovieRoot.get();
        // DataMenu is a sealed class (FFDec cannot rewrite it): the window layer
        // sits in its child ButtonBar_mc (DataButtonBar, dynamic), attach there
        RE::Scaleform::GFx::Value host = menu->menuObj;
        // addon menus too: their vanilla class is sealed, ButtonBar_mc (dynamic) carries the functions for the addon
        if (IsChildHooked(menu->menuName) || IsAddonMenu(menu->menuName)) {
            RE::Scaleform::GFx::Value child;
            if (!menu->menuObj.GetMember("ButtonBar_mc", &child) || !child.IsObject()) {
                REX::WARN("DataMenu: ButtonBar_mc not found, no background");
                return;
            }
            host = child;
        }
        RE::Scaleform::GFx::Value fn;
        root->CreateFunction(&fn, new BgHandler());
        if (!host.SetMember("TerminalBridgeBg", fn)) {
            REX::WARN("could not attach TerminalBridgeBg");
        }
        RE::Scaleform::GFx::Value testFn;
        root->CreateFunction(&testFn, new TestHandler());
        static_cast<void>(host.SetMember("TerminalBridgeTest", testFn));
        RE::Scaleform::GFx::Value logFn;
        root->CreateFunction(&logFn, new LogHandler());
        static_cast<void>(host.SetMember("TerminalBridgeLog", logFn));
        RE::Scaleform::GFx::Value quickFn;
        root->CreateFunction(&quickFn, new QuickHandler());
        static_cast<void>(host.SetMember("TerminalBridgeQuick", quickFn));
        RE::Scaleform::GFx::Value fadeFn;
        root->CreateFunction(&fadeFn, new FadeHandler());
        static_cast<void>(host.SetMember("TerminalBridgeFade", fadeFn));
        static_cast<void>(host.SetMember("TerminalBridgeVersion", RE::Scaleform::GFx::Value(1.0)));
        REX::INFO("attached to {}", menu->menuName.c_str());
        if (IsAddonMenu(menu->menuName)) {
            AddonAttach(menu);
        }
    }

    // SFSE callback (IOManager thread): no Scaleform access, only remember the name
    void OnMovieCreated(RE::IMenu* menu)
    {
        const char* c = menu ? menu->menuName.c_str() : nullptr;
        if (!c || !*c) {
            return;
        }
        if (IniLive(L"bMovieOnMain", 1) == 0) {  // old behaviour (on the loader thread) for A/B comparison
            ProcessMovie(menu);
            return;
        }
        std::lock_guard lock(g_movieMutex);
        g_movieQueue.push_back({ c, SteadyMs() });
    }

    // heartbeat (Main, before the menu advance): fresh ref-counted pointer by name; null = not registered yet
    void MovieTick()
    {
        std::vector<MovieQueued> todo;
        {
            std::lock_guard lock(g_movieMutex);
            if (g_movieQueue.empty()) {
                return;
            }
            todo.swap(g_movieQueue);
        }
        auto*      ui = RE::UI::GetSingleton();
        const auto now = SteadyMs();
        std::vector<MovieQueued> again;
        for (auto& q : todo) {
            const auto menu = ui ? ui->GetMenu(RE::BSFixedString(q.name.c_str())) : RE::Scaleform::Ptr<RE::IMenu>{};
            if (!menu || !menu->uiMovie) {
                if (now - q.sinceMs < 5000) {
                    again.push_back(std::move(q));
                } else {
                    REX::WARN("movie created {}: menu never showed up, skipped", q.name);
                }
                continue;
            }
            ProcessMovie(menu.get());
        }
        if (!again.empty()) {
            std::lock_guard lock(g_movieMutex);
            g_movieQueue.insert(g_movieQueue.begin(), again.begin(), again.end());
        }
    }

    // ------------------------------------------------------- heartbeat after the menu advance
    // The SFSE permanent task does NOT run on the main thread in Starfield: it ran on CreationRenderer/BSJobs and touched
    // HUDMessagesMenu/DataMenu/InventoryMenu/CursorMenu through Scaleform while the game advanced them (ScaleformThreadProbe,
    // 16.11., main crash suspect). Like InventoryMenuUIOverhaul (and Starmap Cruise) the heartbeat now hangs behind the two
    // UI_AdvanceActiveMenus calls in UI_UpdateMenus (1.16.244): the original call (the menus' own advance) runs first, our
    // tick after it returns, never twice at once. The task stays as the fallback if the call sites are not as expected.
    constexpr std::size_t kAdvanceCallSites[]{ 0x228, 0x2A1 };
    using AdvanceFn = void* (*)(void*, void*, void*, void*);
    std::array<AdvanceFn, 2> g_advanceOrig{};
    std::atomic_flag         g_hbBusy = ATOMIC_FLAG_INIT;
    Heartbeat                g_heartbeat;
    bool                     g_hbBefore = true;  // [Live] bHeartbeatBefore: tick before the menus' advance (first frame of a menu is ours)

    void HeartbeatSafe()
    {
        if (g_hbBusy.test_and_set()) {  // the other site is in it
            return;
        }
        try {
            g_heartbeat.Run();
        } catch (...) {
            static bool logged = false;
            if (!logged) {
                logged = true;
                REX::ERROR("heartbeat threw; it keeps running");
            }
        }
        g_hbBusy.clear();
    }

    template <std::size_t Index>
    void* AdvanceThunk(void* a_1, void* a_2, void* a_3, void* a_4)
    {
        if (g_hbBefore) {
            HeartbeatSafe();
        }
        void* result = g_advanceOrig[Index](a_1, a_2, a_3, a_4);
        if (!g_hbBefore) {
            HeartbeatSafe();
        }
        return result;
    }

    [[nodiscard]] bool InstallPostAdvanceHeartbeat()
    {
        g_hbBefore = IniLive(L"bHeartbeatBefore", 1) != 0;
        const REL::Relocation<std::uintptr_t> updateMenus{ REL::ID(99438) };  // UI_UpdateMenus, 1.16.244
        const auto                            base = updateMenus.address();
        for (std::size_t i = 0; i < g_advanceOrig.size(); ++i) {
            const auto site = base + kAdvanceCallSites[i];
            if (*reinterpret_cast<const std::uint8_t*>(site) != 0xE8) {
                REX::WARN("heartbeat: no call at UI_UpdateMenus+{:X}, using the task fallback", kAdvanceCallSites[i]);
                return false;
            }
            // InventoryMenuUIOverhaul hooks the same calls: keep its target, both run
            g_advanceOrig[i] = reinterpret_cast<AdvanceFn>(REL::ASM::CALL5::TARGET(site));
        }
        REL::GetTrampoline().write_call<5>(base + kAdvanceCallSites[0], &AdvanceThunk<0>);
        REL::GetTrampoline().write_call<5>(base + kAdvanceCallSites[1], &AdvanceThunk<1>);
        REX::INFO("heartbeat: runs {} the menu advance (UI_UpdateMenus)", g_hbBefore ? "before" : "behind");
        return true;
    }

    void InitLiveWorld()
    {
        if (IniLive(L"bLiveWorldRender", 1) == 0) {
            g_liveWorld.store(false);
            REX::INFO("live world: off, using world pictures");
            return;
        }
        if (const int dim = std::clamp(IniLive(L"iLiveDimAlpha", 0), 0, 100); dim > 0) {
            g_liveToken = std::format("live:{}", dim);
        }

        // only menus that sit in the terminal: a full screen menu would show the world around its edges
        const bool dataMenus = IsAddonMenu(RE::BSFixedString("DataMenu"));
        const bool barter = BarterTerminalOn();
        const auto ini = (GameDir() / L"Data" / L"SFSE" / L"Plugins" / L"TerminalBgBridge.ini").string();
        char       buf[1024]{};
        GetPrivateProfileStringA("Live", "sLiveWorldMenus", "DataMenu;BSMissionMenu;InventoryMenu;SkillsMenu;StatusMenu;BarterMenu;ContainerMenu;DataSlateMenu",
            buf, sizeof(buf), ini.c_str());
        std::stringstream ss(buf);
        std::string       item;
        while (std::getline(ss, item, ';')) {
            item = Trim(item);
            const bool dataMenu = item == "DataMenu" || item == "BSMissionMenu" || item == "InventoryMenu" || item == "SkillsMenu" || item == "StatusMenu";
            if (item.empty() || (dataMenu && !dataMenus) || (item == "BarterMenu" && !barter)) {
                continue;
            }
            g_liveMenus.push_back(item);
        }

        if (!InstallSubmitFrameHooks()) {
            g_liveWorld.store(false);
            REX::ERROR("live world: could not hook the MainSubmitFrame calls, using world pictures");
            return;
        }
        REX::INFO("live world: on ({}, {} modal menus)", g_liveToken, g_liveMenus.size());
    }

    void Start()
    {
        const auto* menus = SFSE::GetMenuInterface();
        if (!menus) {
            throw std::runtime_error("SFSE menu interface is unavailable");
        }
        menus->Register(&OnMovieCreated);
        if (const auto* messaging = SFSE::GetMessagingInterface()) {
            messaging->RegisterListener([](SFSE::MessagingInterface::Message* msg) {
                if (msg && msg->type == SFSE::MessagingInterface::kPostDataLoad) {
                    LoadNewestBg();
                    InitLiveWorld();
                    InstallDataMenuBelow();
                    if (IniLive(L"bDelayOpen", 1) != 0) {
                        static_cast<void>(InstallAddMessageHook());
                        static_cast<void>(InstallShowDataHook());
                    }
                    // [Live] bHeartbeatTask=1: test switch, heartbeat as SFSE task again (the pre-17.11 way; not main thread)
                    if (IniLive(L"bHeartbeatTask", 0) != 0 || !InstallPostAdvanceHeartbeat()) {
                        if (const auto* tasks = SFSE::GetTaskInterface()) {
                            tasks->AddPermanentTask(&g_heartbeat);
                        }
                    }
                    if (auto* ui = RE::UI::GetSingleton()) {
                        static MenuEventSink sink;
                        ui->RegisterSink<RE::MenuOpenCloseEvent>(&sink);
                    }
                }
            });
        }
        REX::INFO("Terminal Background Bridge started");
    }
}

// For the other menu mods (Inventory Menu UI Overhaul, Skills Menu Redesign): the world picture of
// the current menu session. Returns 2 and the file name (under Data\textures\interface) in a_out,
// 1 while it is being taken, 0 if there is none (then no picture at all - never an older one).
// 1 if the trader menu runs in the terminal screen ([Live] bTerminalBarter), so a menu mod sets its terminal mode
extern "C" __declspec(dllexport) int TerminalBarterOn()
{
    return BarterTerminalOn() ? 1 : 0;
}

// 1 if a container menu opened now runs in the terminal screen (a terminal is open, [Live] bTerminalContainer): a menu mod asks
// once when its ContainerMenu opens (the terminal may close before the container does)
extern "C" __declspec(dllexport) int TerminalContainerOn()
{
    return ContainerTerminalOn() ? 1 : 0;
}

// 1 if the data-menu family (data menu, inventory, skills ...) runs in the terminal look ("Terminals + menus": DataMenu is in
// [Live] sAddonMenus), 0 with "Terminals only". A menu mod uses its terminal mode for its own full screen menus only if this is 1
// (a terminal that is open decides for the trader and container menus: TerminalBarterOn / TerminalContainerOn)
extern "C" __declspec(dllexport) int TerminalMenusOn()
{
    return IsAddonMenu(RE::BSFixedString("DataMenu")) ? 1 : 0;
}

extern "C" __declspec(dllexport) int TerminalBgCurrent(char* a_out, int a_cap)
{
    if (a_out && a_cap > 0) {
        a_out[0] = '\0';
    }
    if (g_bgBusy.load()) {
        return 1;
    }
    std::lock_guard lock(g_bgMutex);
    if (g_bgName.empty() || !a_out || a_cap <= static_cast<int>(g_bgName.size())) {
        return 0;
    }
    std::memcpy(a_out, g_bgName.c_str(), g_bgName.size() + 1);
    return 2;
}

SFSE_PLUGIN_LOAD(const SFSE::LoadInterface* sfse)
{
    SFSE::Init(sfse, { .trampoline = true, .trampolineSize = 128 });  // 6 call hooks, 14 bytes each
    if (sfse->RuntimeVersion() != SFSE::RUNTIME_SF_1_16_244) {
        REX::CRITICAL("Terminal Background Bridge: unsupported runtime {} (requires 1.16.244.0)", sfse->RuntimeVersion().string());
        return false;
    }
    try {
        Start();
    } catch (const std::exception& e) {
        REX::CRITICAL("Terminal Background Bridge failed to start: {}", e.what());
        return false;
    }
    return true;
}
