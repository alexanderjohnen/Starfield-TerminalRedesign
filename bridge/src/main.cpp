// Terminal Background Bridge - SFSE companion for the Terminal Redesign.
//
// Puts the terminal look into the vanilla menus (terminaladdon.swf, terminalcover.swf) and keeps the
// game rendering the 3D world behind them ("live world" below).

namespace
{
    [[nodiscard]] std::filesystem::path GameDir()
    {
        wchar_t exe[MAX_PATH]{};
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        return std::filesystem::path(exe).parent_path();
    }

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

    [[nodiscard]] std::string WideToAscii(std::wstring_view ws)
    {
        std::string out;
        out.reserve(ws.size());
        for (const wchar_t c : ws) {
            out.push_back(static_cast<char>(c));
        }
        return out;
    }

    struct Config
    {
        bool                                         movieOnMain{ true };
        bool                                         heartbeatTask{ false };
        bool                                         heartbeatBefore{ true };
        bool                                         delayOpen{ true };
        bool                                         cursorCover{ true };
        int                                          cursorCoverMs{ 500 };
        bool                                         traceUI{ false };
        int                                          liveDimAlpha{ 0 };
        bool                                         terminalBg{ true };
        bool                                         terminalBarter{ true };
        bool                                         terminalContainer{ true };
        bool                                         containerCloseTerminal{ true };
        bool                                         vanillaInTerminal{ true };
        int                                          fitShiftX{ 25 };
        int                                          addonTimeoutMs{ 600 };
        int                                          holdExitBlockMs{ 1500 };
        int                                          reopenBlockMs{ 300 };
        bool                                         fadeClose{ true };
        int                                          fadeCloseMaxMs{ 600 };
        int                                          closeBlockMs{ 500 };
        bool                                         kioskTestMode{ true };
        std::array<int, 6>                           quickKeys{ 0, 112, 113, 114, 115, 130 };
        int                                          missionsHoldMs{ 0 };
        int                                          missionsNative{ 0 };
        std::unordered_set<std::string>              fitMenus;
        std::unordered_set<std::string>              addonMenus;
        std::vector<std::string>                     liveWorldMenusRaw;
        std::unordered_set<std::string>              dbHeaders;
        std::unordered_map<std::string, std::string> menuColors;
        std::array<std::uint32_t, 3>                 fitScreenColors{ 0x0A171E, 0x081319, 0x060F14 };

        static Config Load()
        {
            Config     cfg;
            const auto iniW = (GameDir() / L"Data" / L"SFSE" / L"Plugins" / L"TerminalBgBridge.ini").wstring();
            const auto iniA = (GameDir() / L"Data" / L"SFSE" / L"Plugins" / L"TerminalBgBridge.ini").string();

            const auto readInt = [&](const wchar_t* section, const wchar_t* key, int def) {
                return static_cast<int>(GetPrivateProfileIntW(section, key, def, iniW.c_str()));
            };
            const auto readLive = [&](const wchar_t* key, int def) {
                return readInt(L"Live", key, def);
            };

            cfg.movieOnMain = readLive(L"bMovieOnMain", 1) != 0;
            cfg.heartbeatTask = readLive(L"bHeartbeatTask", 0) != 0;
            cfg.heartbeatBefore = readLive(L"bHeartbeatBefore", 1) != 0;
            cfg.delayOpen = readLive(L"bDelayOpen", 1) != 0;
            cfg.cursorCover = readLive(L"bCursorCover", 1) != 0;
            cfg.cursorCoverMs = readLive(L"iCursorCoverMs", 500);
            cfg.traceUI = readLive(L"bTraceUI", 0) != 0;
            cfg.liveDimAlpha = std::clamp(readLive(L"iLiveDimAlpha", 0), 0, 100);
            cfg.terminalBg = readLive(L"bTerminalBg", 1) != 0;
            cfg.terminalBarter = readLive(L"bTerminalBarter", 1) != 0;
            cfg.terminalContainer = readLive(L"bTerminalContainer", 1) != 0;
            cfg.containerCloseTerminal = readLive(L"bContainerCloseTerminal", 1) != 0;
            cfg.vanillaInTerminal = readLive(L"bVanillaInTerminal", 1) != 0;
            cfg.fitShiftX = readLive(L"iFitShiftX", 25);
            cfg.addonTimeoutMs = readLive(L"iAddonTimeoutMs", 600);
            cfg.holdExitBlockMs = readLive(L"iHoldExitBlockMs", 1500);
            cfg.reopenBlockMs = readLive(L"iReopenBlockMs", 300);
            cfg.fadeClose = readLive(L"bFadeClose", 1) != 0;
            cfg.fadeCloseMaxMs = readLive(L"iFadeCloseMaxMs", 600);
            cfg.closeBlockMs = readLive(L"iCloseBlockMs", 500);
            cfg.kioskTestMode = readInt(L"Kiosk", L"bTestMode", 1) != 0;

            static constexpr const wchar_t* kKeyNames[6] = { L"", L"iMissions", L"iInventory", L"iShip", L"iSkills", L"iPowers" };
            static constexpr int            kKeyDefs[6] = { 0, 112, 113, 114, 115, 130 };
            for (int i = 1; i < 6; ++i) {
                cfg.quickKeys[i] = readInt(L"Keys", kKeyNames[i], kKeyDefs[i]);
            }
            cfg.missionsHoldMs = readInt(L"Keys", L"iMissionsHoldMs", 0);
            cfg.missionsNative = readInt(L"Keys", L"iMissionsNative", 0);

            {
                char buf[512]{};
                GetPrivateProfileStringA("Live", "sFitMenus", "AlmanacMenu,StatusMenu,SkillsMenu", buf, sizeof(buf), iniA.c_str());
                std::stringstream ss(buf);
                std::string       item;
                while (std::getline(ss, item, ',')) {
                    item = Trim(std::move(item));
                    if (!item.empty()) {
                        cfg.fitMenus.insert(std::move(item));
                    }
                }
            }
            {
                char buf[512]{};
                GetPrivateProfileStringA("Live", "sAddonMenus", "", buf, sizeof(buf), iniA.c_str());
                std::stringstream ss(buf);
                std::string       item;
                while (std::getline(ss, item, ';')) {
                    item = Trim(std::move(item));
                    if (!item.empty()) {
                        cfg.addonMenus.insert(std::move(item));
                    }
                }
            }
            {
                char buf[1024]{};
                GetPrivateProfileStringA("Live", "sLiveWorldMenus",
                    "DataMenu;BSMissionMenu;InventoryMenu;SkillsMenu;StatusMenu;BarterMenu;ContainerMenu;DataSlateMenu",
                    buf, sizeof(buf), iniA.c_str());
                std::stringstream ss(buf);
                std::string       item;
                while (std::getline(ss, item, ';')) {
                    item = Trim(std::move(item));
                    if (!item.empty()) {
                        cfg.liveWorldMenusRaw.push_back(std::move(item));
                    }
                }
            }
            {
                char buf[2048]{};
                GetPrivateProfileStringA("Database", "Headers", "", buf, sizeof(buf), iniA.c_str());
                std::stringstream ss(buf);
                std::string       item;
                while (std::getline(ss, item, ';')) {
                    item = Lower(Trim(std::move(item)));
                    if (!item.empty()) {
                        cfg.dbHeaders.insert(std::move(item));
                    }
                }
            }

            cfg.menuColors.emplace("bsmissionmenu", "17202F,111722,0D131A");
            cfg.menuColors.emplace("inventorymenu", "0E1C24,0D1B23,0A1418");
            cfg.menuColors.emplace("bartermenu", "0E1C24,0D1B23,0A1418");
            cfg.menuColors.emplace("skillsmenu", "212D34,202A39,0C1219");
            cfg.menuColors.emplace("powersmenu", "112232,0B1520,060C0F");
            {
                std::vector<wchar_t> secBuf(4096);
                const DWORD          n = GetPrivateProfileSectionW(L"Colors", secBuf.data(), static_cast<DWORD>(secBuf.size()), iniW.c_str());
                const wchar_t*       p = secBuf.data();
                const wchar_t*       end = secBuf.data() + n;
                while (p < end && *p) {
                    const std::wstring_view entry(p);
                    p += entry.size() + 1;
                    const auto eq = entry.find(L'=');
                    if (eq == std::wstring_view::npos) {
                        continue;
                    }
                    const std::string key = Lower(Trim(WideToAscii(entry.substr(0, eq))));
                    const std::string val = Trim(WideToAscii(entry.substr(eq + 1)));
                    if (key == "fitscreen") {
                        unsigned a = 0, b = 0, c = 0;
                        if (sscanf_s(val.c_str(), "%x,%x,%x", &a, &b, &c) == 3) {
                            cfg.fitScreenColors = { a, b, c };
                        }
                    } else if (!key.empty() && !val.empty()) {
                        cfg.menuColors[key] = val;
                    }
                }
            }

            return cfg;
        }
    };

    [[nodiscard]] const Config& GetConfig()
    {
        static const Config cfg = Config::Load();
        return cfg;
    }

    std::atomic_bool g_postDataLoaded{ false };
    std::atomic_bool g_hasInventoryMod{ false };
    std::atomic_bool g_hasSkillsMod{ false };

    [[nodiscard]] bool HasInventoryMod()
    {
        if (g_postDataLoaded.load(std::memory_order_acquire)) {
            return g_hasInventoryMod.load(std::memory_order_relaxed);
        }
        return GetModuleHandleW(L"InventoryMenuUIOverhaul.dll") != nullptr;
    }

    [[nodiscard]] bool HasSkillsMod()
    {
        if (g_postDataLoaded.load(std::memory_order_acquire)) {
            return g_hasSkillsMod.load(std::memory_order_relaxed);
        }
        return GetModuleHandleW(L"SkillsMenuBridge.dll") != nullptr;
    }

    [[nodiscard]] bool Is(const RE::BSFixedString& n, std::string_view s)
    {
        const char* c = n.c_str();
        return c && s == c;
    }

    // a container menu (a mod's, opened by a terminal option) runs in the terminal screen: the terminal is hidden meanwhile
    std::atomic_bool g_containerTerm{ false };
    // when a sub menu (inventory, skills ...) opened: the same quick key closes it only after iCloseBlockMs
    std::atomic<std::int64_t> g_subOpenMs{ -100000 };
    std::atomic<std::int64_t> g_dataMenuClosedMs{ -100000 };
    std::atomic_bool          g_quickSession{ false };  // see QuickKeyTick
    std::atomic_bool          g_tabDownAtClose{ false };  // Tab was down when the last menu closed
    std::atomic_bool          g_mapOverFrame{ false };  // the map was opened over a scaled menu (database): cover off meanwhile
    std::atomic_bool          g_frameSession{ false };  // a vanilla menu sits in the terminal screen (scaled by us)
    std::atomic<int>          g_quickSub{ 0 };  // quick key: 0 none, else index into kQuickNames

    // ---- live world: the game keeps rendering the 3D world behind the terminal ---------------------
    // MainSubmitFrame skips the world while a modal menu is up, unless Main+0x44B is set (the engine uses
    // that flag itself when a game starts and around loading screens). We set it for the duration of the
    // call only, so the engine's own checks (cell loaded, renderer ready) stay in force. The world terminals
    // and PowersMenu / AlmanacMenu are not modal: there the SWFs only have to leave the border open.
    // Both values are written once by InitLiveWorld(), before the hooks are installed.
    int                      g_liveDim = 0;  // darkens the world around the terminal by this many percent
    std::vector<std::string> g_liveMenus;    // modal menus that may have the world behind them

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

    // true if modal menus hide the world and all of them sit in the terminal (UI/main thread only)
    [[nodiscard]] bool ComputeShouldForceWorld()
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

    // Cached on the UI/main thread so the BSJobs2 frame-submit worker never walks ui->menuArray unlocked.
    std::atomic_bool g_shouldForceWorld{ false };
    std::atomic_bool g_advanceHookInstalled{ false };

    void RefreshShouldForceWorld()
    {
        g_shouldForceWorld.store(ComputeShouldForceWorld(), std::memory_order_release);
    }

    // One call of MainSubmitFrame (ID 99417). Built when installed, not at load: the IDs are only valid for 1.16.244.
    template <std::uint64_t Function, std::ptrdiff_t Offset, bool IsWorker = false>
    struct SubmitFrameHook
    {
        static void Modified(RE::Main* main)
        {
            bool force = g_shouldForceWorld.load(std::memory_order_acquire);
            if constexpr (!IsWorker) {
                if (!g_advanceHookInstalled.load(std::memory_order_acquire)) {
                    force = ComputeShouldForceWorld();
                }
            }
            if (!main || !force) {
                Original()(main);
                return;
            }
            auto&                 forceWorld = reinterpret_cast<std::uint8_t*>(main)[0x44B];  // 3 bytes behind isGameMenuPaused
            const auto            previous = std::exchange(forceWorld, std::uint8_t{ 1 });
            const REX::TScopeExit restore{ [&] { forceWorld = previous; } };
            Original()(main);
        }

        static REL::THook<void(RE::Main*)>& Original()
        {
            (void)REL::FHookStore::GetSingleton();
            static REL::THook<void(RE::Main*)> hook{ REL::EHookStep::None, REL::ID(Function), Offset, &Modified };
            return hook;
        }
    };

    // all or nothing: Init only prepares a hook (and fails if its call site is not a call), Enable writes it
    template <class... Hooks>
    [[nodiscard]] bool InstallHooks()
    {
        return (Hooks::Original().Init() && ...) && (Hooks::Original().Enable() && ...);
    }

    [[nodiscard]] bool InstallSubmitFrameHooks()
    {
        return InstallHooks<
            SubmitFrameHook<97717, 0x37, true>,  // the frame's own BSJobs2 worker job
            SubmitFrameHook<99398, 0xC2>,        // the main thread, if that job did not run
            SubmitFrameHook<99406, 0x42A>,       // extra frames while Main::Update waits
            SubmitFrameHook<99406, 0xA11>>();
    }

    // ---- multi-scene temporal history isolation (1.16.244) -----------------------------------------
    // With live world active, WORLD_SCENE (fullscreen) and UI Menu3D scenes (PlayerPaperDoll,
    // PlanetPreview, WeaponPreview, ...) execute sequentially inside the same RenderView and share
    // one HistoryTable (parentCtx+0x40). TemporalAA_idTech7 dispatches fullscreen compute passes that
    // overwrite TAAHistoryColor and TAAHistoryData (clearing confidence to 0 outside each viewport),
    // so Halton subpixel camera jitter bleeds through on Menu3D scenes. Give each secondary scene
    // handle its own engine-constructed HistoryTable (0x68 bytes, auto-registered for global resets)
    // from a fixed-cap reusable pool; never call HistoryTable::Dtor mid-session because it erases
    // from an unlocked engine global HistoryTable* vector iterated during render resets.
    class SceneHistoryPool
    {
    public:
        static SceneHistoryPool& Get()
        {
            // Intentionally immortal: HistoryTable::Dtor touches renderer state and global vectors
            // that are torn down before DLL_PROCESS_DETACH.
            static auto* pool = new SceneHistoryPool();
            return *pool;
        }

        [[nodiscard]] void* Resolve(void* historyTable, std::uint32_t sceneHandle)
        {
            if (!historyTable || (sceneHandle & kSceneIndexMask) == kSceneIndexMask) {
                return historyTable;
            }

            const std::uint32_t curFrame = ReadRenderFrame();
            std::scoped_lock    lock(m_mutex);

            // Nested subgraphs (e.g. UpscaleSubGraph) inside an already-isolated scene pass our
            // secondary HistoryTable down as parentCtx+0x40; preserve it untouched mid-frame.
            if (m_ownedTables.contains(historyTable)) {
                return historyTable;
            }

            auto& primary = m_primaryByRoot[historyTable];
            if (!primary.valid || primary.frame != curFrame) {
                primary.frame = curFrame;
                primary.sceneHandle = sceneHandle;
                primary.valid = true;
                PrunePrimaryLocked(curFrame);
                return historyTable;
            }

            if (primary.sceneHandle == sceneHandle) {
                return historyTable;
            }

            for (const auto& entry : m_pool) {
                if (entry->inUse && entry->rootHistory == historyTable && entry->sceneHandle == sceneHandle) {
                    if (entry->lastFrame != curFrame) {
                        // Engine frame-end (0x142aa4a8c) clears HistoryTable+0x60 only on the root view's
                        // table; clear it once per new frame here so a one-frame reset does not stick.
                        entry->table.bytes[kResetFlagOffset] = std::byte{ 0 };
                        entry->lastFrame = curFrame;
                    }
                    return &entry->table;
                }
            }

            // Reuse the oldest idle pooled table instead of destroying/recreating HistoryTables
            // mid-session (which mutates the engine's unlocked global HistoryTable* vector).
            SecondaryEntry* reusable = nullptr;
            std::uint32_t   oldestAge = 0;
            for (const auto& entry : m_pool) {
                const auto age = static_cast<std::uint32_t>(curFrame - entry->lastFrame);
                if (!entry->inUse || (age > kIdleReuseFrames && age >= oldestAge)) {
                    reusable = entry.get();
                    oldestAge = entry->inUse ? age : std::numeric_limits<std::uint32_t>::max();
                }
            }
            if (reusable) {
                reusable->rootHistory = historyTable;
                reusable->sceneHandle = sceneHandle;
                reusable->lastFrame = curFrame;
                reusable->inUse = true;
                reusable->table.bytes[kResetFlagOffset] = std::byte{ 1 };
                REX::DEBUG("live world: reused pooled HistoryTable for scene {:#x}", sceneHandle);
                return &reusable->table;
            }

            if (m_pool.size() >= kMaxPooledTables) {
                if (!m_poolCapWarned) {
                    m_poolCapWarned = true;
                    REX::WARN("live world: HistoryTable pool cap ({}) reached; falling back to shared table", kMaxPooledTables);
                }
                return historyTable;
            }

            auto entry = std::make_unique<SecondaryEntry>();
            ConstructHistoryTable(&entry->table);
            entry->rootHistory = historyTable;
            entry->sceneHandle = sceneHandle;
            entry->lastFrame = curFrame;
            entry->inUse = true;
            void* tablePtr = &entry->table;
            m_ownedTables.insert(tablePtr);
            m_pool.push_back(std::move(entry));
            REX::DEBUG("live world: created isolated HistoryTable #{} for scene {:#x}", m_pool.size(), sceneHandle);
            return tablePtr;
        }

    private:
        static constexpr std::size_t   kHistoryTableSize = 0x68;
        static constexpr std::size_t   kResetFlagOffset = 0x60;
        static constexpr std::uint32_t kSceneIndexMask = 0x00FFFFFFu;
        static constexpr std::uint32_t kIdleReuseFrames = 16;
        static constexpr std::uint32_t kPrimaryPruneFrames = 120;
        static constexpr std::size_t   kMaxPooledTables = 16;

        struct alignas(16) HistoryTableStorage
        {
            std::byte bytes[kHistoryTableSize]{};
        };

        struct PrimaryRecord
        {
            std::uint32_t frame{ 0 };
            std::uint32_t sceneHandle{ 0 };
            bool          valid{ false };
        };

        struct SecondaryEntry
        {
            HistoryTableStorage table{};
            void*               rootHistory{ nullptr };
            std::uint32_t       sceneHandle{ 0 };
            std::uint32_t       lastFrame{ 0 };
            bool                inUse{ false };
        };

        [[nodiscard]] static std::uint32_t ReadRenderFrame() noexcept
        {
            static const REL::Relocation<const std::uint32_t*> renderFrame{ REL::ID(883900) };
            return *renderFrame;
        }

        static void ConstructHistoryTable(void* storage)
        {
            using CtorFn = void* (*)(void*);
            static const REL::Relocation<CtorFn> ctor{ REL::ID(143913) };
            ctor(storage);
        }

        void PrunePrimaryLocked(std::uint32_t curFrame)
        {
            if (m_hasPruneFrame && m_lastPruneFrame == curFrame) {
                return;
            }
            m_lastPruneFrame = curFrame;
            m_hasPruneFrame = true;

            for (auto it = m_primaryByRoot.begin(); it != m_primaryByRoot.end();) {
                if (static_cast<std::uint32_t>(curFrame - it->second.frame) > kPrimaryPruneFrames) {
                    it = m_primaryByRoot.erase(it);
                } else {
                    ++it;
                }
            }
        }

        std::mutex                                   m_mutex;
        std::unordered_map<void*, PrimaryRecord>     m_primaryByRoot;
        std::vector<std::unique_ptr<SecondaryEntry>> m_pool;
        std::unordered_set<void*>                    m_ownedTables;
        std::uint32_t                                m_lastPruneFrame{ 0 };
        bool                                         m_hasPruneFrame{ false };
        bool                                         m_poolCapWarned{ false };
    };

    // Call to ChildCtxCtor (ID 144663) inside RenderViewSubGraph::CreateChildCtx (ID 144566 + 0xE8).
    struct SceneHistoryHook
    {
        using Fn = void*(void*, std::uint32_t, std::uint32_t, void*, void*);

        static void* Modified(void* parentCtx, std::uint32_t viewHandle, std::uint32_t sceneHandle, void* resHandle, void* historyTable)
        {
            void* isolated = historyTable;
            try {
                isolated = SceneHistoryPool::Get().Resolve(historyTable, sceneHandle);
            } catch (const std::exception& e) {
                static bool logged = false;
                if (!logged) {
                    logged = true;
                    REX::ERROR("live world: failed to isolate HistoryTable for scene {:#x}: {}", sceneHandle, e.what());
                }
            }
            return Original()(parentCtx, viewHandle, sceneHandle, resHandle, isolated);
        }

        static REL::THook<Fn>& Original()
        {
            (void)REL::FHookStore::GetSingleton();
            static REL::THook<Fn> hook{ REL::EHookStep::None, REL::ID(144566), 0xE8, &Modified };
            return hook;
        }
    };

    // Call to CollectMenu3DScenes (ID 130444) inside Main_SubmitView (ID 54144 + 0x157).
    // When a UI Menu3D scene renders alongside the live world (sceneList grows from >=1 to >=2),
    // report the menu upscaler-disable flag (matching vanilla DataMenu/InventoryMenu bit 29) so
    // DLSS/FSR2/FSR3/XeSS falls back to CAS + TemporalAA_idTech7 instead of skipping DLSS with
    // unresolved jitter or thrashing one shared upscaler context across scenes.
    // On 1.16.244 CollectMenu3DScenes spills a local (&menu->unkA8) into the 5th stack argument
    // slot ([entry_rsp + 0x28]); reserve that slot in the hook signature so the spill does not
    // overwrite our saved r14 and corrupt Main_SubmitView's r14 == 0 invariant (which otherwise
    // writes non-zero garbage into UI::menusToAdvance._size at UI+0x440).
    struct Menu3DUpscalerHook
    {
        using Fn = bool(void*, std::uint32_t*, void*, float*, std::uint64_t);

        static bool Modified(void* uiManager, std::uint32_t* sceneList, void* unk3, float* outScale, std::uint64_t)
        {
            const std::uint32_t beforeCount = sceneList ? *sceneList : 0;
            const bool          disableUpscaler = Original()(uiManager, sceneList, unk3, outScale, 0);
            const std::uint32_t afterCount = sceneList ? *sceneList : 0;
            if (beforeCount >= 1 && afterCount > beforeCount) {
                return true;
            }
            return disableUpscaler;
        }

        static REL::THook<Fn>& Original()
        {
            (void)REL::FHookStore::GetSingleton();
            static REL::THook<Fn> hook{ REL::EHookStep::None, REL::ID(54144), 0x157, &Modified };
            return hook;
        }
    };

    [[nodiscard]] bool InstallMultiSceneRenderHooks()
    {
        return InstallHooks<SceneHistoryHook, Menu3DUpscalerHook>();
    }

    // ---- Scaleform hardware scissor clipping for fitted menus (1.16.244) ---------------------------
    // Setting DisplayObject.scrollRect on the SkillsMenu root activates Scaleform's stencil mask
    // path (HAL DepthStencil_StencilTestLessEqual, HAL+0x1F0 = 5). Starfield's precompiled DX12
    // Scaleform PSO manifest (#0xAB, 88 entries) omits masked twins for 23 of 52 unmasked PSOs
    // (including Solid, TexTG-Instanced, TexUV, TexTGVertex, Blend_Add, Blend_Multiply), so drawing
    // a full menu subtree under scrollRect hits a null PipelineDx12* in HAL::SetShader and AVs at
    // Starfield.exe+29D1225.
    // Scaleform::Render::Viewport::View_UseScissorRect (0x04) instead routes through HAL::updateViewport
    // -> ID3D12GraphicsCommandList::RSSetViewports + RSSetScissorRects with DepthStencil_Disabled,
    // clipping SkillsMenu's 3324 px InspectPopup backdrop and offscreen SkillTab panels without
    // stencil masking or Stage.RESIZE. Because UI_AdvanceActiveMenus calls IMenu::UpdateViewport
    // (ID 130641) every frame before Movie::Capture, we re-apply the scissor rect immediately after
    // that call (ID 130455 + 0x275).
    struct GFxViewport
    {
        std::int32_t  bufferWidth{ 0 };     // 00
        std::int32_t  bufferHeight{ 0 };    // 04
        std::int32_t  left{ 0 };            // 08
        std::int32_t  top{ 0 };             // 0C
        std::int32_t  width{ 1 };           // 10
        std::int32_t  height{ 1 };          // 14
        std::int32_t  scissorLeft{ 0 };     // 18
        std::int32_t  scissorTop{ 0 };      // 1C
        std::int32_t  scissorWidth{ 0 };    // 20
        std::int32_t  scissorHeight{ 0 };   // 24
        std::uint32_t flags{ 0 };           // 28 - bit 2 (0x04) = View_UseScissorRect
        float         scale{ 1.0f };        // 2C
        float         aspectRatio{ 1.0f };  // 30
    };
    static_assert(sizeof(GFxViewport) == 0x34);

    constexpr std::uint32_t kViewUseScissorRect = 1u << 2;
    constexpr std::size_t   kMovieSetViewportSlot = 12;  // MovieImpl vtable +0x60 (1.16.244)
    constexpr std::size_t   kMovieGetViewportSlot = 13;  // MovieImpl vtable +0x68 (1.16.244)

    // Identity-compared only (never dereferenced); movie pointer guards against address reuse.
    std::atomic<const RE::IMenu*>                 g_scissorMenu{ nullptr };
    std::atomic<const RE::Scaleform::GFx::Movie*> g_scissorMovie{ nullptr };
    std::atomic_bool                              g_scissorLogged{ false };
    std::atomic_bool                              g_scissorHookInstalled{ false };

    void SetScissorTarget(const RE::IMenu* menu)
    {
        g_scissorLogged.store(false, std::memory_order_relaxed);
        g_scissorMovie.store(menu ? menu->uiMovie.get() : nullptr, std::memory_order_relaxed);
        g_scissorMenu.store(menu, std::memory_order_release);
    }

    void ClearScissorTarget()
    {
        g_scissorMenu.store(nullptr, std::memory_order_release);
        g_scissorMovie.store(nullptr, std::memory_order_relaxed);
    }

    void GetMovieViewport(const RE::Scaleform::GFx::Movie* movie, GFxViewport& out)
    {
        using Fn = void (*)(const RE::Scaleform::GFx::Movie*, GFxViewport*);
        const auto* vtbl = *reinterpret_cast<void* const* const*>(movie);
        reinterpret_cast<Fn>(vtbl[kMovieGetViewportSlot])(movie, &out);
    }

    void SetMovieViewport(RE::Scaleform::GFx::Movie* movie, const GFxViewport& viewport)
    {
        using Fn = void (*)(RE::Scaleform::GFx::Movie*, const GFxViewport&);
        const auto* vtbl = *reinterpret_cast<void* const* const*>(movie);
        reinterpret_cast<Fn>(vtbl[kMovieSetViewportSlot])(movie, viewport);
    }

    bool ApplyTerminalScissor(RE::IMenu* menu, bool logRect)
    {
        auto* movie = menu ? menu->uiMovie.get() : nullptr;
        if (!movie) {
            return false;
        }
        GFxViewport vp{};
        GetMovieViewport(movie, vp);
        if (vp.width <= 0 || vp.height <= 0) {
            return false;
        }
        constexpr double kStageW = 1920.0;
        constexpr double kStageH = 1080.0;
        constexpr double kScreenLeft = 220.0;
        constexpr double kScreenTop = 110.0;
        constexpr double kScreenW = 1480.0;
        constexpr double kScreenH = kStageH * (kScreenW / kStageW);  // 832.5

        // SkillsMenu uses ScaleModeType::kShowAll centered in the viewport.
        const double stageScale = std::min(static_cast<double>(vp.width) / kStageW, static_cast<double>(vp.height) / kStageH);
        const double stageLeft = static_cast<double>(vp.left) + (static_cast<double>(vp.width) - kStageW * stageScale) * 0.5;
        const double stageTop = static_cast<double>(vp.top) + (static_cast<double>(vp.height) - kStageH * stageScale) * 0.5;

        const int vpRight = vp.left + vp.width;
        const int vpBottom = vp.top + vp.height;
        const int left = std::clamp(static_cast<int>(std::floor(stageLeft + kScreenLeft * stageScale)), vp.left, vpRight);
        const int top = std::clamp(static_cast<int>(std::floor(stageTop + kScreenTop * stageScale)), vp.top, vpBottom);
        const int right = std::clamp(static_cast<int>(std::ceil(stageLeft + (kScreenLeft + kScreenW) * stageScale)), left, vpRight);
        const int bottom = std::clamp(static_cast<int>(std::ceil(stageTop + (kScreenTop + kScreenH) * stageScale)), top, vpBottom);
        if (right <= left || bottom <= top) {
            return false;
        }

        vp.scissorLeft = left;
        vp.scissorTop = top;
        vp.scissorWidth = right - left;
        vp.scissorHeight = bottom - top;
        vp.flags |= kViewUseScissorRect;
        SetMovieViewport(movie, vp);
        if (logRect) {
            REX::INFO("terminal scissor applied to {}: {},{} {}x{} (viewport {},{} {}x{})",
                menu->menuName.c_str(), vp.scissorLeft, vp.scissorTop, vp.scissorWidth, vp.scissorHeight,
                vp.left, vp.top, vp.width, vp.height);
        }
        return true;
    }

    // Call to IMenu::UpdateViewport (ID 130641) inside UI_AdvanceActiveMenus (ID 130455 + 0x275).
    struct MenuViewportScissorHook
    {
        using Fn = void(RE::IMenu*);

        static void Modified(RE::IMenu* menu)
        {
            Original()(menu);
            if (menu &&
                menu == g_scissorMenu.load(std::memory_order_acquire) &&
                menu->uiMovie &&
                menu->uiMovie.get() == g_scissorMovie.load(std::memory_order_relaxed) &&
                Is(menu->menuName, "SkillsMenu")) {
                const bool logRect = !g_scissorLogged.exchange(true, std::memory_order_relaxed);
                static_cast<void>(ApplyTerminalScissor(menu, logRect));
            }
        }

        static REL::THook<Fn>& Original()
        {
            (void)REL::FHookStore::GetSingleton();
            static REL::THook<Fn> hook{ REL::EHookStep::None, REL::ID(130455), 0x275, &Modified };
            return hook;
        }
    };

    [[nodiscard]] bool InstallMenuViewportScissorHook()
    {
        const bool ok = InstallHooks<MenuViewportScissorHook>();
        g_scissorHookInstalled.store(ok, std::memory_order_relaxed);
        return ok;
    }

    std::atomic<std::int64_t> g_menuClosedMs{ -100000 };

    // Carrier on top: the UI hides every menu below the topmost 0x100 menu, but not the
    // ones above it. The CursorMenu sits on top while the data menu and its sub menus are open, keeps
    // its movie for the whole session and has no 0x100. [Live] bCursorCover=1: a full screen
    // sprite at the bottom of the CursorMenu movie, shown for iCursorCoverMs after the data
    // menu opens and after the data menu's CloseShort (switch to a sub menu).
    [[nodiscard]] std::int64_t SteadyMs();

    std::atomic<std::int64_t> g_coverUntilMs{ 0 };
    // switch to the status page: the cover's flat screen would hide the doll for the ~20 ms until the page is fitted
    // (video 15-25-03: 2 video frames without doll). The screen comes back after this moment unless the page was fitted.
    std::atomic<std::int64_t> g_deferScreenAtMs{ 0 };
    std::atomic_bool          g_coverShown{ false };

    // shows/hides the terminal cover in the cursor menu SWF right away (the trigger may come in the very
    // frame the screen would go black, waiting for the next task tick is one frame too late)
    // The cover is our own file Interface\terminalcover.swf (overrides nothing), loaded at runtime as a
    // child into two menus that stay drawn above the data menu: HUDMessagesMenu (open in the game
    // already, so it covers the very first frame when a menu opens from the game) and CursorMenu
    // (on top of every menu). Both copies get the same calls.
    struct CoverHost
    {
        // Identity-compared only against a fresh ref-counted UI::GetMenu lookup; never dereferenced.
        const RE::IMenu*                 menuIdentity{ nullptr };
        const RE::Scaleform::GFx::Movie* movieIdentity{ nullptr };
        RE::Scaleform::GFx::Value        loader;
        bool                             prepared{ false };  // has been told the dimming
        const char*                      tag{ "" };
        bool                             staged{ false };

        void Reset()
        {
            loader = RE::Scaleform::GFx::Value();
            menuIdentity = nullptr;
            movieIdentity = nullptr;
            prepared = false;
            staged = false;
        }
    };

    std::array<CoverHost, 2>& CoverHosts()
    {
        // Intentionally immortal: GFx::Value::~Value touches Scaleform ObjectInterface/MemoryHeap,
        // which may already be torn down before DLL_PROCESS_DETACH.
        static auto* hosts = new std::array<CoverHost, 2>{
            CoverHost{ .tag = "HUDMessagesMenu" },
            CoverHost{ .tag = "CursorMenu" }
        };
        return *hosts;
    }

    // Cover updates triggered off the UI thread (e.g. UIMessageQueue::AddMessage) are queued here
    // and drained on the UI thread in Heartbeat::CursorCoverTick before UI_AdvanceActiveMenus.
    struct PendingCoverAction
    {
        std::optional<std::string> screenColors;
        bool                       flatScreen{ false };
        std::string                flatMenu;
    };
    std::mutex         g_coverActionMutex;
    PendingCoverAction g_pendingCoverAction;

    void QueueCoverScreen(std::string colors)
    {
        std::scoped_lock lock(g_coverActionMutex);
        g_pendingCoverAction.screenColors = std::move(colors);
    }

    void QueueCoverFlatScreen(std::string_view menuName)
    {
        std::scoped_lock lock(g_coverActionMutex);
        g_pendingCoverAction.flatScreen = true;
        g_pendingCoverAction.flatMenu = std::string(menuName);
    }

    void CoverAttach(RE::IMenu* menu, CoverHost& host, bool bottom)
    {
        if (!menu || !menu->uiMovie || !menu->uiMovie->asMovieRoot || !menu->menuObj.IsObject()) {
            return;
        }
        host.Reset();
        auto*                     root = menu->uiMovie->asMovieRoot.get();
        RE::Scaleform::GFx::Value loader, req;
        root->CreateObject(&loader, "flash.display.Loader");
        RE::Scaleform::GFx::Value url("terminalcover.swf");
        root->CreateObject(&req, "flash.net.URLRequest", &url, 1);
        if (!loader.IsObject() || !req.IsObject()) {
            REX::WARN("cover: could not make a loader in {}", host.tag);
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
            REX::WARN("cover: no own class domain in {} (ApplicationDomain/LoaderContext not available)", host.tag);
            loading = loader.Invoke("load", nullptr, &req, 1);
        }
        bool added = false;
        if (bottom) {  // cursor menu: below the pointer
            RE::Scaleform::GFx::Value args[2] = { loader, RE::Scaleform::GFx::Value(0.0) };
            added = menu->menuObj.Invoke("addChildAt", nullptr, args, 2);
        } else {
            added = menu->menuObj.Invoke("addChild", nullptr, &loader, 1);
        }
        host.menuIdentity = menu;
        host.movieIdentity = menu->uiMovie.get();
        host.loader = loader;
        host.prepared = false;
        host.staged = false;
        REX::INFO("cover: terminalcover.swf into {} (load {}, added {})", host.tag, loading, added);
    }

    // calls a function of the loaded cover (false while terminalcover.swf is still loading; UI thread only)
    bool CoverCall(CoverHost& host, const char* fn, const RE::Scaleform::GFx::Value& arg)
    {
        if (!host.menuIdentity || !host.loader.IsObject()) {
            return false;
        }
        auto*      ui = RE::UI::GetSingleton();
        const auto menu = ui ? ui->GetMenu(RE::BSFixedString(host.tag)) : RE::Scaleform::Ptr<RE::IMenu>{};
        if (!menu || !menu->uiMovie) {
            return false;  // temporarily closed (e.g. CursorMenu between menus); keep host intact
        }
        if (menu.get() != host.menuIdentity || menu->uiMovie.get() != host.movieIdentity) {
            host.Reset();  // replaced by a new menu/movie instance
            return false;
        }
        // terminalcover.swf: its timeline holds exactly one object, our cover (class HailComponent)
        RE::Scaleform::GFx::Value content, cover, idx(0.0);
        if (!host.loader.GetMember("content", &content) || !content.IsObject() || !content.Invoke("getChildAt", &cover, &idx, 1) || !cover.IsObject()) {
            return false;
        }
        return cover.Invoke(fn, nullptr, &arg, 1);
    }

    // Vanilla menus the bridge puts into the terminal screen when they open from the data menu ([Live]
    // sFitMenus, menu names; default: database and status page - the status page name is a guess from the
    // event DataMenu_SelectedStatusMenu, check "menu open" in the log). The inventory is handled apart.
    [[nodiscard]] bool IsFitMenu(std::string_view name)
    {
        // the skills menu of the Skills Menu Redesign has its own terminal layer (SkillsMenuBridge.dll): not fitted from here
        if (HasSkillsMod() && name == "SkillsMenu") {
            return false;
        }
        return GetConfig().fitMenus.contains(std::string(name));
    }

    // Screen of the cover while a sub menu loads = that menu's own background with its vignette: centre,
    // middle, corner (hex), measured 19.10. from video 06-00-52 (radial median of the background,
    // corrected for the video encoding). [Colors] <menu name>=hex,hex,hex overrides. "" = none.
    [[nodiscard]] std::string MenuScreenColors(std::string_view menuName)
    {
        const auto& colors = GetConfig().menuColors;
        if (const auto it = colors.find(Lower(std::string(menuName))); it != colors.end()) {
            return it->second;
        }
        return {};
    }

    void CoverScreen(const std::string& colors)
    {
        RE::Scaleform::GFx::Value arg(colors.c_str());
        for (auto& h : CoverHosts()) {
            static_cast<void>(CoverCall(h, "TerminalCoverScreen", arg));
        }
    }

    void CoverFrame(bool on)
    {
        auto&                     hosts = CoverHosts();
        RE::Scaleform::GFx::Value arg(on);
        // HUDMessagesMenu draws the frame; the CursorMenu copy (its root follows the mouse and shook)
        // stays off while the frame stands
        static_cast<void>(CoverCall(hosts[0], "TerminalCoverFrame", arg));
        static_cast<void>(CoverCall(hosts[1], "TerminalCoverSuppress", arg));
        if (on) {
            RE::Scaleform::GFx::Value showOn(true);
            static_cast<void>(CoverCall(hosts[0], "TerminalCoverShow", showOn));
        }
    }

    void CoverApply(bool want)
    {
        if (want == g_coverShown.load()) {
            return;
        }
        RE::Scaleform::GFx::Value arg(want);
        bool                      any = false;
        for (auto& h : CoverHosts()) {
            any = CoverCall(h, "TerminalCoverShow", arg) || any;
        }
        g_coverShown.store(want);
        if (!want) {
            {
                std::scoped_lock lock(g_coverActionMutex);
                g_pendingCoverAction.flatScreen = false;
                g_pendingCoverAction.flatMenu.clear();
            }
            g_quickSession.store(false);
            CoverScreen("");  // next time the plain screen colour again
        }
        REX::INFO("cover {}{}", want ? "on" : "off", any ? "" : " (no cover loaded yet)");
    }

    // the sub menu that ends the cover once it reports GridTermReady() (inventory, skills; a sub menu
    // of the Terminal-Redesign ends it with its "DM done" log line) - stored by name, re-fetched ref-counted
    std::mutex  g_coverSubMutex;
    std::string g_coverSubName;

    void SetCoverSubName(std::string_view name)
    {
        std::scoped_lock lock(g_coverSubMutex);
        g_coverSubName = std::string(name);
    }

    void ClearCoverSubName()
    {
        std::scoped_lock lock(g_coverSubMutex);
        g_coverSubName.clear();
    }

    [[nodiscard]] bool HasCoverSubName()
    {
        std::scoped_lock lock(g_coverSubMutex);
        return !g_coverSubName.empty();
    }

    [[nodiscard]] std::string GetCoverSubName()
    {
        std::scoped_lock lock(g_coverSubMutex);
        return g_coverSubName;
    }

    // vanilla menu fitted into the terminal screen whose prompts/background are still to be done (UI thread)
    struct FitPending
    {
        std::string name;
        double      k{ 0.77 };
        double      sw{ 1920.0 };
        double      sh{ 1080.0 };
        double      shiftMenu{ 25.0 };
    };
    std::mutex                g_fitPendingMutex;
    std::optional<FitPending> g_fitPending;

    void ClearFitPending()
    {
        std::scoped_lock lock(g_fitPendingMutex);
        g_fitPending.reset();
    }

    void                      FitContentTick();
    std::atomic<std::int64_t> g_coverSinceMs{ 0 };
    std::atomic_bool          g_dmTransient{ false };  // data menu opened by F2/F4, no window layer yet

    // keeps the cover up for at least ms from now (ms < 0: [Live] iCursorCoverMs)
    void CoverRequest(int ms = -1)
    {
        const auto& cfg = GetConfig();
        if (!cfg.cursorCover) {
            return;
        }
        const auto durationMs = ms >= 0 ? ms : cfg.cursorCoverMs;
        const auto now = SteadyMs();
        if (!g_coverShown.load()) {
            g_coverSinceMs.store(now);
        }
        if (now + durationMs > g_coverUntilMs.load()) {
            g_coverUntilMs.store(now + durationMs);
        }
        CoverApply(true);
    }

    // the menu behind the cover has drawn its first full picture: take the cover away
    void CoverDone(const char* why)
    {
        if (g_coverShown.load()) {
            REX::INFO("cursor cover done after {} ms ({})", SteadyMs() - g_coverSinceMs.load(), why);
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
                if (GetConfig().traceUI) {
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
                    // HUDMessagesMenu destroys and recreates its movie on load screens; drop our cover
                    // reference now (CursorMenu keeps its movie for the whole session across open/close).
                    CoverHosts()[0].Reset();
                }
                {
                    const std::string_view n = name;
                    // a fit menu (database) sits in the terminal over the data menu and over the star map
                    // (from the map it was left full screen and only the cover showed the frame, 07.11. 19:08:47)
                    bool fitInTerminal = false;
                    if (IsFitMenu(n)) {
                        std::scoped_lock lock(g_openMenusMutex);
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
                            if (auto* queue = RE::UIMessageQueue::GetSingleton(); queue && GetConfig().containerCloseTerminal) {
                                queue->AddMessage(RE::BSFixedString("GenesisTerminalMenu"), RE::UI_MESSAGE_TYPE::kHide);
                            }
                            REX::INFO("container in the terminal screen: terminal hidden and closed");
                        } else if (!e.opening && g_containerTerm.exchange(false)) {
                            SetGenesisVisible(true);
                            REX::INFO("container closed: terminal shown again");
                        }
                    }
                    if (!e.opening && n == "SkillsMenu") {
                        ClearScissorTarget();
                    }
                    const bool sub = n == "InventoryMenu" || n == "SkillsMenu" || n == "PowersMenu" || n == "BSMissionMenu" || fitInTerminal ||
                                     (n == "BarterMenu" && BarterTerminalOn()) || containerTerm;
                    if (e.opening && n == "DataMenu") {
                        ClearCoverSubName();
                    } else if (e.opening && sub) {
                        // the sub menu exists now and draws in a few frames (ends the cover when ready)
                        g_subOpenMs.store(SteadyMs());
                        g_quickSession.store(false);
                        CoverRequest(400);
                    } else if (!e.opening && sub) {
                        ClearCoverSubName();
                        ClearFitPending();
                        if (g_frameSession.exchange(false)) {
                            CoverFrame(false);
                            CoverDone("scaled menu closed");
                        }
                        // back into the data menu that came with F2/F4: it builds its window layer
                        // only now ("DM done" ends the cover)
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
                {
                    std::scoped_lock lock(g_openMenusMutex);
                    if (e.opening) {
                        g_openMenus.emplace(name);
                    } else {
                        g_openMenus.erase(std::string(name));
                        g_menuClosedMs.store(SteadyMs());
                        g_tabDownAtClose.store((GetAsyncKeyState(VK_TAB) & 0x8000) != 0);
                    }
                }
                RefreshShouldForceWorld();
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
    [[nodiscard]] bool IsAddonMenu(const RE::BSFixedString& name)
    {
        const char* n = name.c_str();
        return n && *n && GetConfig().addonMenus.contains(std::string(n));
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
        // the menu stays hidden (alpha 0, the world is visible) until the addon has put the window layer in place; an empty
        // sprite marks "addon not there yet" (the addon renames and removes it, AddonTick looks for it)
        static_cast<void>(a_menu->menuObj.SetMember("alpha", RE::Scaleform::GFx::Value(0.0)));
        RE::Scaleform::GFx::Value marker;
        root->CreateObject(&marker, "flash.display.Sprite");
        if (marker.IsObject()) {
            static_cast<void>(marker.SetMember("name", RE::Scaleform::GFx::Value("TerminalAddonWait")));
            static_cast<void>(marker.SetMember("mouseEnabled", RE::Scaleform::GFx::Value(false)));
            a_menu->menuObj.Invoke("addChild", nullptr, &marker, 1);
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
        std::vector<AddonPending> todo;
        {
            std::scoped_lock lock(g_addonMutex);
            if (g_addonPending.empty()) {
                return;
            }
            todo.swap(g_addonPending);
        }
        const auto                now = SteadyMs();
        const auto                timeout = GetConfig().addonTimeoutMs;
        auto*                     ui = RE::UI::GetSingleton();
        std::vector<AddonPending> remaining;
        for (auto& item : todo) {
            bool done = now - item.sinceMs > 3000;
            if (!done) {
                // fresh, ref-counted pointer: alive while we use it. Null = not registered yet (the first ms after the
                // movie was made) or already closed: give it 400 ms before the entry is dropped.
                const auto menu = ui ? ui->GetMenu(RE::BSFixedString(item.name.c_str())) : RE::Scaleform::Ptr<RE::IMenu>{};
                if (!menu) {
                    done = now - item.sinceMs > 400;
                } else if (menu->menuObj.IsObject()) {
                    RE::Scaleform::GFx::Value marker, nm("TerminalAddonWait");
                    const bool                have = menu->menuObj.Invoke("getChildByName", &marker, &nm, 1) && marker.IsObject();
                    if (!have) {
                        REX::INFO("addon: {} shown after {} ms", item.name, now - item.sinceMs);
                        done = true;
                    } else if (now - item.sinceMs > timeout) {
                        menu->menuObj.Invoke("removeChild", nullptr, &marker, 1);
                        static_cast<void>(menu->menuObj.SetMember("alpha", RE::Scaleform::GFx::Value(1.0)));
                        REX::WARN("addon: {} did not report in {} ms - shown without it", item.name, timeout);
                        done = true;
                    }
                }
            }
            if (!done) {
                remaining.push_back(std::move(item));
            }
        }
        if (!remaining.empty()) {
            std::scoped_lock lock(g_addonMutex);
            for (auto& item : remaining) {
                const bool superseded = std::ranges::any_of(g_addonPending, [&](const AddonPending& p) { return p.name == item.name; });
                if (!superseded) {
                    g_addonPending.push_back(std::move(item));
                }
            }
        }
    }

    // [Live] bTerminalBarter: trader menu in the terminal screen
    [[nodiscard]] bool BarterTerminalOn()
    {
        // the trader menu runs in the terminal screen only with the Inventory Menu UI Overhaul (its SWF has the terminal
        // layer); the vanilla trader stays full screen and is not held, covered or waited for
        const auto& cfg = GetConfig();
        return HasInventoryMod() && cfg.terminalBarter && cfg.terminalBg;
    }

    // [Live] bTerminalContainer: a container menu opened while a terminal is open runs in the terminal screen (IMUO draws it)
    [[nodiscard]] bool ContainerTerminalOn()
    {
        const auto& cfg = GetConfig();
        if (!HasInventoryMod() || !cfg.terminalContainer || !cfg.terminalBg) {
            return false;
        }
        std::scoped_lock lock(g_openMenusMutex);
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

    // ---- menu messages (18.10.) --------------------------------------------------------------------
    // The game asks for a menu with UIMessageQueue::AddMessage(name, kShow) (1.16.244: ID 130659,
    // +0x25556a0; it only appends to the queue under a lock, so a message can be added from any
    // thread). The hook drops requests that come from a key still held, holds the MissionBoard's
    // hide for its fade, and queues cover visual updates onto the UI thread.
    struct PendingMessage
    {
        void*             queue;
        RE::BSFixedString name;
        std::uint32_t     type;
    };
    std::mutex        g_msgMutex;
    thread_local bool t_flushing = false;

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
    std::atomic_bool              g_fadeAsk{ false };   // the SWF has not taken the request yet
    std::atomic_bool              g_fadeDone{ false };  // the SWF finished its fade
    std::atomic<std::int64_t>     g_fadeSinceMs{ 0 };

    // Tab held to exit a menu and still held after it closed: the same press would open the map
    // (14:14:15 log, 23 ms after the close). A new press needs a release first.
    [[nodiscard]] bool MapHoldBlocked()
    {
        return g_tabDownAtClose.load() && !OtherMenuOpen() && SteadyMs() - g_menuClosedMs.load() < GetConfig().holdExitBlockMs &&
               (GetAsyncKeyState(VK_TAB) & 0x8000) != 0;
    }

    // UIMessageQueue::AddMessage (1.16.244: ID 130659, first instruction: mov [rsp+10h], rbx).
    struct AddMessageHook
    {
        using Fn = std::int64_t(void*, const RE::BSFixedString&, std::uint32_t);

        static std::int64_t Modified(void* queue, const RE::BSFixedString& name, std::uint32_t type)
        {
            if (t_flushing) {
                return Original(queue, name, type);
            }
            const auto&            cfg = GetConfig();
            const char*            c = name.c_str();
            const std::string_view n = c ? c : "";
            const char*            what = type == 0 ? "show" : (type == 2 ? "hide" : "update");
            if (type == 0 && n == "GalaxyStarMapMenu" && MapHoldBlocked()) {
                REX::INFO("ui message GalaxyStarMapMenu show dropped: Tab held since a menu closed");
                return 0;
            }
            if (type == 0 && n == "DataMenu" && !OtherMenuOpen()) {
                // closing a menu with a key: the menu is gone at once (instant close) and the release of the
                // key reached the game as a new tap - the data menu opened again (15:52:54 log, 44-112 ms)
                if (SteadyMs() - g_dataMenuClosedMs.load() < cfg.reopenBlockMs) {
                    REX::INFO("ui message DataMenu show dropped: {} ms after it closed", SteadyMs() - g_dataMenuClosedMs.load());
                    return 0;
                }
            }
            if (type == 2 && n == "MissionBoard" && cfg.fadeClose) {
                std::scoped_lock lock(g_msgMutex);
                if (!g_fadeHide) {
                    g_fadeHide = PendingMessage{ queue, name, type };
                    g_fadeSinceMs.store(SteadyMs());
                    g_fadeDone.store(false);
                    g_fadeAsk.store(true);
                    REX::INFO("ui message MissionBoard hide held for the fade");
                }
                return 0;
            }
            if ((LoggedMenu(n) || n == "DataSlateMenu") && type != 1) {
                REX::INFO("ui message {} {}", n, what);
            }
            if (type == 0) {
                // AddMessage can run off the UI thread; defer Scaleform cover calls to CursorCoverTick.
                if (auto col = MenuScreenColors(n); !col.empty()) {
                    QueueCoverScreen(std::move(col));
                }
                if (g_deferScreenAtMs.load() != 0 && g_coverShown.load() && !IsFitMenu(n) &&
                    (n == "InventoryMenu" || n == "SkillsMenu" || n == "BSMissionMenu" || n == "PowersMenu")) {
                    g_deferScreenAtMs.store(0);
                    QueueCoverFlatScreen(n);
                }
                if (!IsFitMenu(n) && (n == "InventoryMenu" || n == "SkillsMenu" || n == "BSMissionMenu" || n == "PowersMenu")) {
                    g_subShowAtMs.store(SteadyMs());
                }
            }
            return Original(queue, name, type);
        }

        inline static REL::TEntryHook<Fn, 5> Original{
            REL::EntryPoint<Fn, 5>{
                RE::ID::UIMessageQueue::AddMessage,
                SFSE::RUNTIME_SF_1_16_244,
                { 0x48, 0x89, 0x5C, 0x24, 0x10 }
            },
            &Modified
        };
    };

    // ---- menus opened with data ---------------------------------------------------------------------------------------
    // Some menus (the trader, the map held open with Tab) do not come through AddMessage(name, type): the game calls
    // ID 60196 (+0xa41050, first instruction: mov [rsp+08h], rbx), which builds a kShow message with a 4-byte value.
    struct AddShowDataHook
    {
        using Fn = std::int64_t(void*, const RE::BSFixedString*, std::uint64_t, const std::uint32_t*);

        static std::int64_t Modified(void* queue, const RE::BSFixedString* name, std::uint64_t unk3, const std::uint32_t* data)
        {
            if (name) {
                const char*            c = name->c_str();
                const std::string_view n = c ? c : "";
                REX::INFO("ui message {} show with data", n);
                if (n == "GalaxyStarMapMenu" && MapHoldBlocked()) {
                    REX::INFO("ui message GalaxyStarMapMenu show with data dropped: Tab held since a menu closed");
                    return 0;
                }
            }
            return Original(queue, name, unk3, data);
        }

        inline static REL::TEntryHook<Fn, 5> Original{
            REL::EntryPoint<Fn, 5>{
                REL::ID(60196),
                SFSE::RUNTIME_SF_1_16_244,
                { 0x48, 0x89, 0x5C, 0x24, 0x08 }
            },
            &Modified
        };
    };

    [[nodiscard]] bool InstallAddMessageHook()
    {
        if (const auto res = REL::InstallEntryHooks(AddMessageHook::Original); !res) {
            REX::WARN("ui message hook (ID {}): {}, no hook", res.error().site.id(), res.error().reason);
            return false;
        }
        REX::INFO("ui message hook installed (ID {})", RE::ID::UIMessageQueue::AddMessage.id());
        return true;
    }

    [[nodiscard]] bool InstallShowDataHook()
    {
        if (const auto res = REL::InstallEntryHooks(AddShowDataHook::Original); !res) {
            REX::WARN("show-with-data hook (ID {}): {}, no hook", res.error().site.id(), res.error().reason);
            return false;
        }
        REX::INFO("show-with-data hook installed (ID 60196)");
        return true;
    }

    // Own quick keys ([Keys], virtual key codes; the game's Quick-* bindings are unbound). The game's own
    // quick keys open the data menu directly and hidden (no queue message, log 16:25): black/navy
    // frames. Here the key only asks for the data menu like Tab; the data menu SWF then picks the sub menu itself
    // (TerminalBridgeQuick, the same event as a click) and closes straight into the game when the sub menu closes.
    // Only reads the key state.
    std::atomic<std::int64_t> g_quickAtMs{ -100000 };
    constexpr const char*     kQuickNames[] = { "", "Missions", "Inventory", "Ship", "Skills", "Powers" };
    constexpr const char*     kQuickMenus[] = { "", "BSMissionMenu", "InventoryMenu", "SpaceshipEditorMenu", "SkillsMenu", "PowersMenu" };
    // the data menu of a quick key is only a way through: the cover stays up from its start until the
    // sub menu is there (video 05-52-55: the data menu showed while it switched): g_quickSession

    void QuickKeyTick()
    {
        const auto& cfg = GetConfig();
        const auto& keys = cfg.quickKeys;
        static bool down[6]{};
        int         pressed = 0;
        // Missions key with a hold: the game keeps its own Quick-Missions binding on [Keys] iMissionsNative (hold = pick
        // the active mission). A short press is ours (decided on release); once the key has been
        // down for iMissionsHoldMs the native key is pressed for the game and released with ours.
        static std::int64_t missionsDownAt = 0;
        static bool         missionsPending = false;
        static bool         missionsNativeDown = false;
        const int           holdMs = cfg.missionsHoldMs;
        const int           nativeKey = cfg.missionsNative;
        auto                sendNative = [&](bool isDown) {
            INPUT in{};
            in.type = INPUT_KEYBOARD;
            in.ki.wVk = static_cast<WORD>(nativeKey);
            in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(static_cast<UINT>(nativeKey), MAPVK_VK_TO_VSC));
            in.ki.dwFlags = KEYEVENTF_SCANCODE | (isDown ? 0 : KEYEVENTF_KEYUP);
            SendInput(1, &in, sizeof(in));
        };
        for (int i = 1; i < 6; ++i) {
            const bool d = keys[i] > 0 && keys[i] < 256 && (GetAsyncKeyState(keys[i]) & 0x8000) != 0;
            if (i == 1 && holdMs > 0 && nativeKey > 0 && nativeKey < 256) {
                bool missionsOpen = false;
                {
                    std::scoped_lock lock(g_openMenusMutex);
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
            std::scoped_lock lock(g_openMenusMutex);
            subOpen = g_openMenus.contains(kQuickMenus[pressed]);
        }
        if (subOpen && SteadyMs() - g_subOpenMs.load() < cfg.closeBlockMs) {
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
        if (OtherMenuOpen()) {
            return;
        }
        if (pressed == 3) {
            // ship: full screen menu, no terminal - ask for it directly like the game does for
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

    // heartbeat: the held MissionBoard hide goes on once the addon has faded the terminal out
    void FadeTick()
    {
        std::optional<PendingMessage> go;
        {
            std::scoped_lock lock(g_msgMutex);
            if (!g_fadeHide) {
                return;
            }
            const auto ms = SteadyMs() - g_fadeSinceMs.load();
            const bool done = g_fadeDone.load();
            if (!done && ms < GetConfig().fadeCloseMaxMs) {
                return;
            }
            go = g_fadeHide;
            g_fadeHide.reset();
            g_fadeAsk.store(false);
            REX::INFO("MissionBoard hide given back after {} ms ({})", ms, done ? "faded" : "time-out");
        }
        t_flushing = true;
        const REX::TScopeExit clearFlushing{ [] { t_flushing = false; } };
        AddMessageHook::Original(go->queue, go->name, go->type);
    }

    // every frame, see InstallPostAdvanceHeartbeat
    class Heartbeat final : public SFSE::ITaskDelegate
    {
    public:
        void Destroy() override {}  // static, never freed
        void Run() override
        {
            MovieTick();
            QuickKeyTick();
            FadeTick();
            FitContentTick();
            CursorCoverTick();
            AddonTick();
        }

        static void CursorCoverTick()
        {
            {
                PendingCoverAction pending;
                {
                    std::scoped_lock lock(g_coverActionMutex);
                    pending = std::exchange(g_pendingCoverAction, PendingCoverAction{});
                }
                if (pending.screenColors) {
                    CoverScreen(*pending.screenColors);
                }
                if (pending.flatScreen && g_coverShown.load() && !g_frameSession.load()) {
                    CoverFrame(false);
                    REX::INFO("cover: flat screen at once for {} (target known)", pending.flatMenu);
                }
            }
            if (const auto t = g_deferScreenAtMs.load(); t != 0 && SteadyMs() >= t) {
                g_deferScreenAtMs.store(0);
                if (g_coverShown.load() && !g_frameSession.load()) {
                    CoverFrame(false);  // not the status page: the flat screen as before
                }
            }
            // terminalcover.swf (in HUDMessagesMenu and CursorMenu) draws the terminal: frame and an empty screen
            auto& hosts = CoverHosts();
            for (auto& h : hosts) {
                const RE::Scaleform::GFx::Value dim(static_cast<double>(g_liveDim));
                if (h.prepared || !CoverCall(h, "TerminalCoverDim", dim)) {
                    continue;
                }
                h.prepared = true;
                REX::INFO("cover ready in {}", h.tag);
                if (&h == &hosts[1] && !h.staged) {
                    // the CursorMenu's root follows the mouse and is moved by the input, not in step with
                    // the cover's own placement: with the mouse moving the whole terminal image jumped
                    // back and forth (video 19-56-25, 25.7 s). The layer goes to the stage instead.
                    const RE::Scaleform::GFx::Value on(true);
                    h.staged = CoverCall(h, "TerminalCoverStage", on);
                    REX::INFO("cover layer of {} moved to the stage: {}", h.tag, h.staged);
                }
            }
            if (!g_coverShown.load()) {
                return;
            }
            // inventory / skills: their SWF says when its own first picture is up (black cover gone)
            if (const auto subName = GetCoverSubName(); !subName.empty()) {
                if (auto* ui = RE::UI::GetSingleton()) {
                    const auto sub = ui->GetMenu(RE::BSFixedString(subName.c_str()));
                    if (sub && sub->uiMovie && sub->menuObj.IsObject()) {
                        RE::Scaleform::GFx::Value ready;
                        if (sub->menuObj.Invoke("GridTermReady", &ready) && ready.IsBoolean() && ready.GetBoolean()) {
                            ClearCoverSubName();
                            CoverDone(sub->menuName.c_str());
                            return;
                        }
                    }
                }
            }
            if (!g_frameSession.load() && SteadyMs() >= g_coverUntilMs.load()) {
                REX::INFO("cursor cover timeout after {} ms", SteadyMs() - g_coverSinceMs.load());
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

    // TerminalBridgeDim() -> String: darken the live world around the terminal by this many percent
    class DimHandler final : public RE::Scaleform::GFx::FunctionHandler
    {
    public:
        void Call(const Params& p) override
        {
            ReturnString(p, std::to_string(g_liveDim));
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
            if (ok) {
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
            ReturnString(p, GetConfig().kioskTestMode ? "1" : "0");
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
                    CoverRequest(400);
                    // not for a quick key: its target is known (never the status page) and the open screen showed
                    // the data menu's content for ~80 ms (video 25.10. 08-27-15, frame with moon and ship)
                    if (g_coverShown.load() && !g_quickSession.load() && SteadyMs() - g_subShowAtMs.load() > 150) {
                        CoverFrame(true);  // frame only, the screen stays open (doll) until the target is known
                        g_deferScreenAtMs.store(SteadyMs() + 80);
                    }
                } else if (line.find("transient data menu (quick entry)") != std::string_view::npos) {
                    g_dmTransient.store(true);
                } else if (line.find("DM done") != std::string_view::npos) {
                    // data menu, powers or missions: the window layer is up
                    g_dmTransient.store(false);
                    if (g_quickSession.load()) {
                        REX::INFO("quick: cover stays until the sub menu is up");
                    } else if (!HasCoverSubName()) {
                        CoverDone("terminal menu done");
                    }
                }
            }
        }
    };

    // [Database] Headers=A;B in the ini: kiosk lists (by their header text) that open in the
    // database view (list + detail, search, compare). TerminalBridgeDbView(header) -> "1"/"0"
    [[nodiscard]] bool IsDbList(const std::string& header)
    {
        const std::string want = Lower(Trim(header));
        return !want.empty() && GetConfig().dbHeaders.contains(want);
    }

    // IMenu::OnMenuStackChanged (slot 0x0E on DataMenu primary vtable, RE::VTABLE::DataMenu[14] = ID 445429).
    // The UI calls it on each menu with the name of the topmost flag-0x100 menu and whether this menu is at or above
    // it; menus below it get +0xCD = 0 (not drawn). Putting the cursor cover up here hides the transition frames.
    struct DataMenuStackHook
    {
        using Fn = bool(RE::IMenu*, RE::BSFixedString*, bool);

        static bool Modified(RE::IMenu* self, RE::BSFixedString* top, bool isTop)
        {
            // the data menu is about to be hidden under a sub menu: from here on the screen would go black
            // until the sub menu draws - put the cursor menu cover up (every way into the data menu)
            // (only for the sub menus shown in the terminal - not the full screen ship menu etc.)
            if (!isTop && top && top->c_str() && *(reinterpret_cast<std::uint8_t*>(self) + 0xCD) != 0) {
                const std::string_view t = top->c_str();
                if (t == "InventoryMenu" || t == "SkillsMenu" || t == "PowersMenu" || t == "BSMissionMenu") {
                    CoverRequest(400);
                }
            }
            const bool result = Original()(self, top, isTop);
            RefreshShouldForceWorld();
            return result;
        }

        static REL::THookVFT<Fn>& Original()
        {
            (void)REL::FHookStore::GetSingleton();
            static REL::THookVFT<Fn> hook{ REL::EHookStep::None, RE::VTABLE::DataMenu[14], 0x0E, &Modified };
            return hook;
        }
    };

    void InstallDataMenuBelow()
    {
        if (!GetConfig().cursorCover) {
            return;
        }
        if (!InstallHooks<DataMenuStackHook>()) {
            REX::WARN("data menu below: could not install vtable hook");
            return;
        }
        REX::INFO("data menu hook installed (DataMenu vtable ID {}, slot 0x0E)", RE::VTABLE::DataMenu[14].id());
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
            if (inv && HasInventoryMod()) {
                menu->SetFlags(0x1000000u);
                REX::INFO("flags {} changed: +0x1000000 -> {:#010x}", menu->menuName.c_str(), menu->flags);
            }
        }
    }

    // menus whose window layer sits in the child ButtonBar_mc (sealed menu classes that
    // FFDec cannot rewrite): the bridge functions are attached there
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
        const auto& col = GetConfig().fitScreenColors;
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
    // scaled and moved into the terminal screen by the bridge, the cover shows only the frame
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
        std::optional<FitPending> pending;
        {
            std::scoped_lock lock(g_fitPendingMutex);
            pending = std::exchange(g_fitPending, std::nullopt);
        }
        if (!pending) {
            return;
        }
        auto*      ui = RE::UI::GetSingleton();
        const auto menu = ui ? ui->GetMenu(RE::BSFixedString(pending->name.c_str())) : RE::Scaleform::Ptr<RE::IMenu>{};
        if (!menu || !menu->uiMovie || !menu->menuObj.IsObject()) {
            return;
        }
        MovePromptsBottomRight(menu.get(), pending->k, pending->sw, pending->sh, pending->shiftMenu);
        FitScreenBackground(menu.get(), pending->shiftMenu);
    }

    void FitIntoTerminal(RE::IMenu* menu, bool prompts = false)
    {
        auto& o = menu->menuObj;
        if (!o.IsObject()) {
            return;
        }
        double                    sw = 1920.0, sh = 1080.0;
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
        const double shift = prompts && Is(menu->menuName, "AlmanacMenu") ? GetConfig().fitShiftX * k : 0.0;
        static_cast<void>(o.SetMember("x", RE::Scaleform::GFx::Value(220.0 / 1920.0 * sw + shift)));
        static_cast<void>(o.SetMember("y", RE::Scaleform::GFx::Value(110.0 / 1080.0 * sh)));
        if (Is(menu->menuName, "SkillsMenu")) {
            // Clip the 3324 px InspectPopup backdrop and offscreen SkillTab panels via DX12
            // hardware viewport scissor instead of AS3 scrollRect (which forces stencil masking
            // and crashes on missing DepthStencil_StencilTestLessEqual PSOs at +0x29D1225).
            SetScissorTarget(menu);
            if (!g_scissorHookInstalled.load(std::memory_order_relaxed)) {
                REX::WARN("SkillsMenu fitted without viewport scissor hook; backdrop will not be clipped");
            }
        }
        if (prompts) {
            // prompts + background are done in the heartbeat on the UI thread (FitContentTick)
            std::scoped_lock lock(g_fitPendingMutex);
            g_fitPending = FitPending{ menu->menuName.c_str(), k, sw, sh, shift / k };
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
        const bool fitInv = menu && Is(menu->menuName, "InventoryMenu") && !HasInventoryMod();
        const bool fitDb = menu && menu->menuName.c_str() && IsFitMenu(menu->menuName.c_str());
        // only with "Terminals + menus" (DataMenu in sAddonMenus): with "Terminals only" the data menu family stays vanilla (or
        // another inventory mod such as StarUI) - the frame stayed on the data menu after the fitted inventory closed (23.11.)
        if ((fitInv || fitDb) && GetConfig().vanillaInTerminal && IsAddonMenu(RE::BSFixedString("DataMenu"))) {
            bool dataOpen = false;
            {
                std::scoped_lock lock(g_openMenusMutex);
                // the database also comes from the star map: in the terminal there too
                dataOpen = g_openMenus.contains("DataMenu") || (fitDb && g_openMenus.contains("GalaxyStarMapMenu"));
            }
            if (dataOpen) {
                FitIntoTerminal(menu, fitDb);
            } else if (Is(menu->menuName, "SkillsMenu")) {
                ClearScissorTarget();
            }
        } else if (menu && Is(menu->menuName, "SkillsMenu")) {
            ClearScissorTarget();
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
            CoverAttach(menu, CoverHosts()[1], true);
        }
        if (menu && Is(menu->menuName, "HUDMessagesMenu")) {
            CoverAttach(menu, CoverHosts()[0], false);
        }
        if (menu && (Is(menu->menuName, "InventoryMenu") || (Is(menu->menuName, "SkillsMenu") && !IsFitMenu("SkillsMenu")) ||
                     (Is(menu->menuName, "BarterMenu") && BarterTerminalOn()) ||
                     (Is(menu->menuName, "ContainerMenu") && g_containerTerm.load()))) {
            SetCoverSubName(menu->menuName.c_str());
        }
        if (!menu || !(Is(menu->menuName, "GenesisTerminalMenu") || Is(menu->menuName, "MissionBoard") || Is(menu->menuName, "ResearchMenu") || IsChildHooked(menu->menuName))) {
            return;
        }
        if (!menu->uiMovie || !menu->uiMovie->asMovieRoot || !menu->menuObj.IsObject()) {
            return;
        }
        auto*                    root = menu->uiMovie->asMovieRoot.get();
        // DataMenu is a sealed class (FFDec cannot rewrite it): the window layer
        // sits in its child ButtonBar_mc (DataButtonBar, dynamic), attach there
        RE::Scaleform::GFx::Value host = menu->menuObj;
        // addon menus too: their vanilla class is sealed, ButtonBar_mc (dynamic) carries the functions for the addon
        if (IsChildHooked(menu->menuName) || IsAddonMenu(menu->menuName)) {
            RE::Scaleform::GFx::Value child;
            if (!menu->menuObj.GetMember("ButtonBar_mc", &child) || !child.IsObject()) {
                REX::WARN("DataMenu: ButtonBar_mc not found, no terminal layer");
                return;
            }
            host = child;
        }
        RE::Scaleform::GFx::Value fn;
        root->CreateFunction(&fn, new DimHandler());
        if (!host.SetMember("TerminalBridgeDim", fn)) {
            REX::WARN("could not attach TerminalBridgeDim");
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
        if (!GetConfig().movieOnMain) {  // old behaviour (on the loader thread) for A/B comparison
            ProcessMovie(menu);
            return;
        }
        std::scoped_lock lock(g_movieMutex);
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

    // ------------------------------------------------------- heartbeat around UI_AdvanceActiveMenus
    // SFSE permanent tasks run on BSJobs workers and overlap IMenu::AdvanceMovie, so the heartbeat
    // hooks the two UI_AdvanceActiveMenus calls inside UI_UpdateMenus (ID 99438 + 0x228 / + 0x2A1)
    // using REL::THook (chaining cleanly with OSFUI / InventoryMenuUIOverhaul).
    std::atomic_flag g_hbBusy = ATOMIC_FLAG_INIT;
    Heartbeat        g_heartbeat;
    bool             g_hbBefore = true;  // [Live] bHeartbeatBefore: tick before the menus' advance

    void HeartbeatSafe()
    {
        if (g_hbBusy.test_and_set()) {  // the other site is in it
            return;
        }
        const REX::TScopeExit clearBusy{ [] { g_hbBusy.clear(); } };
        try {
            g_heartbeat.Run();
        } catch (...) {
            static bool logged = false;
            if (!logged) {
                logged = true;
                REX::ERROR("heartbeat threw; it keeps running");
            }
        }
    }

    template <std::ptrdiff_t Offset>
    struct AdvanceHook
    {
        using Fn = void*(void*, void*, void*, void*);

        static void* Modified(void* a1, void* a2, void* a3, void* a4)
        {
            if (g_hbBefore) {
                HeartbeatSafe();
            }
            void* result = Original()(a1, a2, a3, a4);
            if (!g_hbBefore) {
                HeartbeatSafe();
            }
            RefreshShouldForceWorld();
            return result;
        }

        static REL::THook<Fn>& Original()
        {
            (void)REL::FHookStore::GetSingleton();
            static REL::THook<Fn> hook{ REL::EHookStep::None, REL::ID(99438), Offset, &Modified };
            return hook;
        }
    };

    [[nodiscard]] bool InstallPostAdvanceHeartbeat()
    {
        g_hbBefore = GetConfig().heartbeatBefore;
        if (!InstallHooks<AdvanceHook<0x228>, AdvanceHook<0x2A1>>()) {
            REX::ERROR("heartbeat: could not hook UI_UpdateMenus (ID 99438 +0x228/+0x2A1)");
            return false;
        }
        g_advanceHookInstalled.store(true, std::memory_order_release);
        REX::INFO("heartbeat: runs {} the menu advance (UI_UpdateMenus)", g_hbBefore ? "before" : "behind");
        return true;
    }

    void InitLiveWorld()
    {
        const auto& cfg = GetConfig();
        g_liveDim = cfg.liveDimAlpha;

        // only menus that sit in the terminal: a full screen menu would show the world around its edges
        const bool dataMenus = IsAddonMenu(RE::BSFixedString("DataMenu"));
        const bool barter = BarterTerminalOn();
        for (const auto& item : cfg.liveWorldMenusRaw) {
            const bool dataMenu = item == "DataMenu" || item == "BSMissionMenu" || item == "InventoryMenu" || item == "SkillsMenu" || item == "StatusMenu";
            if ((dataMenu && !dataMenus) || (item == "BarterMenu" && !barter)) {
                continue;
            }
            g_liveMenus.push_back(item);
        }

        RefreshShouldForceWorld();
        if (!InstallSubmitFrameHooks()) {
            REX::ERROR("live world: could not hook the MainSubmitFrame calls, no world behind the modal menus");
            return;
        }
        if (InstallMultiSceneRenderHooks()) {
            REX::INFO("live world: multi-scene temporal history isolation enabled");
        } else {
            REX::WARN("live world: could not install multi-scene history hooks (Menu3D previews may jitter)");
        }
        REX::INFO("live world: on ({} modal menus, darkened by {} %)", g_liveMenus.size(), g_liveDim);
    }

    void Start()
    {
        static_cast<void>(GetConfig());  // load TerminalBgBridge.ini once at startup
        const auto* menus = SFSE::GetMenuInterface();
        if (!menus) {
            throw std::runtime_error("SFSE menu interface is unavailable");
        }
        menus->Register(&OnMovieCreated);
        if (const auto* messaging = SFSE::GetMessagingInterface()) {
            messaging->RegisterListener([](SFSE::MessagingInterface::Message* msg) {
                if (msg && msg->type == SFSE::MessagingInterface::kPostDataLoad) {
                    g_hasInventoryMod.store(GetModuleHandleW(L"InventoryMenuUIOverhaul.dll") != nullptr, std::memory_order_relaxed);
                    g_hasSkillsMod.store(GetModuleHandleW(L"SkillsMenuBridge.dll") != nullptr, std::memory_order_relaxed);
                    g_postDataLoaded.store(true, std::memory_order_release);

                    const auto& cfg = GetConfig();
                    InitLiveWorld();
                    if (InstallMenuViewportScissorHook()) {
                        REX::INFO("terminal viewport scissor hook installed");
                    } else {
                        REX::WARN("terminal viewport scissor hook could not be installed");
                    }
                    InstallDataMenuBelow();
                    if (cfg.delayOpen) {
                        static_cast<void>(InstallAddMessageHook());
                        static_cast<void>(InstallShowDataHook());
                    }
                    // Keep Scaleform heartbeat strictly on the UI thread via UI_UpdateMenus; do not fall
                    // back to SFSE AddPermanentTask (BSJobs worker) unless explicitly opted in via bHeartbeatTask=1.
                    if (cfg.heartbeatTask) {
                        REX::WARN("heartbeat: bHeartbeatTask=1 requested; using SFSE permanent task (off UI thread)");
                        if (const auto* tasks = SFSE::GetTaskInterface()) {
                            tasks->AddPermanentTask(&g_heartbeat);
                        }
                    } else if (!InstallPostAdvanceHeartbeat()) {
                        REX::ERROR("heartbeat: disabled because UI_UpdateMenus hooks could not be installed");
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

// Kept for the other menu mods (Inventory Menu UI Overhaul, Skills Menu Redesign), which ask here for a picture of the world
// behind the menu: there are none any more, the answer is always 0 ("no picture")
extern "C" __declspec(dllexport) int TerminalBgCurrent(char* a_out, int a_cap)
{
    if (a_out && a_cap > 0) {
        a_out[0] = '\0';
    }
    return 0;
}

SFSE_PLUGIN_LOAD(const SFSE::LoadInterface* sfse)
{
    SFSE::Init(sfse, { .trampoline = true, .trampolineSize = 512 });  // 9 call hooks + 2 entry hooks (~192 bytes)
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
