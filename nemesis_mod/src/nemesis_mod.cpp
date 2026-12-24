// Leonida Nemesis v1.1 - Organic Nemesis System for GTA VI (by LucVoid)
// ViceHook .asi (C++17) + nemesis_core.dll (Rust C-ABI)
// Copyright (C) 2026 LucVoid. All Rights Reserved.

#include "natives.h"
#include "vh_compat.h"
#include "nemesis_api.h"
#include "leonida_ui.h"
#include "nemesis_models.h"
#include "nemesis_config.h"
#include "nemesis_core_bridge.h"
#include "nemesis_tactics.h"
#include "nemesis_ui_menu.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace {

using namespace nemesis;

static constexpr char kAuthorTag[]  = "by LucVoid";
static constexpr char kAuthorFull[] = "Leonida Nemesis v1.1 - by LucVoid";
static bool g_signatureValid = true;

constexpr uint64_t fnv1a64Const(const char* s) {
    uint64_t h = 14695981039346656037ull;
    for (size_t i = 0; s[i] != '\0'; ++i) {
        h ^= static_cast<uint64_t>(static_cast<unsigned char>(s[i]));
        h *= 1099511628211ull;
    }
    return h;
}

static constexpr uint64_t kExpectedTagHash  = fnv1a64Const(kAuthorTag);
static constexpr uint64_t kExpectedFullHash = fnv1a64Const(kAuthorFull);
static_assert(kExpectedTagHash == 0x2494C060BC6DF886ull, "LucVoid tag FNV-1a mismatch");

static uint64_t fnv1a64Runtime(const char* s) {
    uint64_t h = 14695981039346656037ull;
    for (const volatile unsigned char* p = reinterpret_cast<const volatile unsigned char*>(s); *p != 0; ++p) {
        h ^= static_cast<uint64_t>(*p);
        h *= 1099511628211ull;
    }
    return h;
}

static bool verifyAuthorIntegrity() {
    return fnv1a64Runtime(kAuthorTag) == kExpectedTagHash &&
           fnv1a64Runtime(kAuthorFull) == kExpectedFullHash;
}

// Estado Global Organizado
static HMODULE              g_selfModule = nullptr;
static NemesisConfig        g_cfg{};
static CoreBridge           g_core{};
static std::string          g_baseDir;
static std::string          g_statePath;
static std::string          g_rosterPath;
static std::string          g_honorPath;
static std::string          g_iniPath;

static std::vector<RivalProfile> g_rivals;
static std::vector<std::string>  g_newsFeed;
static uint64_t                  g_nextRivalId = 100;
static constexpr int             kMaxIllegalOpRivals = 3;

// Contadores de calor/abates por faccao e territorio
static int g_killsPolice = 0;
static int g_killsGangs[5] = {0, 0, 0, 0, 0};
static int g_killsShop = 0;
static int g_killsStreet = 0;
static int g_killsIllegalOp = 0;
static int g_killsMission = 0;

// Honra (-100..+100), Aliados e Lojas Bloqueadas
static int                   g_honor = 0;
static ULONGLONG             g_honorHudUntilMs = 0;
static std::vector<AllyNpc>  g_allies;
static std::vector<uint64_t> g_bannedShopModels;
static std::vector<Ped>      g_linkedChaseCops;

// Persistencia debounced na fiber principal (zero threads destacadas = zero CTD no hot-reload)
static bool      g_saveDirty = false;
static ULONGLONG g_saveDueMs = 0;

// UI & HUD
static leonida::NativePopupQueue    g_popups;
static leonida::VendettaIntroBanner g_vendettaBanner;
static ActiveOverheadBark           g_activeBark{};
static KnockoutChoiceState          g_koChoice{};

static bool                     g_menuOpen = false;
static int                      g_menuView = VIEW_MAIN;
static bool                     g_confirmReset = false;
static int                      g_mainSel = 0;
static int                      g_rosterSel = 0;
static int                      g_detailActionSel = 0;
static int                      g_feedScroll = 0;
static int                      g_settingsSel = 0;
static int                      g_sandboxSel = 0;
static int                      g_pendingAction = -1;
static std::vector<std::string> g_cachedRivalHistory;
static uint64_t                 g_cachedHistoryNpcId = 0;

// Controle (Xbox XInput + PlayStation DualSense via ViceHook getPadState)
static WORD      g_prevPadButtons = 0;
static ULONGLONG g_lastPadActionMs = 0;
static ULONGLONG g_lastPadNavMs = 0;

// Rival Ativo em Combate
static int              g_activeRivalIdx = -1;
static Ped              g_activePed{};
static int              g_activeMarker = -1;
static bool             g_activeFleeing = false;
static int              g_activeMaxHp = 220;
static ULONGLONG        g_activeFarSinceMs = 0;
static ULONGLONG        g_lastOpBossScanMs = 0;
static ULONGLONG        g_lastOpBossDefeatedMs = 0;
static Vector3          g_lastOpBossPos{};
static std::vector<Ped> g_escortPeds;

// Monitoramento Multi-Inimigo em Combate
struct WatchedCombatPed {
    Ped         ped{};
    uint64_t    modelKey = 0;
    int         category = CAT_STREET;
    int         territory = TERR_DOWNTOWN;
    std::string factionHint;
    ULONGLONG   taggedAtMs = 0;
};
static std::vector<WatchedCombatPed> g_watchedCombatPeds;
static std::vector<ProvokedNpcState> g_provokedNpcs;
static std::vector<PendingPoliceCall> g_pendingPoliceCalls;

static bool      g_pendingProvoke = false;
static bool      g_pendingDefuse  = false;
static bool      g_playerWasDead  = false;
static ULONGLONG g_lastAimProvokeMs = 0;
static ULONGLONG g_lastManualProvokeMs = 0;
static Ped       g_lastCountedKoPed{};
static ULONGLONG g_lastCountedKoMs = 0;

static ULONGLONG g_lastLogicTickMs = 0;
static ULONGLONG g_lastWorldScanMs = 0;
static ULONGLONG g_lastPoliceLinkScanMs = 0;
static ULONGLONG g_lastShopBanWarnMs = 0;
static ULONGLONG g_lastAllyAssistScanMs = 0;
static ULONGLONG g_lastPoliceAmbushMs = 0;
static ULONGLONG g_lastGangAmbushMs = 0;
static ULONGLONG g_lastOpAmbushMs = 0;
static ULONGLONG g_lastCivilAmbushMs = 0;
static ULONGLONG g_nextAmbushJitterMs = 0;
static int       g_lastDecayClockHours = -1;
static ULONGLONG g_lastDecayRealMs = 0;

// PRNG leve (xorshift64*)
static uint64_t g_rngState = 0x9E3779B97F4A7C15ull;
static uint64_t nextRand64() {
    uint64_t x = g_rngState ^ (GetTickCount64() * 0x2545F4914F6CDD1Dull);
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    g_rngState = x ? x : 0x9E3779B97F4A7C15ull;
    return g_rngState * 0x2545F4914F6CDD1Dull;
}
static float randFloat(float lo, float hi) {
    double u = static_cast<double>(nextRand64() >> 11) * (1.0 / 9007199254740992.0);
    return lo + static_cast<float>(u) * (hi - lo);
}

static const char* tr(const char* pt, const char* en, const char* es, const char* fr, const char* de) {
    return trLang(g_cfg.language, pt, en, es, fr, de);
}

static void pushToast(const char* tag, const std::string& title, const std::string& body,
                      uint32_t accent = leonida::kColNemesisHostile, ULONGLONG ms = 3200,
                      bool important = true) {
    if (g_cfg.notifyLevel <= 0) return;
    if (g_cfg.notifyLevel == 1 && !important) return;
    g_popups.push(tag ? tag : "NEMESIS", title, body, accent, ms);
}

static void pushNews(const std::string& headline) {
    g_newsFeed.insert(g_newsFeed.begin(), headline);
    if (g_newsFeed.size() > 30) g_newsFeed.resize(30);
}

static void setOverheadBark(Ped ped, const std::string& text, uint32_t accent, ULONGLONG durationMs = 3400) {
    g_activeBark.ped = ped;
    g_activeBark.line = text;
    g_activeBark.accent = accent;
    g_activeBark.expiresAtMs = GetTickCount64() + durationMs;
}

static bool isPlayerProtectedByInteriorOrMission(Ped me) {
    if (g_cfg.interiorSafety && nativeExists(0xA89B909E4BE89767ull)) {
        if (INTERIOR::GET_INTERIOR_FROM_ENTITY(me) != 0) return true;
    }
    if (g_cfg.missionProtection && leonida::isStoryMissionActive()) {
        return true;
    }
    return false;
}

static uint64_t getEntityModel64(Entity e) {
    if (!e.valid() || !ENTITY::DOES_ENTITY_EXIST(e)) return 0;
    return vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, e);
}

static std::string getModuleDir(HMODULE mod) {
    char buf[MAX_PATH] = {};
    DWORD len = GetModuleFileNameA(mod, buf, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return ".";
    std::string s(buf, len);
    size_t pos = s.find_last_of("\\/");
    return (pos == std::string::npos) ? "." : s.substr(0, pos);
}

// ---- Persistencia Segura (Sem Threads Destacadas) -------------------------

static void writeHonorDisk() {
    if (g_honorPath.empty()) return;
    std::ofstream f(g_honorPath, std::ios::trunc);
    if (!f) return;
    f << "honor=" << g_honor << "\n";
    for (uint64_t mk : g_bannedShopModels) {
        f << "banned_shop=" << mk << "\n";
    }
}

static void loadHonorDisk() {
    if (g_honorPath.empty()) return;
    std::ifstream f(g_honorPath);
    if (!f) return;
    g_bannedShopModels.clear();
    std::string line;
    while (std::getline(f, line)) {
        if (line.rfind("honor=", 0) == 0) {
            g_honor = clampInt(std::atoi(line.c_str() + 6), -100, 100);
        } else if (line.rfind("banned_shop=", 0) == 0) {
            uint64_t mk = std::strtoull(line.c_str() + 12, nullptr, 10);
            if (mk != 0) g_bannedShopModels.push_back(mk);
        }
    }
}

static void writeRosterDisk() {
    if (g_rosterPath.empty()) return;
    std::ostringstream out;
    out << "CFG|" << (g_cfg.presetFull ? 1 : 0) << "|" << (g_cfg.nameCard ? 1 : 0) << "|"
        << (g_cfg.autoAmbushes ? 1 : 0) << "|" << (g_cfg.policeNemesis ? 1 : 0) << "|"
        << (g_cfg.opsAndMissions ? 1 : 0) << "|" << (g_cfg.shopsAndStreet ? 1 : 0) << "|"
        << (g_cfg.combatMorale ? 1 : 0) << "|" << g_cfg.language << "|"
        << (g_cfg.provokeEnabled ? 1 : 0) << "|" << (g_cfg.worldPrompts3d ? 1 : 0) << "\n";
    out << "COUNTERS|" << g_killsPolice << "|"
        << g_killsGangs[0] << "|" << g_killsGangs[1] << "|" << g_killsGangs[2] << "|"
        << g_killsGangs[3] << "|" << g_killsGangs[4] << "|"
        << g_killsShop << "|" << g_killsStreet << "|"
        << g_killsIllegalOp << "|" << g_killsMission << "\n";
    for (const auto& r : g_rivals) {
        out << "RIVAL|" << r.id << "|" << r.category << "|" << r.territory << "|"
            << r.name << "|" << r.faction << "|"
            << r.modelKey << "|" << r.weaponKey << "|"
            << r.rank << "|" << r.revenge << "|"
            << r.encounters << "|" << r.scars << "|" << r.killsOnPlayer << "|"
            << r.temperament << "|" << r.lastCause << "|"
            << r.traitFlags << "|" << r.status << "\n";
    }
    for (const auto& n : g_newsFeed) {
        out << "NEWS|" << n << "\n";
    }
    std::ofstream f(g_rosterPath, std::ios::trunc);
    if (f) f << out.str();
}

static void flushAllSavesNow() {
    g_saveDirty = false;
    writeRosterDisk();
    writeHonorDisk();
    g_core.saveState(g_statePath);
}

static void requestSave(bool immediate = false) {
    if (immediate) {
        flushAllSavesNow();
        return;
    }
    g_saveDirty = true;
    g_saveDueMs = GetTickCount64() + 1200;
}

static void tickDebouncedSave(ULONGLONG now) {
    if (g_saveDirty && now >= g_saveDueMs) {
        flushAllSavesNow();
    }
}

static void enforceIllegalOpCap() {
    std::vector<int> opIdxs;
    for (int i = 0; i < static_cast<int>(g_rivals.size()); ++i) {
        if (g_rivals[i].category == CAT_ILLEGAL_OP && g_rivals[i].status != STATUS_DEAD) {
            opIdxs.push_back(i);
        }
    }
    while (static_cast<int>(opIdxs.size()) > kMaxIllegalOpRivals) {
        int worstPos = 0;
        for (int k = 1; k < static_cast<int>(opIdxs.size()); ++k) {
            const auto& a = g_rivals[opIdxs[k]];
            const auto& b = g_rivals[opIdxs[worstPos]];
            if ((a.rank * 20 + a.revenge) < (b.rank * 20 + b.revenge)) worstPos = k;
        }
        g_rivals.erase(g_rivals.begin() + opIdxs[worstPos]);
        opIdxs.clear();
        for (int i = 0; i < static_cast<int>(g_rivals.size()); ++i) {
            if (g_rivals[i].category == CAT_ILLEGAL_OP && g_rivals[i].status != STATUS_DEAD) {
                opIdxs.push_back(i);
            }
        }
    }
}

static void initCleanRosterState() {
    g_rivals.clear();
    g_newsFeed.clear();
    g_nextRivalId = 100;
    g_killsPolice = 0;
    for (int i = 0; i < 5; ++i) g_killsGangs[i] = 0;
    g_killsShop = 0;
    g_killsStreet = 0;
    g_killsIllegalOp = 0;
    g_killsMission = 0;

    pushNews(tr(
        "[LEONIDA] Sistema Nemesis v1.1 ativo — dossie organico iniciado.",
        "[LEONIDA] Nemesis System v1.1 active — organic dossier started.",
        "[LEONIDA] Sistema Nemesis v1.1 activo — dossier organico iniciado.",
        "[LEONIDA] Systeme Nemesis v1.1 actif — dossier organique lance.",
        "[LEONIDA] Nemesis-System v1.1 aktiv — organisches Dossier gestartet."
    ));
}

static void populateDemoRivals() {
    g_rivals.clear();
    struct DemoSeed {
        uint64_t id; int cat; int terr; int temp;
        const char* name; const char* fac; uint64_t model; uint32_t weap; int rank; int rev;
    };
    static const DemoSeed kDemo[5] = {
        {101, CAT_GANG,       TERR_VICE_BEACH,    TEMP_COLD,       "Salvadore Cruz",  "Italian Mafia",    kModelMafia0,       kWeaponSmg,     2, 45},
        {102, CAT_GANG,       TERR_DOWNTOWN,      TEMP_AGGRESSIVE, "Victor Navarro",  "Kingfishers",      kModelKingfishersL, kWeaponShotgun, 2, 40},
        {103, CAT_GANG,       TERR_PORT_GELLHORN, TEMP_LOYAL,      "Diego Mendoza",   "M7 Mara",          kModelM7MaraL,      kWeaponRifle,   3, 50},
        {104, CAT_ILLEGAL_OP, TERR_KEYS,          TEMP_COLD,       "Irmao Guardia",   "Irmaos Guardia",   kModelGuardiaL,     kWeaponSmg,     2, 35},
        {105, CAT_POLICE,     TERR_DOWNTOWN,      TEMP_AGGRESSIVE, "Sargento Vance",  "VCPD Tatica",      kModelCopFemale,    kWeaponShotgun, 2, 40}
    };
    int limit = clampInt(g_cfg.maxActiveNemeses, 3, 5);
    for (int i = 0; i < limit; ++i) {
        RivalProfile r{};
        r.id          = kDemo[i].id;
        r.category    = kDemo[i].cat;
        r.territory   = kDemo[i].terr;
        r.temperament = kDemo[i].temp;
        r.name        = kDemo[i].name;
        r.faction     = kDemo[i].fac;
        r.modelKey    = kDemo[i].model;
        r.weaponKey   = kDemo[i].weap;
        r.rank        = kDemo[i].rank;
        r.revenge     = kDemo[i].rev;
        g_rivals.push_back(r);
        g_core.syncRival(r, rankLabelLang(g_cfg.language, r.category, r.rank));
    }
    g_nextRivalId = 200;
    pushNews(tr("[SANDBOX] Elenco demonstrativo carregado no dossie.",
                "[SANDBOX] Demo rival roster loaded into dossier.",
                "[SANDBOX] Elenco demostrativo cargado en el dossier.",
                "[SANDBOX] Rivaux de demonstration charges.",
                "[SANDBOX] Demo-Rivalen ins Dossier geladen."));
    requestSave(true);
}

static bool loadRosterDisk() {
    if (g_rosterPath.empty()) return false;
    std::ifstream in(g_rosterPath);
    if (!in) return false;

    std::vector<RivalProfile> loaded;
    std::vector<std::string> loadedNews;
    std::string line;
    uint64_t maxId = 99;
    bool hadAnyContent = false;

    while (std::getline(in, line)) {
        if (line.empty()) continue;
        hadAnyContent = true;
        if (line.rfind("NEWS|", 0) == 0) {
            loadedNews.push_back(line.substr(5));
            continue;
        }
        std::vector<std::string> p;
        std::stringstream ss(line);
        std::string item;
        while (std::getline(ss, item, '|')) p.push_back(item);
        if (p.empty()) continue;
        try {
            if (p[0] == "CFG" && p.size() >= 8) {
                g_cfg.presetFull     = (std::stoi(p[1]) != 0);
                g_cfg.nameCard       = (std::stoi(p[2]) != 0);
                g_cfg.autoAmbushes   = (std::stoi(p[3]) != 0);
                g_cfg.policeNemesis  = (std::stoi(p[4]) != 0);
                g_cfg.opsAndMissions = (std::stoi(p[5]) != 0);
                g_cfg.shopsAndStreet = (std::stoi(p[6]) != 0);
                g_cfg.combatMorale   = (std::stoi(p[7]) != 0);
                if (p.size() >= 9) {
                    int lang = std::stoi(p[8]);
                    if (lang >= 0 && lang < LANG_COUNT) g_cfg.language = lang;
                }
                if (p.size() >= 10) g_cfg.provokeEnabled = (std::stoi(p[9]) != 0);
                if (p.size() >= 11) g_cfg.worldPrompts3d = (std::stoi(p[10]) != 0);
            } else if (p[0] == "COUNTERS" && p.size() >= 9) {
                g_killsPolice = std::stoi(p[1]);
                for (int i = 0; i < 5; ++i) g_killsGangs[i] = std::stoi(p[2 + i]);
                g_killsShop = std::stoi(p[7]);
                g_killsStreet = std::stoi(p[8]);
                if (p.size() >= 11) {
                    g_killsIllegalOp = std::stoi(p[9]);
                    g_killsMission   = std::stoi(p[10]);
                }
            } else if (p[0] == "RIVAL" && p.size() >= 13) {
                RivalProfile r{};
                r.id            = std::stoull(p[1]);
                r.category      = std::stoi(p[2]);
                r.territory     = std::stoi(p[3]);
                r.name          = p[4];
                r.faction       = p[5];
                r.modelKey      = std::stoull(p[6]);
                r.weaponKey     = static_cast<uint32_t>(std::stoul(p[7]));
                r.rank          = clampInt(std::stoi(p[8]), 1, 4);
                r.revenge       = clampInt(std::stoi(p[9]), 0, 100);
                r.encounters    = std::stoi(p[10]);
                r.scars         = std::stoi(p[11]);
                r.killsOnPlayer = std::stoi(p[12]);
                r.temperament   = (p.size() >= 14) ? std::stoi(p[13]) : static_cast<int>(r.id % 4);
                r.lastCause     = (p.size() >= 15) ? std::stoi(p[14]) : CAUSE_NONE;
                r.traitFlags    = (p.size() >= 16) ? static_cast<uint32_t>(std::stoul(p[15])) : TRAIT_NONE;
                r.status        = (p.size() >= 17) ? std::stoi(p[16]) : STATUS_ACTIVE;
                if (r.id > maxId) maxId = r.id;
                loaded.push_back(r);
            }
        } catch (...) {
        }
    }

    if (hadAnyContent) {
        g_rivals = std::move(loaded);
        g_nextRivalId = maxId + 1;
        enforceIllegalOpCap();
        if (!loadedNews.empty()) {
            g_newsFeed = std::move(loadedNews);
            if (g_newsFeed.size() > 30) g_newsFeed.resize(30);
        }
    }
    return hadAnyContent;
}

static bool loadNemesisCoreAndFiles() {
    HMODULE vhMod = GetModuleHandleA("ViceHook.dll");
    std::string vhDir  = vhMod ? getModuleDir(vhMod) : std::string();
    std::string modDir = getModuleDir(g_selfModule);
    std::string exeDir = getModuleDir(nullptr);
    std::string candidates[5] = { vhDir, modDir, exeDir + "\\mods", exeDir, ".\\mods" };

    g_baseDir = !vhDir.empty() ? vhDir : modDir;
    for (const auto& c : candidates) {
        if (c.empty()) continue;
        std::string testDll = c + "\\nemesis_core.dll";
        if (GetFileAttributesA(testDll.c_str()) != INVALID_FILE_ATTRIBUTES) {
            g_baseDir = c;
            break;
        }
    }

    std::string dllPath = g_baseDir + "\\nemesis_core.dll";
    g_statePath  = g_baseDir + "\\nemesis_state.json";
    g_rosterPath = g_baseDir + "\\nemesis_roster.txt";
    g_honorPath  = g_baseDir + "\\nemesis_honor.dat";
    g_iniPath    = g_baseDir + "\\nemesis_config.ini";

    // 1. Carrega INI primeiro (para respeitar organic_empty_start, menu_key_vk, max_active_nemeses)
    loadNemesisIniFile(g_iniPath, g_cfg);

    // 2. Carrega estado salvo (ou inicia limpo / demo conforme organic_empty_start)
    initCleanRosterState();
    bool hadSavedRoster = loadRosterDisk();
    loadHonorDisk();
    // Re-aplica INI por cima de toggles de INI (menu_key_vk, provoke_enabled, name_card, world_prompts_3d)
    loadNemesisIniFile(g_iniPath, g_cfg);

    // 3. Conecta nemesis_core.dll (Rust)
    g_core.dll = LoadLibraryA(dllPath.c_str());
    if (!g_core.dll) g_core.dll = LoadLibraryA("nemesis_core.dll");
    if (!g_core.dll) {
        logLine(("[NemesisMod] ERRO: nao foi possivel carregar nemesis_core.dll em " + dllPath).c_str());
        return false;
    }

    g_core.init                = reinterpret_cast<FnInit>(GetProcAddress(g_core.dll, "nemesis_init"));
    g_core.push_event_json     = reinterpret_cast<FnPushEventJson>(GetProcAddress(g_core.dll, "nemesis_push_event_json"));
    g_core.register_npc        = reinterpret_cast<FnRegisterNpc>(GetProcAddress(g_core.dll, "nemesis_register_npc"));
    g_core.get_npc_json        = reinterpret_cast<FnGetNpcJson>(GetProcAddress(g_core.dll, "nemesis_get_npc_json"));
    g_core.decay               = reinterpret_cast<FnDecay>(GetProcAddress(g_core.dll, "nemesis_decay"));
    g_core.next_encounter_json = reinterpret_cast<FnNextEncounter>(GetProcAddress(g_core.dll, "nemesis_next_encounter_json"));
    g_core.save                = reinterpret_cast<FnSave>(GetProcAddress(g_core.dll, "nemesis_save"));
    g_core.load                = reinterpret_cast<FnLoad>(GetProcAddress(g_core.dll, "nemesis_load"));
    g_core.free_string         = reinterpret_cast<FnFreeString>(GetProcAddress(g_core.dll, "nemesis_free_string"));
    g_core.shutdown            = reinterpret_cast<FnShutdown>(GetProcAddress(g_core.dll, "nemesis_shutdown"));

    if (!g_core.init || !g_core.push_event_json || !g_core.next_encounter_json ||
        !g_core.save || !g_core.free_string || !g_core.shutdown) {
        logLine("[NemesisMod] ERRO: exports C-ABI essenciais ausentes em nemesis_core.dll");
        return false;
    }

    g_core.engine = g_core.init(20261223ull);
    if (!g_core.engine) {
        logLine("[NemesisMod] ERRO: nemesis_init retornou null");
        return false;
    }

    if (g_core.load && GetFileAttributesA(g_statePath.c_str()) != INVALID_FILE_ATTRIBUTES) {
        char* res = g_core.load(g_core.engine, g_statePath.c_str());
        if (res) {
            logLine(("[NemesisMod] Core carregado: " + std::string(res)).c_str());
            g_core.free_string(res);
        }
    }

    if (!hadSavedRoster && !g_cfg.organicEmptyStart) {
        populateDemoRivals();
    } else {
        for (const auto& r : g_rivals) {
            g_core.syncRival(r, rankLabelLang(g_cfg.language, r.category, r.rank));
        }
    }

    logLine(("[NemesisMod] v1.1 conectado ao nemesis_core.dll em " + g_baseDir).c_str());
    return true;
}

// ---- Classificacao Estrita por Modelo Real ---------------------------------

static void classifyModel(uint64_t modelKey, bool isMissionEnt, int /*wantedLevel*/, int currentTerr,
                          int& outCategory, int& outTerritory, std::string& outFaction) {
    outTerritory = currentTerr;
    outFaction.clear();

    if (modelKey == kModelKolt0 || modelKey == kModelKoltG || modelKey == kModelKoltL) {
        outCategory = CAT_ILLEGAL_OP; outFaction = "Kolt e Associados"; return;
    }
    if (modelKey == kModelGuardia0 || modelKey == kModelGuardiaG || modelKey == kModelGuardiaL) {
        outCategory = CAT_ILLEGAL_OP; outFaction = "Irmaos Guardia"; return;
    }
    if (modelKey == kModelCashCity || modelKey == kModelFap0 || modelKey == kModelFap1 || modelKey == kModelFap2) {
        outCategory = CAT_ILLEGAL_OP; outFaction = "PTT Youngin$"; return;
    }
    if (modelKey == kModelCmpCcart0 || modelKey == kModelCmpCcartG ||
        modelKey == kModelCmpChop0  || modelKey == kModelCmpChopG  ||
        modelKey == kModelCmpCmush0 || modelKey == kModelCmpCmushG ||
        modelKey == kModelCmpDrgkpG || modelKey == kModelCmpEctsy0 ||
        modelKey == kModelCmpGrlab0 || modelKey == kModelCmpIndwg0 ||
        modelKey == kModelCmpIndwgG || modelKey == kModelCmpNarbr0 ||
        modelKey == kModelCmpWpnex0 || modelKey == kModelCmpWpnexG ||
        modelKey == kModelCartel    || modelKey == kModelFinalChap0 ||
        modelKey == kModelFinalChapG || modelKey == kModelFinalChapL ||
        modelKey == kModelFroBarbw  || modelKey == kModelFroCigar  ||
        modelKey == kModelFroExotc  || modelKey == kModelFroGasme) {
        outCategory = CAT_ILLEGAL_OP; outFaction = "Submundo de Leonida"; return;
    }
    if (modelKey == kModelCsDirtyCop1 || modelKey == kModelCsDirtyCop2 ||
        modelKey == kModelCsRacer1    || modelKey == kModelCsRacer2    ||
        modelKey == kModelCsS4sArt1   || modelKey == kModelCsTomasC0   ||
        modelKey == kModelMissionAble) {
        outCategory = CAT_MISSION; outFaction = "Missao de Historia"; return;
    }
    if (modelKey == kModelCopMale || modelKey == kModelCopFemale || modelKey == kModelCopBike ||
        modelKey == kModelDirtyCop0 || modelKey == kModelDirtyCop1 ||
        modelKey == kModelSwatLight || modelKey == kModelSwatHeavy) {
        outCategory = CAT_POLICE; outFaction = "VCPD"; return;
    }
    if (modelKey == kModelMafia0 || modelKey == kModelMafia1 || modelKey == kModelMafia2) {
        outCategory = isMissionEnt ? CAT_ILLEGAL_OP : CAT_GANG; outTerritory = TERR_VICE_BEACH; outFaction = "Italian Mafia"; return;
    }
    if (modelKey == kModelKingfishersL || modelKey == kModelKingfishers0 || modelKey == kModelKingfishersG) {
        outCategory = isMissionEnt ? CAT_ILLEGAL_OP : CAT_GANG; outTerritory = TERR_DOWNTOWN; outFaction = "Kingfishers"; return;
    }
    if (modelKey == kModelM7MaraL || modelKey == kModelM7Mara0 || modelKey == kModelM7Mara1 || modelKey == kModelM7MaraG) {
        outCategory = isMissionEnt ? CAT_ILLEGAL_OP : CAT_GANG; outTerritory = TERR_PORT_GELLHORN; outFaction = "M7 Mara"; return;
    }
    if (modelKey == kModelPolillaL || modelKey == kModelPolilla0 || modelKey == kModelPolilla1 ||
        modelKey == kModelPolilla2 || modelKey == kModelPolillaG) {
        outCategory = isMissionEnt ? CAT_ILLEGAL_OP : CAT_GANG; outTerritory = TERR_GRASSRIVERS; outFaction = "Polilla Negra"; return;
    }
    if (modelKey == kModelSan4SanL || modelKey == kModelSan4San0 || modelKey == kModelSan4SanCooks ||
        modelKey == kModelSan4SanG || modelKey == kModelSan4SanF) {
        outCategory = isMissionEnt ? CAT_ILLEGAL_OP : CAT_GANG; outTerritory = TERR_KEYS; outFaction = "San4San"; return;
    }
    if (modelKey == kModelAmmuCity || modelKey == kModelAmmuRural || modelKey == kModelGasStation ||
        modelKey == kModelPawnShop || modelKey == kModelClothingShop || modelKey == kModelJewelryShop ||
        modelKey == kModelBurgerShot || modelKey == kModelBankTeller || modelKey == kModelBouncerHigh ||
        modelKey == kModelPrivSecHigh || modelKey == kModelPentSec) {
        outCategory = CAT_SHOP; outFaction = "Lojas & Seguranca"; return;
    }
    if (isMissionEnt) {
        outCategory = CAT_MISSION;
        outFaction = std::string("Missao (") + territoryName(currentTerr) + ")";
        return;
    }
    outCategory = CAT_STREET;
    outFaction = std::string("Rua (") + territoryName(currentTerr) + ")";
}

static bool isIllegalOpLeaderModel(uint64_t mk) {
    return mk == kModelKoltL || mk == kModelGuardiaL || mk == kModelFinalChapL ||
           mk == kModelKingfishersL || mk == kModelM7MaraL || mk == kModelSan4SanL ||
           mk == kModelPolillaL || mk == kModelCartel || mk == kModelCashCity;
}

static bool isStoryCutsceneModel(uint64_t mk) {
    return mk == kModelCsDirtyCop1 || mk == kModelCsDirtyCop2 ||
           mk == kModelCsRacer1    || mk == kModelCsRacer2    ||
           mk == kModelCsS4sArt1   || mk == kModelCsTomasC0   ||
           mk == kModelMissionAble;
}

static bool isPedArmedOrHostileToPlayer(Ped cand, Ped me) {
    if (nativeExists(0xF5C1568E3496F097ull) && WEAPON::IS_PED_ARMED(cand, 7) != FALSE) return true;
    if (nativeExists(0x32F80E5ECB9E97D7ull) && PED::IS_PED_SHOOTING(cand) != FALSE) return true;
    if (nativeExists(0x9959D871B7A60E03ull) && (PED::IS_PED_IN_COMBAT(cand, me) != FALSE || PED::IS_PED_IN_COMBAT(cand, Ped{}) != FALSE)) return true;
    if (nativeExists(0xF1508EDE145A52C5ull)) {
        Hash rel = PED::GET_RELATIONSHIP_BETWEEN_PEDS(cand, me);
        if (rel >= 4u && rel <= 5u) return true;
    }
    return false;
}

static bool findClosestPedAny(const Vector3& pos, float radius, Ped me, Ped& outPed) {
    outPed = Ped{};
    if (!nativeExists(0x58807E9B3CC54789ull)) return false;
    Ped cand{};
    if (PED::GET_CLOSEST_PED(pos, radius, TRUE, TRUE, reinterpret_cast<uint64_t>(&cand), FALSE, FALSE, FALSE, FALSE) &&
        cand.valid() && ENTITY::DOES_ENTITY_EXIST(cand) && cand != me && !isPedDefeated(cand)) {
        outPed = cand;
        return true;
    }
    cand = Ped{};
    if (PED::GET_CLOSEST_PED(pos, radius, FALSE, TRUE, reinterpret_cast<uint64_t>(&cand), FALSE, FALSE, FALSE, FALSE) &&
        cand.valid() && ENTITY::DOES_ENTITY_EXIST(cand) && cand != me && !isPedDefeated(cand)) {
        outPed = cand;
        return true;
    }
    cand = Ped{};
    if (PED::GET_CLOSEST_PED(pos, radius, TRUE, TRUE, reinterpret_cast<uint64_t>(&cand), FALSE, TRUE, -1, 0) &&
        cand.valid() && ENTITY::DOES_ENTITY_EXIST(cand) && cand != me && !isPedDefeated(cand)) {
        outPed = cand;
        return true;
    }
    return false;
}

// Reconhece guardas de Operacoes Ilegais por modelo conhecido OU por estar armado/hostil/em combate (independente da flag mission_entity)
static bool isIllegalOpCandidate(Ped cand, Ped me, uint64_t mk, int curTerr, int wanted,
                                 int& outTerr, std::string& outFac, bool& outIsKnownOpModel) {
    outIsKnownOpModel = false;
    if (mk == 0 || isStoryCutsceneModel(mk)) return false;
    bool isMissionEnt = isMissionEntitySafe(cand);
    int cat = CAT_STREET;
    classifyModel(mk, isMissionEnt, wanted, curTerr, cat, outTerr, outFac);
    if (cat == CAT_ILLEGAL_OP) {
        outIsKnownOpModel = true;
        return true;
    }
    if (cat == CAT_POLICE || cat == CAT_SHOP) return false;
    if (isPedArmedOrHostileToPlayer(cand, me)) {
        if (cat != CAT_GANG) {
            outTerr = curTerr;
            outFac = std::string("Operacao Ilegal (") + territoryName(curTerr) + ")";
        }
        return true;
    }
    return false;
}

// Protege NPCs desarmados/cutscene da historia, mas libera qualquer guarda armado ou inimigo hostil de Operacao Ilegal
static bool isProtectedStoryPed(Entity e, int curTerr, int wanted) {
    uint64_t mk = getEntityModel64(e);
    if (mk != 0 && isStoryCutsceneModel(mk)) return true;
    if (g_cfg.opsAndMissions && mk != 0) {
        int terr = curTerr;
        std::string fac;
        bool knownOp = false;
        if (isIllegalOpCandidate(e, PLAYER::PLAYER_PED_ID(), mk, curTerr, wanted, terr, fac, knownOp)) {
            return false;
        }
    }
    bool storyActive = g_cfg.missionProtection && leonida::isStoryMissionActive();
    if (!isMissionEntitySafe(e)) return storyActive;
    return true;
}

// ---- Honra, Lojas & Aliados ------------------------------------------------

static void adjustHonor(int delta, const char* reasonLocalized = nullptr) {
    int prev = g_honor;
    g_honor = clampInt(g_honor + delta, -100, 100);
    g_honorHudUntilMs = GetTickCount64() + 5500;
    if (g_honor != prev) {
        requestSave(false);
        if (reasonLocalized && reasonLocalized[0] != '\0') {
            char body[140];
            std::snprintf(body, sizeof(body), "%s (%s: %+d — %s)",
                          reasonLocalized,
                          tr("Honra", "Honor", "Honor", "Honneur", "Ehre"),
                          g_honor, honorTierLabel(g_cfg.language, g_honor));
            pushToast("HONRA",
                      delta >= 0
                          ? tr("Reputacao Positiva", "Positive Reputation", "Reputacion Positiva", "Reputation Positive", "Positiver Ruf")
                          : tr("Reputacao Negativa", "Negative Reputation", "Reputacion Negativa", "Reputation Negative", "Negativer Ruf"),
                      body,
                      delta >= 0 ? leonida::kColHonorGood : leonida::kColHonorBad,
                      3400, true);
        }
    }
}

static bool isShopBannedModel(uint64_t mk) {
    for (uint64_t m : g_bannedShopModels) if (m == mk) return true;
    return false;
}

static void banShopModel(uint64_t mk) {
    if (mk == 0 || isShopBannedModel(mk)) return;
    if (g_bannedShopModels.size() >= 24) g_bannedShopModels.erase(g_bannedShopModels.begin());
    g_bannedShopModels.push_back(mk);
    requestSave(false);
}

static AllyNpc* findAllyByPed(Ped p) {
    if (!p.valid()) return nullptr;
    for (auto& a : g_allies) if (a.ped == p) return &a;
    return nullptr;
}

static void clearAllAllies() {
    for (auto& a : g_allies) {
        if (a.markerId >= 0) vhMapMarkerRemove(a.markerId);
    }
    g_allies.clear();
}

static void releaseNpcClean(Ped p) {
    if (!p.valid() || !ENTITY::DOES_ENTITY_EXIST(p)) return;
    if (!ENTITY::IS_ENTITY_DEAD(p) && nativeExists(0xD8B095E444631F88ull)) {
        TASK::TASK_WANDER_STANDARD(p, 10.0f, 10);
    }
    if (nativeExists(0xC9AB631CDA6A22BDull)) {
        ENTITY::SET_PED_AS_NO_LONGER_NEEDED(reinterpret_cast<uint64_t>(&p));
    }
}

static void clearActiveRival(bool notifyUser) {
    if (g_activeMarker >= 0) {
        vhMapMarkerRemove(g_activeMarker);
        g_activeMarker = -1;
    }
    releaseNpcClean(g_activePed);
    for (Ped ep : g_escortPeds) releaseNpcClean(ep);
    g_activePed = Ped{};
    g_escortPeds.clear();
    g_activeRivalIdx = -1;
    g_activeFleeing = false;
    g_activeMaxHp = 220;
    g_activeFarSinceMs = 0;
    g_koChoice = KnockoutChoiceState{};
    if (notifyUser) {
        pushToast("CONFIG",
                  tr("Rival ativo liberado", "Active rival cleared", "Rival activo liberado", "Rival actif libere", "Aktiver Rivale entfernt"),
                  tr("Estado salvo com seguranca.", "State saved safely.", "Estado guardado.", "Etat sauvegarde.", "Status gespeichert."),
                  leonida::kColHonorGood, 2600, true);
    }
}

// ---- Gestao do Elenco de Rivais (Sem Bug de Clone por modelKey) ------------

static int countLiveRivals() {
    int n = 0;
    for (const auto& r : g_rivals) if (r.status != STATUS_DEAD) ++n;
    return n;
}

static int findRivalByBoundPed(Ped p) {
    if (!p.valid()) return -1;
    if (g_activeRivalIdx >= 0 && g_activeRivalIdx < static_cast<int>(g_rivals.size()) && p == g_activePed) {
        return g_activeRivalIdx;
    }
    for (int i = 0; i < static_cast<int>(g_rivals.size()); ++i) {
        if (g_rivals[i].status != STATUS_DEAD && g_rivals[i].boundPed.valid() && g_rivals[i].boundPed == p) {
            return i;
        }
    }
    return -1;
}

static int pickBestRivalIdx(int wantCategory, int preferTerritory) {
    int bestHunted = -1;
    int bestTerr = -1;
    int bestAny = -1;
    auto scoreOf = [](const RivalProfile& r) {
        return r.revenge + r.rank * 16 + r.killsOnPlayer * 14 + ((r.status == STATUS_HUNTED) ? 50 : 0);
    };
    for (int i = 0; i < static_cast<int>(g_rivals.size()); ++i) {
        const auto& r = g_rivals[i];
        if (r.status == STATUS_DEAD || r.category != wantCategory) continue;
        if (r.status == STATUS_HUNTED && (bestHunted < 0 || scoreOf(r) > scoreOf(g_rivals[bestHunted]))) {
            bestHunted = i;
        }
        if (bestAny < 0 || scoreOf(r) > scoreOf(g_rivals[bestAny])) {
            bestAny = i;
        }
        if ((wantCategory == CAT_GANG || wantCategory == CAT_ILLEGAL_OP) &&
            preferTerritory >= 0 && r.territory == preferTerritory) {
            if (bestTerr < 0 || scoreOf(r) > scoreOf(g_rivals[bestTerr])) {
                bestTerr = i;
            }
        }
    }
    if (bestHunted >= 0) return bestHunted;
    return (bestTerr >= 0) ? bestTerr : bestAny;
}

static int findMatchingIllegalOpRivalIdx(uint64_t modelKey, int terr, const std::string& factionHint) {
    int byModel = -1, byFaction = -1, byTerr = -1, lowestRank = -1;
    for (int i = 0; i < static_cast<int>(g_rivals.size()); ++i) {
        const auto& r = g_rivals[i];
        if (r.status == STATUS_DEAD || r.category != CAT_ILLEGAL_OP) continue;
        if (modelKey != 0 && r.modelKey == modelKey) { byModel = i; break; }
        if (!factionHint.empty() && r.faction == factionHint && byFaction < 0) byFaction = i;
        if (r.territory == terr && byTerr < 0) byTerr = i;
        if (lowestRank < 0 || r.rank < g_rivals[lowestRank].rank) lowestRank = i;
    }
    if (byModel >= 0) return byModel;
    if (byFaction >= 0) return byFaction;
    if (byTerr >= 0) return byTerr;
    return lowestRank;
}

static int incrementFactionKillCount(int cat, int terr) {
    if (cat == CAT_POLICE)     return ++g_killsPolice;
    if (cat == CAT_SHOP)       return ++g_killsShop;
    if (cat == CAT_STREET)     return ++g_killsStreet;
    if (cat == CAT_ILLEGAL_OP) return ++g_killsIllegalOp;
    if (cat == CAT_MISSION)    return ++g_killsMission;
    if (terr >= 0 && terr < 5) return ++g_killsGangs[terr];
    return 0;
}

static void triggerSuccessionIfLeader(const RivalProfile& fallen, bool wasExecuted) {
    if (!wasExecuted && fallen.rank < 4) return;
    for (auto& ally : g_rivals) {
        if (ally.id != fallen.id && ally.status != STATUS_DEAD &&
            ally.category == fallen.category && ally.rank < 4) {
            ally.rank += 1;
            ally.revenge = clampInt(ally.revenge + 22, 0, 100);
            ally.weaponKey = weaponForRival(ally);
            g_core.pushEvent(ally, rankLabelLang(g_cfg.language, ally.category, ally.rank),
                             "rancor", "Jurou vinganca pela queda de " + fallen.name);
            char title[120];
            char body[160];
            std::snprintf(title, sizeof(title), "%s: %s",
                          tr("SUCESSAO DE FACCAO", "FACTION SUCCESSION", "SUCESION DE BANDA", "SUCCESSION", "NACHFOLGE"),
                          ally.name.c_str());
            std::snprintf(body, sizeof(body), "%s (%s) — %s %s!",
                          rankLabelLang(g_cfg.language, ally.category, ally.rank),
                          ally.faction.c_str(),
                          tr("jurou vingar", "swore to avenge", "juro vengar a", "jure de venger", "schwor Rache fuer"),
                          fallen.name.c_str());
            pushNews(std::string("[SUCESSAO] ") + ally.name + " -> " + rankLabelLang(g_cfg.language, ally.category, ally.rank));
            pushToast("SUCESSAO", title, body, categoryAccentColor(ally.category), 4200, true);
            break;
        }
    }
}

// Captura ou atualiza rival garantindo identidade unica por Ped (sem clonar todo policial da rua!)
static int promoteOrCaptureWorldNpc(Ped worldPed, uint64_t modelKey, int category, int territory,
                                    const std::string& factionHint, const char* rustEventKind,
                                    const std::string& reasonDetail, bool killedPlayer, int defeatCause) {
    // 1. Se esse Ped especifico ja estava vinculado a um rival existente, evolui o mesmo rival
    int boundIdx = findRivalByBoundPed(worldPed);
    if (boundIdx >= 0) {
        RivalProfile& r = g_rivals[boundIdx];
        if (killedPlayer) {
            r.killsOnPlayer += 1;
            r.rank = clampInt(r.rank + 1, 1, 4);
            r.revenge = clampInt(r.revenge + 25, 0, 100);
            registerDefeatAdaptation(r, CAUSE_KILLED_PLAYER);
        } else {
            r.scars += 1;
            r.revenge = clampInt(r.revenge + 15, 0, 100);
            if (defeatCause != CAUSE_NONE) registerDefeatAdaptation(r, defeatCause);
        }
        r.encounters += 1;
        r.weaponKey = weaponForRival(r);
        g_core.pushEvent(r, rankLabelLang(g_cfg.language, r.category, r.rank), rustEventKind, reasonDetail);
        requestSave(false);
        return boundIdx;
    }

    // 2. Respeita teto de 3 operadores especificos em Operacoes Ilegais
    if (category == CAT_ILLEGAL_OP) {
        int opCount = 0;
        for (const auto& r : g_rivals) if (r.status != STATUS_DEAD && r.category == CAT_ILLEGAL_OP) ++opCount;
        if (opCount >= kMaxIllegalOpRivals) {
            int idx = findMatchingIllegalOpRivalIdx(modelKey, territory, factionHint);
            if (idx >= 0) {
                RivalProfile& r = g_rivals[idx];
                r.boundPed = worldPed;
                if (killedPlayer) {
                    r.killsOnPlayer += 1;
                    r.rank = clampInt(r.rank + 1, 1, 4);
                    r.revenge = clampInt(r.revenge + 25, 0, 100);
                    registerDefeatAdaptation(r, CAUSE_KILLED_PLAYER);
                } else {
                    r.scars += 1;
                    r.revenge = clampInt(r.revenge + 15, 0, 100);
                    if (defeatCause != CAUSE_NONE) registerDefeatAdaptation(r, defeatCause);
                }
                r.encounters += 1;
                g_core.pushEvent(r, rankLabelLang(g_cfg.language, r.category, r.rank), rustEventKind, reasonDetail);
                requestSave(false);
                return idx;
            }
        }
    }

    // 3. Mantem o dossie enxuto no limite max_active_nemeses (removendo mortos primeiro, depois menor rancor)
    int capNemeses = clampInt(g_cfg.maxActiveNemeses, 3, 24);
    for (size_t i = 0; i < g_rivals.size() && static_cast<int>(g_rivals.size()) >= capNemeses; ) {
        if (static_cast<int>(i) != g_activeRivalIdx && g_rivals[i].status == STATUS_DEAD) {
            g_rivals.erase(g_rivals.begin() + static_cast<std::ptrdiff_t>(i));
            if (g_activeRivalIdx > static_cast<int>(i)) --g_activeRivalIdx;
        } else {
            ++i;
        }
    }
    while (countLiveRivals() >= capNemeses && !g_rivals.empty()) {
        int worst = -1;
        for (int i = 0; i < static_cast<int>(g_rivals.size()); ++i) {
            if (i == g_activeRivalIdx || g_rivals[i].status == STATUS_HUNTED) continue;
            if (worst < 0 || g_rivals[i].revenge < g_rivals[worst].revenge) worst = i;
        }
        if (worst < 0) break;
        g_rivals.erase(g_rivals.begin() + worst);
        if (g_activeRivalIdx > worst) --g_activeRivalIdx;
    }

    // 4. Cria novo Nemesis unico com nome sem repeticao!
    RivalProfile nr{};
    nr.id          = g_nextRivalId++;
    nr.category    = category;
    nr.territory   = territory;
    nr.temperament = static_cast<int>((nr.id ^ (modelKey >> 7)) % 4);
    nr.name        = pickUniqueRivalName(category, nr.id, g_rivals);
    nr.boundPed    = worldPed;

    if (category == CAT_POLICE) {
        nr.faction  = factionHint.empty() ? "VCPD" : factionHint;
        nr.modelKey = modelKey ? modelKey : kModelCopMale;
    } else if (category == CAT_SHOP) {
        nr.faction  = factionHint.empty() ? "Lojas & Seguranca" : factionHint;
        nr.modelKey = modelKey ? modelKey : kModelAmmuCity;
    } else if (category == CAT_STREET) {
        nr.faction  = factionHint.empty() ? (std::string("Rua (") + territoryName(territory) + ")") : factionHint;
        nr.modelKey = modelKey ? modelKey : kModelStreetCrimC;
    } else if (category == CAT_ILLEGAL_OP) {
        nr.faction  = factionHint.empty() ? "Submundo de Leonida" : factionHint;
        nr.modelKey = modelKey ? modelKey : kModelKoltL;
    } else if (category == CAT_MISSION) {
        nr.faction  = factionHint.empty() ? "Missao de Historia" : factionHint;
        nr.modelKey = modelKey ? modelKey : kModelCsDirtyCop1;
    } else {
        nr.faction  = factionHint.empty() ? territoryGangName(territory) : factionHint;
        nr.modelKey = modelKey ? modelKey : territoryBaseModel(territory);
    }

    nr.rank          = killedPlayer ? 2 : 1;
    nr.revenge       = killedPlayer ? 60 : 45;
    nr.encounters    = 1;
    nr.scars         = killedPlayer ? 0 : 1;
    nr.killsOnPlayer = killedPlayer ? 1 : 0;
    registerDefeatAdaptation(nr, killedPlayer ? CAUSE_KILLED_PLAYER : defeatCause);

    g_rivals.push_back(nr);
    int newIdx = static_cast<int>(g_rivals.size()) - 1;
    g_core.syncRival(nr, rankLabelLang(g_cfg.language, nr.category, nr.rank));
    g_core.pushEvent(nr, rankLabelLang(g_cfg.language, nr.category, nr.rank), rustEventKind, reasonDetail);

    pushNews(std::string(tr("[NOVO NEMESIS] ", "[NEW NEMESIS] ", "[NUEVO NEMESIS] ", "[NOUVEAU NEMESIS] ", "[NEUER NEMESIS] ")) +
             nr.name + " (" + nr.faction + " | " + dynamicTitleForRival(g_cfg.language, nr) + ")");
    requestSave(false);
    return newIdx;
}

static void recordFactionKillEscalation(int cat, int terr, const std::string& factionHint, uint64_t killedModelKey) {
    int count = incrementFactionKillCount(cat, terr);
    int idx = (cat == CAT_ILLEGAL_OP)
        ? findMatchingIllegalOpRivalIdx(killedModelKey, terr, factionHint)
        : pickBestRivalIdx(cat, terr);

    if (idx >= 0) {
        RivalProfile& r = g_rivals[idx];
        r.revenge = clampInt(r.revenge + ((cat == CAT_ILLEGAL_OP) ? 14 : 8), 0, 100);
        bool promoted = false;
        if (((cat == CAT_ILLEGAL_OP) || (count % 3 == 0)) && r.rank < 4) {
            r.rank += 1;
            r.weaponKey = weaponForRival(r);
            promoted = true;
        }
        g_core.pushEvent(r, rankLabelLang(g_cfg.language, r.category, r.rank),
                         "rancor", "Aliados abatidos em " + std::string(territoryName(terr)));
        if (promoted) {
            std::string title = std::string(tr(" Rival Promovido: ", "Rival Promoted: ", "Rival Ascendido: ", "Rival Promu: ", "Rivale Befoerdert: ")) + r.name;
            std::string body  = std::string(rankLabelLang(g_cfg.language, r.category, r.rank)) + " (" + r.faction + ")";
            pushNews("[PROMOCAO] " + r.name + " -> " + body);
            pushToast("PROMOCAO", title, body, categoryAccentColor(r.category), 3600, true);
        }
    }
    requestSave(false);
}

// ---- Ativacao de Encontros & Retornos Cinematograficos ---------------------

static bool snapToSafeGround(const Vector3& raw, Vector3& outPos) {
    outPos = raw;
    if (nativeExists(0x75BE663549E37178ull)) {
        Vector3 safe{};
        if (PATHFIND::GET_SAFE_COORD_FOR_PED(raw, TRUE, reinterpret_cast<uint64_t>(&safe), 16) &&
            std::fabs(safe.z - raw.z) <= 2.5f) {
            outPos = safe;
            return true;
        }
    }
    if (nativeExists(0x9CE61954D5D63565ull)) {
        alignas(8) float gz = raw.z;
        Vector3 normal{};
        if (MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(Vector3{raw.x, raw.y, raw.z + 2.5f},
                                                       reinterpret_cast<uint64_t>(&gz),
                                                       reinterpret_cast<uint64_t>(&normal)) &&
            std::fabs(gz - raw.z) <= 2.5f) {
            outPos.z = gz + 0.25f;
            return true;
        }
    }
    return false;
}

static void findSmartSpawnCoord(Ped me, bool isAutomatic, Vector3& outPos, float& outHeading) {
    Vector3 myPos = ENTITY::GET_ENTITY_COORDS(me, TRUE);
    float myHeading = ENTITY::GET_ENTITY_HEADING(me);
    float minDist = isAutomatic ? 24.0f : 14.0f;
    float maxDist = isAutomatic ? 44.0f : 24.0f;

    for (int attempt = 0; attempt < 8; ++attempt) {
        float dist = randFloat(minDist, maxDist);
        float angleDeg = isAutomatic
            ? (myHeading + randFloat(45.0f, 315.0f))
            : (myHeading + randFloat(-65.0f, 65.0f));
        float rad = angleDeg * 0.0174532925f;
        Vector3 raw{myPos.x - std::sin(rad) * dist, myPos.y + std::cos(rad) * dist, myPos.z};
        Vector3 candidate{};
        bool snapped = snapToSafeGround(raw, candidate);
        float dx = candidate.x - myPos.x, dy = candidate.y - myPos.y;
        if (snapped && (dx * dx + dy * dy >= 120.0f) && std::fabs(candidate.z - myPos.z) <= 2.5f) {
            outPos = candidate;
            outHeading = std::atan2(myPos.x - candidate.x, myPos.y - candidate.y) * 57.2957795f;
            return;
        }
    }
    outPos = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me, Vector3{randFloat(-5.0f, 5.0f), minDist, 0.0f});
    if (!snapToSafeGround(outPos, outPos)) outPos.z = myPos.z;
    outHeading = myHeading + 180.0f;
}

static void engageActiveNemesisEncounter(int rivalIdx, Ped targetPed, Ped me, bool isReturningVendetta, bool startCombatNow = true) {
    if (rivalIdx < 0 || rivalIdx >= static_cast<int>(g_rivals.size())) return;
    RivalProfile& r = g_rivals[rivalIdx];
    r.boundPed = targetPed;
    if (r.status == STATUS_HUNTED) r.status = STATUS_ACTIVE;

    g_activeMaxHp     = applyRivalTacticsAndBuffs(targetPed, me, r, startCombatNow);
    g_activeMarker    = vhMapMarkerAddForEntity(targetPed, VH_MARKER_OBJECTIVE);
    g_activePed       = targetPed;
    g_activeRivalIdx  = rivalIdx;
    g_activeFleeing   = false;
    g_activeFarSinceMs = 0;
    g_koChoice        = KnockoutChoiceState{};

    uint32_t accent = categoryAccentColor(r.category);
    setOverheadBark(targetPed, contextualTauntForRival(g_cfg.language, r), accent, 4200);

    if (isReturningVendetta || r.encounters >= 2 || r.killsOnPlayer >= 1) {
        triggerSubtleCamImpact(0.18f);
        std::string header = std::string(categoryLabelLang(g_cfg.language, r.category)) + " — " +
            tr("ACERTO DE CONTAS ($", "VENDETTA BOUNTY ($", "AJUSTE DE CUENTAS ($", "VENDETTA ($", "BLUTRACHE ($") +
            std::to_string(r.bountyDollars()) + ")";
        g_vendettaBanner.trigger(
            header,
            r.name + " • " + dynamicTitleForRival(g_cfg.language, r),
            memoryLineForRival(g_cfg.language, r),
            accent,
            4000
        );
    } else {
        char body[160];
        std::snprintf(body, sizeof(body), "%s | %s | Bounty: $%d",
                      r.faction.c_str(), tacticSummaryForRival(g_cfg.language, r), r.bountyDollars());
        pushToast("HOSTIL", r.name + " — " + dynamicTitleForRival(g_cfg.language, r), body, accent, 3800, true);
    }
}

static void spawnRivalByCategory(int wantCategory, bool isAutomatic, int forcedRivalIdx = -1) {
    Ped me = PLAYER::PLAYER_PED_ID();
    Vector3 myPos = ENTITY::GET_ENTITY_COORDS(me, TRUE);
    int curTerr = detectTerritoryFromCoords(myPos);

    int idx = (forcedRivalIdx >= 0) ? forcedRivalIdx : pickBestRivalIdx(wantCategory, curTerr);
    if (idx < 0 || idx >= static_cast<int>(g_rivals.size()) || g_rivals[idx].status == STATUS_DEAD) {
        if (!isAutomatic) {
            pushToast("CONFIG",
                      tr("Nenhum rival disponivel", "No rival available", "Ningun rival disponible", "Aucun rival disponible", "Kein Rivale verfuegbar"),
                      tr("Lute ou provoque NPCs na rua para criar rivais.", "Fight or provoke street NPCs to create rivals.",
                         "Pelea o provoca NPCs para crear rivales.", "Combattez ou provoquez des PNJ.", "Kaempfe mit NPCs um Rivalen zu schaffen."),
                      leonida::kColHonorBad, 3200, true);
        }
        return;
    }

    RivalProfile& r = g_rivals[idx];
    Ped spawned{};
    bool reusedLoadedNpc = false;

    // Pool 100% Organico: vincula apenas NPC REAL da mesma categoria/faccao ja carregado na area
    if (nativeExists(0x8173B594DC070A03ull)) {
        struct { int count; int pad; Entity peds[24]; } nearBuf{};
        nearBuf.count = 24;
        PED::GET_PED_NEARBY_PEDS(me, reinterpret_cast<uint64_t>(&nearBuf), -1);
        int wantedNow = PLAYER::GET_PLAYER_WANTED_LEVEL(me);
        int foundN = (nearBuf.count > 0 && nearBuf.count <= 24) ? nearBuf.count : 24;
        for (int i = 0; i < foundN; ++i) {
            Ped cand = nearBuf.peds[i];
            if (!cand.valid() || !ENTITY::DOES_ENTITY_EXIST(cand) || cand == me || isPedDefeated(cand)) continue;
            if (isProtectedStoryPed(cand, curTerr, wantedNow) || findAllyByPed(cand) != nullptr) continue;
            uint64_t cmk = getEntityModel64(cand);
            int ccat = CAT_STREET, cterr = curTerr;
            std::string cfac;
            classifyModel(cmk, isMissionEntitySafe(cand), wantedNow, curTerr, ccat, cterr, cfac);
            if (ccat == r.category || (cmk != 0 && cmk == r.modelKey)) {
                spawned = cand;
                reusedLoadedNpc = true;
                break;
            }
        }
    }

    // Retorno automatico e 100% organico (ZERO CREATE_PED!)
    if (isAutomatic && !reusedLoadedNpc) {
        return;
    }

    clearActiveRival(false);

    if (!reusedLoadedNpc) {
        // Somente no submenu Sandbox / Simulador manual se nao houver NPC compativel perto
        Vector3 at{};
        float spawnHeading = 0.0f;
        findSmartSpawnCoord(me, false, at, spawnHeading);
        uint64_t spawnModelKey = effectiveModelForRival(r);
        if (!spawnPed(spawnModelKey, at, spawnHeading, &spawned)) {
            uint64_t fallback = (r.category == CAT_POLICE) ? kModelCopMale : territoryBaseModel(curTerr);
            if (!spawnPed(fallback, at, spawnHeading, &spawned)) {
                pushToast("CONFIG",
                          tr("Area sem espaco para spawn", "Spawn blocked here", "Spawn no disponible", "Spawn impossible ici", "Spawn hier nicht moeglich"),
                          tr("Tente em uma rua aberta.", "Try on an open street.", "Prueba en una calle abierta.", "Essayez dans une rue ouverte.", "Versuche es auf offener Strasse."),
                          leonida::kColNemesisHostile, 3000, true);
                return;
            }
        }
    }

    r.encounters += 1;
    ULONGLONG now = GetTickCount64();
    g_nextAmbushJitterMs = static_cast<ULONGLONG>(nextRand64() % 25000ull);
    if (r.category == CAT_POLICE) g_lastPoliceAmbushMs = now;
    else if (r.category == CAT_GANG) g_lastGangAmbushMs = now;
    else if (r.category == CAT_ILLEGAL_OP || r.category == CAT_MISSION) g_lastOpAmbushMs = now;
    else g_lastCivilAmbushMs = now;

    g_core.pushEvent(r, rankLabelLang(g_cfg.language, r.category, r.rank),
                     "rancor", "Reencontro em " + std::string(territoryName(curTerr)));
    engageActiveNemesisEncounter(idx, spawned, me, true);
    requestSave(false);
}

static bool promoteNearestLoadedNpcManual() {
    Ped me = PLAYER::PLAYER_PED_ID();
    Vector3 pos = ENTITY::GET_ENTITY_COORDS(me, TRUE);
    int terr = detectTerritoryFromCoords(pos);
    int wanted = PLAYER::GET_PLAYER_WANTED_LEVEL(me);

    Ped target{};
    int nearbyValid = 0;
    if (nativeExists(0x8173B594DC070A03ull)) {
        struct { int count; int pad; Entity peds[24]; } nb{};
        nb.count = 24;
        PED::GET_PED_NEARBY_PEDS(me, reinterpret_cast<uint64_t>(&nb), -1);
        float bestD2 = 45.0f * 45.0f;
        for (int i = 0; i < 24; ++i) {
            Ped c = nb.peds[i];
            if (!c.valid() || !ENTITY::DOES_ENTITY_EXIST(c) || c == me || isPedDefeated(c)) continue;
            ++nearbyValid;
            if (isProtectedStoryPed(c, terr, wanted)) continue;
            Vector3 cp = ENTITY::GET_ENTITY_COORDS(c, TRUE);
            float dx = cp.x - pos.x, dy = cp.y - pos.y, d2 = dx * dx + dy * dy;
            if (d2 < bestD2) { bestD2 = d2; target = c; }
        }
    }
    bool closestOk = false;
    if (!target.valid()) {
        Ped c{};
        closestOk = findClosestPedAny(pos, 45.0f, me, c);
        if (closestOk && !isProtectedStoryPed(c, terr, wanted)) target = c;
    }

    if (!target.valid()) {
        char diag[120];
        std::snprintf(diag, sizeof(diag), "Sem alvo (nearby=%d closest=%d flow=%d)",
                      nearbyValid, closestOk ? 1 : 0, leonida::isStoryMissionActive() ? 1 : 0);
        logLine(diag);
        pushToast("CONFIG",
                  tr("Nenhum NPC valido por perto", "No valid NPC nearby", "Ningun NPC valido cerca", "Aucun PNJ valide proche", "Kein gueltiger NPC in der Naehe"),
                  diag, leonida::kColHonorBad, 3600, true);
        return false;
    }

    clearActiveRival(false);
    uint64_t mk = getEntityModel64(target);
    int cat = CAT_STREET, rTerr = terr;
    std::string facHint;
    bool knownOp = false;
    if (isIllegalOpCandidate(target, me, mk, terr, wanted, rTerr, facHint, knownOp)) {
        cat = CAT_ILLEGAL_OP;
    } else {
        classifyModel(mk, isMissionEntitySafe(target), wanted, terr, cat, rTerr, facHint);
    }

    int idx = promoteOrCaptureWorldNpc(target, mk, cat, rTerr, facHint, "rancor", "Promovido ao vivo no mapa", false, CAUSE_NONE);
    engageActiveNemesisEncounter(idx, target, me, true);
    return true;
}

// ---- Escolha Moral no Nocaute (Poupar / Humilhar / Executar) ---------------

static void resolveKnockoutChoice(int decision) {
    // decision: 0 = Poupar (Y/LT+A), 1 = Humilhar (T/LT+X), 2 = Executado (morto no chao), 3 = Timeout (nocaute padrao)
    if (!g_koChoice.active || g_koChoice.rivalIdx < 0 || g_koChoice.rivalIdx >= static_cast<int>(g_rivals.size())) {
        g_koChoice = KnockoutChoiceState{};
        return;
    }
    RivalProfile& r = g_rivals[g_koChoice.rivalIdx];
    Ped downedPed   = g_koChoice.ped;
    int curTerr     = detectTerritoryFromCoords(ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), TRUE));
    g_koChoice      = KnockoutChoiceState{};

    if (decision == 0) {
        // POUPAR (+Honra, Divida de Honra, baixa calor local)
        r.scars += 1;
        r.revenge = clampInt(r.revenge - 20, 5, 100);
        registerDefeatAdaptation(r, CAUSE_SPARED);
        if (r.category == CAT_GANG && g_killsGangs[curTerr] > 0) --g_killsGangs[curTerr];
        adjustHonor(+7, tr("Rival poupado com vida", "Spared downed rival", "Rival perdonado", "Rival epargne", "Rivalen verschont"));
        g_core.pushEvent(r, rankLabelLang(g_cfg.language, r.category, r.rank),
                         "poupado", "Poupado pelo jogador em " + std::string(territoryName(curTerr)));
        pushNews("[POUPADO] " + r.name + " (" + r.faction + ") — " + territoryName(curTerr));
        pushToast("POUPADO",
                  r.name + " — " + tr("Vida Poupada", "Life Spared", "Vida Perdonada", "Vie Epargnee", "Leben Verschont"),
                  tr("Ele nunca esquecera sua misericordia.", "They won't forget your mercy.", "No olvidara tu clemencia.", "Il n'oubliera pas votre pitie.", "Er wird deine Gnade nicht vergessen."),
                  leonida::kColHonorGood, 3600, true);
    } else if (decision == 1) {
        // HUMILHAR (Rancor 100, Bounty 2x no proximo encontro, "O Humilhado")
        r.scars += 1;
        r.revenge = 100;
        if (r.rank < 4) r.rank += 1;
        registerDefeatAdaptation(r, CAUSE_HUMILIATED);
        adjustHonor(-3, nullptr);
        g_core.pushEvent(r, rankLabelLang(g_cfg.language, r.category, r.rank),
                         "humilhado", "Humilhado na rua em " + std::string(territoryName(curTerr)));
        pushNews("[HUMILHADO] " + r.name + " jurou vinganca mortal (Bounty $" + std::to_string(r.bountyDollars()) + ")");
        char body[160];
        std::snprintf(body, sizeof(body), "%s ($%d)!",
                      tr("Rancor 100%%! Proxima recompensa dobrada", "Grudge 100%%! Next bounty doubled",
                         "Rencor 100%%! Proxima recompensa doble", "Rancune 100%%! Prochaine prime doublee",
                         "Groll 100%%! Naechstes Kopfgeld verdoppelt"),
                      r.bountyDollars());
        pushToast("HUMILHADO", r.name + " — " + dynamicTitleForRival(g_cfg.language, r), body, leonida::kColHonorBad, 4000, true);
    } else if (decision == 2) {
        // EXECUTADO (Morte permanente + Bonus Cash + Sucessao de Lideranca)
        r.status = STATUS_DEAD;
        r.lastCause = CAUSE_EXECUTED;
        if (downedPed.valid() && ENTITY::DOES_ENTITY_EXIST(downedPed) && nativeExists(0x797B3E4A563769F1ull)) {
            PED::SET_PED_MONEY(downedPed, r.bountyDollars() + 300 * r.rank);
        }
        incrementFactionKillCount(r.category, r.territory);
        adjustHonor((r.category == CAT_POLICE || r.category == CAT_SHOP) ? -8 : -4,
                    tr("Execucao a sangue frio", "Cold-blooded execution", "Ejecucion a sangre fria", "Execution de sang-froid", "Kaltbluetige Exekution"));
        g_core.pushEvent(r, rankLabelLang(g_cfg.language, r.category, r.rank),
                         "executado", "Executado definitivamente em " + std::string(territoryName(curTerr)));
        pushNews("[EXECUTADO] " + r.name + " eliminado permanentemente em " + territoryName(curTerr));
        triggerSuccessionIfLeader(r, true);
    } else {
        // TIMEOUT (Nocaute padrao: aprende Anti-Melee com escopeta!)
        r.scars += 1;
        r.revenge = clampInt(r.revenge + 16, 0, 100);
        registerDefeatAdaptation(r, CAUSE_MELEE_KO);
        adjustHonor(+3, nullptr);
        g_core.pushEvent(r, rankLabelLang(g_cfg.language, r.category, r.rank),
                         "nocaute", "Deixado inconsciente em " + std::string(territoryName(curTerr)));
        pushNews("[NOCAUTE] " + r.name + " sobreviveu inconsciente em " + territoryName(curTerr));
        pushToast("NOCAUTE",
                  r.name + " — " + tr("Nocauteado", "Knocked Out", "Noqueado", "Assomme", "Ausgeknockt"),
                  tr("Sobreviveu e vai se adaptar na proxima luta.", "Survived and will adapt next fight.",
                     "Sobrevivio y se adaptara.", "A survecu et s'adaptera.", "Ueberlebte und passt seine Taktik an."),
                  leonida::kColHonorGood, 3400, true);
    }

    if (r.category == CAT_ILLEGAL_OP) {
        g_lastOpBossDefeatedMs = GetTickCount64();
        g_lastOpBossPos = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), TRUE);
    }
    clearActiveRival(false);
    requestSave(false);
}

// ---- Provocacao (T / LT+X) & Amenizacao / Amizade (Y / LT+A) ---------------

static ProvokedNpcState* findProvokedState(Ped p) {
    for (auto& s : g_provokedNpcs) if (s.ped == p) return &s;
    return nullptr;
}

static void pruneAndCoolProvokedNpcs(ULONGLONG now) {
    for (size_t i = 0; i < g_provokedNpcs.size(); ) {
        auto& s = g_provokedNpcs[i];
        if (!s.ped.valid() || !ENTITY::DOES_ENTITY_EXIST(s.ped) || ENTITY::IS_ENTITY_DEAD(s.ped) || (now - s.lastTouchMs > 120000)) {
            g_provokedNpcs.erase(g_provokedNpcs.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        if (!s.turnedHostile && s.anger > 0 && (now - s.lastTouchMs >= 5000) && (now - s.lastDecayMs >= 5000)) {
            s.lastDecayMs = now;
            s.anger = (s.anger > 8) ? (s.anger - 8) : 0;
        }
        ++i;
    }
    for (size_t i = 0; i < g_allies.size(); ) {
        if (!g_allies[i].ped.valid() || !ENTITY::DOES_ENTITY_EXIST(g_allies[i].ped) || ENTITY::IS_ENTITY_DEAD(g_allies[i].ped)) {
            if (g_allies[i].markerId >= 0) vhMapMarkerRemove(g_allies[i].markerId);
            g_allies.erase(g_allies.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        ++i;
    }
}

static void applyDefuseToPed(Ped target, Ped me, ULONGLONG now) {
    if (!target.valid() || !ENTITY::DOES_ENTITY_EXIST(target) || target == me || isPedDefeated(target)) return;
    if (isMissionEntitySafe(target)) return;
    pruneAndCoolProvokedNpcs(now);

    // 1. Acalmar rival ativo em combate
    if (g_activeRivalIdx >= 0 && g_activeRivalIdx < static_cast<int>(g_rivals.size()) && target == g_activePed) {
        RivalProfile& r = g_rivals[g_activeRivalIdx];
        r.revenge = (r.revenge > 22) ? (r.revenge - 22) : 0;
        if (r.revenge <= 20) {
            if (nativeExists(0xE9500D321E10C3EDull)) TASK::CLEAR_PED_TASKS(target, TRUE, FALSE);
            g_core.pushEvent(r, rankLabelLang(g_cfg.language, r.category, r.rank), "amenizado", "Conflito desarmado na conversa");
            pushNews("[ACALMADO] " + r.name + " baixou a arma.");
            pushToast("AMENIZANDO",
                      r.name + " — " + tr("Conflito Amenizado!", "Conflict Defused!", "Conflicto Calmado!", "Conflit Apaise!", "Konflikt Entschärft!"),
                      tr("Baixou a arma e recuou.", "Lowered weapon and backed off.", "Bajo el arma.", "A baisse son arme.", "Waffe gesenkt."),
                      leonida::kColHonorGood, 3400, true);
            clearActiveRival(false);
            requestSave(false);
        } else {
            char body[128];
            std::snprintf(body, sizeof(body), "%s: %d%% — [%s / LT+A]",
                          tr("Rancor restante", "Remaining grudge", "Rencor restante", "Rancune restante", "Rest-Groll"),
                          r.revenge, vkKeyLabel(g_cfg.defuseKeyVk));
            pushToast("AMENIZANDO",
                      tr("Acalmando ", "Defusing ", "Calmando a ", "Apaisement de ", "Beruhige ") + r.name,
                      body, leonida::kColHonorGood, 2400, true);
        }
        return;
    }

    // 2. Cancela denuncia policial pendente imediatamente se acalmar a testemunha!
    bool stoppedCall = false;
    for (size_t i = 0; i < g_pendingPoliceCalls.size(); ) {
        if (g_pendingPoliceCalls[i].caller == target) {
            g_pendingPoliceCalls.erase(g_pendingPoliceCalls.begin() + static_cast<std::ptrdiff_t>(i));
            stoppedCall = true;
        } else {
            ++i;
        }
    }
    if (stoppedCall) {
        if (nativeExists(0xE9500D321E10C3EDull)) TASK::CLEAR_PED_TASKS(target, TRUE, FALSE);
        adjustHonor(+2, nullptr);
        pushToast("AMENIZANDO",
                  tr("Ligacao Cancelada!", "911 Call Stopped!", "Llamada Cancelada!", "Appel Annule!", "Notruf Verhindert!"),
                  tr("Voce acalmou a testemunha a tempo.", "You calmed the witness in time.", "Calmaste al testigo a tiempo.", "Temoin apaise a temps.", "Zeuge rechtzeitig beruhigt."),
                  leonida::kColHonorGood, 3000, true);
    }

    ProvokedNpcState* st = findProvokedState(target);
    uint64_t tmk = getEntityModel64(target);
    int tcat = CAT_STREET, tterr = 0;
    std::string tfac;
    classifyModel(tmk, false, PLAYER::GET_PLAYER_WANTED_LEVEL(me), 0, tcat, tterr, tfac);

    // 3. Se o NPC estava irritado, reduz a tensao com feedback imediato!
    if (st && st->anger > 0) {
        st->lastTouchMs = now;
        st->anger = (st->anger > g_cfg.defuseStep) ? (st->anger - g_cfg.defuseStep) : 0;
        if (st->anger == 0) {
            st->calmed = true;
            st->turnedHostile = false;
            if (nativeExists(0xE9500D321E10C3EDull)) TASK::CLEAR_PED_TASKS(target, TRUE, FALSE);
            adjustHonor(+2, nullptr);
            pushToast("AMENIZANDO",
                      tr("NPC Acalmado", "NPC Calmed Down", "NPC Calmado", "PNJ Apaise", "NPC Beruhigt"),
                      tr("A tensao zerou e ele ficou de boa.", "Tension dropped to zero.", "La tension bajo a cero.", "La tension est retombe.", "Spannung abgebaut."),
                      leonida::kColHonorGood, 2500, true);
        } else {
            char body[120];
            std::snprintf(body, sizeof(body), "%s (%d%%)", angerStageLabelLang(g_cfg.language, st->anger), st->anger);
            pushToast("AMENIZANDO",
                      tr("Acalmando NPC...", "Calming NPC...", "Calmando NPC...", "Apaisement...", "Beruhige NPC..."),
                      body, leonida::kColHonorGood, 2200, true);
        }
        return;
    }

    // 4. Amizade Seletiva (Policiais e Lojistas viram Aliados com bolinha azul em 2 cumprimentos!)
    if (!st) {
        if (g_provokedNpcs.size() >= 16) g_provokedNpcs.erase(g_provokedNpcs.begin());
        g_provokedNpcs.push_back({target, 0, now, now, false, true});
    } else {
        st->calmed = true;
        st->lastTouchMs = now;
    }

    if (tcat == CAT_POLICE || tcat == CAT_SHOP) {
        AllyNpc* ally = findAllyByPed(target);
        if (!ally) {
            if (g_allies.size() >= 10) {
                if (g_allies.front().markerId >= 0) vhMapMarkerRemove(g_allies.front().markerId);
                g_allies.erase(g_allies.begin());
            }
            g_allies.push_back(AllyNpc{target, tmk, tcat, 30, -1, 0});
            ally = &g_allies.back();
        } else {
            ally->friendship = clampInt(ally->friendship + 30, 0, 100);
        }

        // Cumprimentar lojista banido tambem desbloqueia a loja!
        if (tcat == CAT_SHOP && isShopBannedModel(tmk) && ally->friendship >= 60) {
            g_bannedShopModels.erase(std::remove(g_bannedShopModels.begin(), g_bannedShopModels.end(), tmk), g_bannedShopModels.end());
            requestSave(false);
        }

        if (ally->friendship >= 60 && ally->markerId < 0) {
            ally->markerId = vhMapMarkerAddForEntity(target, VH_MARKER_FRIENDLY);
            adjustHonor(+4, tr("Novo aliado conquistado", "New ally befriended", "Nuevo aliado", "Nouvel allie", "Neuer Verbuendeter"));
            pushToast("AMIZADE",
                      tcat == CAT_POLICE
                          ? tr("Policial Aliado!", "Police Ally!", "Policia Aliado!", "Policier Allie!", "Polizei-Verbuendeter!")
                          : tr("Lojista Aliado!", "Shopkeeper Ally!", "Comerciante Aliado!", "Commercant Allie!", "Haendler-Verbuendeter!"),
                      tr("Marcado em azul — vai te defender de agressores.", "Marked in blue — will defend you nearby.",
                         "Marcado en azul — te defendera.", "Marque en bleu — vous defendra.", "Blau markiert — verteidigt dich."),
                      leonida::kColNemesisAlly, 3800, true);
        } else {
            char body[120];
            std::snprintf(body, sizeof(body), "%s: %d%% (60%% = %s)",
                          tr("Simpatia", "Rapport", "Afinidad", "Sympathie", "Sympathie"),
                          ally->friendship,
                          tr("Aliado", "Ally", "Aliado", "Allie", "Verbuendeter"));
            pushToast("AMIZADE",
                      tcat == CAT_POLICE
                          ? tr("Cumprimentou Policial", "Greeted Officer", "Saludaste al Policia", "Policier Salue", "Polizist Gegruesst")
                          : tr("Cumprimentou Lojista", "Greeted Shopkeeper", "Saludaste al Comerciante", "Commercant Salue", "Haendler Gegruesst"),
                      body, leonida::kColNemesisAlly, 2400, true);
        }
    } else if (!stoppedCall) {
        adjustHonor(+1, nullptr);
        pushToast("AMENIZANDO",
                  tr("Cumprimento Amigavel", "Friendly Greeting", "Saludo Amistoso", "Salut Amical", "Freundlicher Gruss"),
                  tr("NPC ficou tranquilo com voce.", "NPC is chill with you.", "El NPC esta tranquilo.", "Le PNJ est detendu.", "NPC ist entspannt."),
                  leonida::kColHonorGood, 2000, true);
    }
}

static void applyProvocationToPed(Ped target, Ped me, int curTerr, int wanted, int deltaAnger, ULONGLONG now, bool manualPress) {
    if (!g_cfg.provokeEnabled) return;
    if (!target.valid() || !ENTITY::DOES_ENTITY_EXIST(target) || target == me || isPedDefeated(target)) return;
    if (isMissionEntitySafe(target) || isPlayerProtectedByInteriorOrMission(me)) return;
    if (g_activeRivalIdx >= 0 && target == g_activePed) return;

    pruneAndCoolProvokedNpcs(now);
    ProvokedNpcState* st = findProvokedState(target);
    if (!st) {
        if (g_provokedNpcs.size() >= 16) g_provokedNpcs.erase(g_provokedNpcs.begin());
        g_provokedNpcs.push_back({target, 0, now, now, false, false});
        st = &g_provokedNpcs.back();
    }
    if (st->turnedHostile) return;

    int prevAnger   = st->anger;
    st->calmed      = false;
    st->anger       = clampInt(st->anger + deltaAnger, 0, 100);
    st->lastTouchMs = now;
    st->lastDecayMs = now;

    if (st->anger < 100) {
        if (st->anger >= 25 && nativeExists(0xEEACAC53A52DC2BFull)) {
            TASK::TASK_TURN_PED_TO_FACE_ENTITY(target, me, 3000, 0.0f, 0.0f, 0.0f);
        }
        // Efeito Lenda Viva: NPCs comuns podem entrar em panico ao reconhecer sua infamia
        if (g_cfg.livingLegend && manualPress && prevAnger < 35 && st->anger >= 25 &&
            (g_killsGangs[curTerr] >= 4 || g_killsPolice >= 4 || g_honor <= -40)) {
            uint64_t lmk = getEntityModel64(target);
            int lcat = CAT_STREET, lterr = curTerr;
            std::string lfac;
            classifyModel(lmk, false, wanted, curTerr, lcat, lterr, lfac);
            if ((lcat == CAT_STREET || lcat == CAT_GANG) && (nextRand64() % 100) < 48) {
                st->calmed = true;
                st->anger = 0;
                if (nativeExists(0x9202831602BAE8A5ull)) TASK::TASK_FLEE_PED(target, me, 0, -1);
                pushToast("LENDA VIVA",
                          tr("Lenda Viva: NPC Fugiu!", "Living Legend: NPC Fled!", "Leyenda Viva: NPC Huyo!", "Legende Vivante: Fuite!", "Lebende Legende: Flucht!"),
                          tr("Sua reputacao em Leonida causou panico.", "Your infamy in Leonida caused panic.",
                             "Tu reputacion causo panico.", "Votre reputation a seme la panique.", "Dein Ruf loeste Panik aus."),
                          leonida::kColHonorBad, 3200, true);
                return;
            }
        }

        // Feedback instantaneo in-place em TODO aperto manual de T/LT+X (ou cruzamento de estagio por mira)
        bool crossedStage = (prevAnger < 30 && st->anger >= 30) || (prevAnger < 65 && st->anger >= 65);
        if (manualPress || crossedStage) {
            char body[140];
            std::snprintf(body, sizeof(body), "%s: %d%% | [%s / LT+A] %s",
                          angerStageLabelLang(g_cfg.language, st->anger), st->anger,
                          vkKeyLabel(g_cfg.defuseKeyVk),
                          tr("Acalmar", "Defuse", "Calmar", "Apaiser", "Beruhigen"));
            pushToast("TENSAO",
                      tr("Provocando NPC", "Provoking NPC", "Provocando NPC", "Provocation PNJ", "Provoziere NPC"),
                      body, leonida::kColHonorBad, 2500, manualPress);
        }
        return;
    }

    // Atingiu 100% HOSTIL!
    st->turnedHostile = true;
    adjustHonor(-4, nullptr);

    uint64_t mk = getEntityModel64(target);
    int cat = CAT_STREET, rTerr = curTerr;
    std::string facHint;
    classifyModel(mk, false, wanted, curTerr, cat, rTerr, facHint);

    if (cat == CAT_SHOP) banShopModel(mk);

    // Civis/Lojistas com medo chamam a VCPD com barra 3D interrompivel de 3.5s
    if ((cat == CAT_STREET || cat == CAT_SHOP) && (g_killsStreet >= 2 || g_killsShop >= 1 || g_honor <= -20)) {
        if (nativeExists(0x9202831602BAE8A5ull)) TASK::TASK_FLEE_PED(target, me, 0, -1);
        bool alreadyCalling = false;
        for (const auto& pc : g_pendingPoliceCalls) if (pc.caller == target) { alreadyCalling = true; break; }
        if (!alreadyCalling) {
            if (g_pendingPoliceCalls.size() >= 6) g_pendingPoliceCalls.erase(g_pendingPoliceCalls.begin());
            g_pendingPoliceCalls.push_back(PendingPoliceCall{
                target, cat, facHint, now, now + static_cast<ULONGLONG>(g_cfg.callWindowMs)
            });
        }
        char callBody[150];
        std::snprintf(callBody, sizeof(callBody), "[%s / LT+A] %s %.1fs!",
                      vkKeyLabel(g_cfg.defuseKeyVk),
                      tr("Acalme ou impeca em", "Defuse or stop within", "Calma o impide en", "Apaisez ou stoppez en", "Stoppe den Anruf in"),
                      static_cast<float>(g_cfg.callWindowMs) / 1000.0f);
        pushToast("POLICIA",
                  cat == CAT_SHOP
                      ? tr("Lojista ligando p/ VCPD!", "Shopkeeper calling VCPD!", "Comerciante llamando a VCPD!", "Commercant appelle VCPD!", "Haendler ruft VCPD!")
                      : tr("Civil ligando p/ VCPD!", "Civilian calling VCPD!", "Civil llamando a VCPD!", "Civil appelle VCPD!", "Zivilist ruft VCPD!"),
                  callBody, leonida::kColPolice, static_cast<ULONGLONG>(g_cfg.callWindowMs), true);
        return;
    }

    clearActiveRival(false);
    int idx = promoteOrCaptureWorldNpc(target, mk, cat, rTerr, facHint, "rancor", "Provocado ate perder a paciencia", false, CAUSE_NONE);
    engageActiveNemesisEncounter(idx, target, me, false);
}

// ---- Controle Unificado (Xbox + DualSense via ViceHook getPadState) --------

static void pollMergedGamepad(ULONGLONG now) {
    VhPad pad{};
    if (!leonida::readMergedPad(&pad)) {
        g_prevPadButtons = 0;
        return;
    }
    WORD cur = pad.buttons;
    WORD justPressed = static_cast<WORD>(cur & ~g_prevPadButtons);
    g_prevPadButtons = cur;

    // Atalho universal no controle para abrir/fechar o Dossie: LB + D-Pad Baixo
    if ((cur & leonida::kPadLB) && (justPressed & leonida::kPadDDown) && (now - g_lastPadNavMs >= 280)) {
        g_lastPadNavMs = now;
        g_menuOpen = !g_menuOpen;
        g_menuView = VIEW_MAIN;
        g_confirmReset = false;
        return;
    }

    if (g_menuOpen) {
        return; // Navegacao do menu e tratada via VK_GAMEPAD_* em onKey + fallback abaixo
    }

    // Interacoes fora do menu: LT + X (Provocar / Humilhar) e LT + A (Acalmar / Poupar)
    if (pad.leftTrigger >= 60 && (now - g_lastPadActionMs >= 320)) {
        if (justPressed & leonida::kPadX) {
            g_pendingProvoke = true;
            g_lastPadActionMs = now;
        } else if (justPressed & leonida::kPadA) {
            g_pendingDefuse = true;
            g_lastPadActionMs = now;
        }
    }
}

static Entity getPlayerAimedPed(Ped me) {
    Entity aimed{};
    BOOL hasTarget = FALSE;
    if (nativeExists(0xF47CF152597E83EEull)) {
        hasTarget = PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(0, reinterpret_cast<uint64_t>(&aimed));
    }
    if (!hasTarget && nativeExists(0x6637598F5199C222ull)) {
        hasTarget = PLAYER::GET_PLAYER_TARGET_ENTITY(0, reinterpret_cast<uint64_t>(&aimed));
    }
    if (!hasTarget || !aimed.valid() || !ENTITY::DOES_ENTITY_EXIST(aimed) || aimed == me) return Entity{};
    if (nativeExists(0xD225B15A307E896Eull) && !ENTITY::IS_ENTITY_A_PED(aimed)) return Entity{};
    if (ENTITY::IS_ENTITY_DEAD(aimed)) return Entity{};
    return aimed;
}

static Ped resolveInteractionTarget(Ped me, const Vector3& myPos, Entity aimed) {
    if (aimed.valid() && ENTITY::DOES_ENTITY_EXIST(aimed)) return aimed;
    if (nativeExists(0x58807E9B3CC54789ull)) {
        Ped nearest{};
        BOOL found = PED::GET_CLOSEST_PED(myPos, 11.0f, TRUE, TRUE, reinterpret_cast<uint64_t>(&nearest), FALSE, TRUE, -1, 0);
        if (found && nearest.valid() && ENTITY::DOES_ENTITY_EXIST(nearest) && nearest != me && !ENTITY::IS_ENTITY_DEAD(nearest)) {
            return nearest;
        }
    }
    return Ped{};
}

// ---- Ticks de Simulacao de Mundo -------------------------------------------

static void tickPendingPoliceCalls(Ped me, int wanted, ULONGLONG now) {
    for (size_t i = 0; i < g_pendingPoliceCalls.size(); ) {
        const PendingPoliceCall& pc = g_pendingPoliceCalls[i];
        if (!pc.caller.valid() || !ENTITY::DOES_ENTITY_EXIST(pc.caller) || isPedDefeated(pc.caller)) {
            pushToast("POLICIA",
                      tr("Denuncia Impedida!", "911 Call Silenced!", "Denuncia Impedida!", "Appel Stoppe!", "Notruf Gestoppt!"),
                      tr("A testemunha nao completou a chamada.", "Witness failed to finish the call.",
                         "El testigo no completo la llamada.", "Le temoin n'a pas fini l'appel.", "Zeuge konnte nicht anrufen."),
                      leonida::kColHonorGood, 2600, true);
            g_pendingPoliceCalls.erase(g_pendingPoliceCalls.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        if (now >= pc.triggerAtMs) {
            if (wanted < 1 && nativeExists(0x88C97E5E37D82C5Full)) {
                PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(me, 1);
            }
            pushToast("POLICIA",
                      tr("VCPD Acionada (1 Estrela)", "VCPD Dispatched (1 Star)", "VCPD Alertada (1 Estrella)", "VCPD Alerte (1 Etoile)", "VCPD Alarmiert (1 Stern)"),
                      pc.category == CAT_SHOP
                          ? tr("Denuncia concluida e loja bloqueada.", "Call completed & shop locked.", "Tienda bloqueada.", "Boutique bloquee.", "Laden gesperrt.")
                          : tr("Patrulhas na area.", "Patrols alerted nearby.", "Patrullas en camino.", "Patrouilles proches.", "Streifen alarmiert."),
                      leonida::kColPolice, 3800, true);
            pushNews("[VCPD] Denuncia concluida por " + pc.facHint + " (1 estrela)");
            g_pendingPoliceCalls.erase(g_pendingPoliceCalls.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        ++i;
    }
}

static void tickMemoryDecay(ULONGLONG now) {
    int elapsedHours = 0;
    bool hasClock = nativeExists(0x3ABB7F5A20D02869ull) && nativeExists(0x3D4E6E6637D30DF7ull);
    if (hasClock) {
        int day = CLOCK::GET_CLOCK_DAY_OF_MONTH();
        int hr  = CLOCK::GET_CLOCK_HOURS();
        int curTotal = day * 24 + hr;
        if (g_lastDecayClockHours < 0) {
            g_lastDecayClockHours = curTotal;
            g_lastDecayRealMs = now;
            return;
        }
        int diff = curTotal - g_lastDecayClockHours;
        if (diff < 0) diff += 30 * 24;
        if (diff >= g_cfg.memoryDecayHours) {
            elapsedHours = diff;
            g_lastDecayClockHours = curTotal;
            g_lastDecayRealMs = now;
        }
    }
    ULONGLONG fallbackMs = static_cast<ULONGLONG>(g_cfg.memoryDecayHours) * 120000ULL;
    if (elapsedHours == 0 && g_lastDecayRealMs > 0 && (now - g_lastDecayRealMs >= fallbackMs)) {
        elapsedHours = g_cfg.memoryDecayHours;
        g_lastDecayRealMs = now;
    }
    if (elapsedHours <= 0) return;

    bool changed = false;
    for (size_t i = 0; i < g_rivals.size(); ++i) {
        if (static_cast<int>(i) == g_activeRivalIdx || g_rivals[i].status == STATUS_DEAD) continue;
        if (g_rivals[i].revenge > 10) {
            g_rivals[i].revenge = std::max(10, g_rivals[i].revenge - 8);
            changed = true;
        }
    }
    if (g_killsPolice > 0)    { --g_killsPolice; changed = true; }
    if (g_killsShop > 0)      { --g_killsShop; changed = true; }
    if (g_killsStreet > 0)    { --g_killsStreet; changed = true; }
    if (g_killsIllegalOp > 0) { --g_killsIllegalOp; changed = true; }
    if (g_killsMission > 0)   { --g_killsMission; changed = true; }
    for (int t = 0; t < 5; ++t) if (g_killsGangs[t] > 0) { --g_killsGangs[t]; changed = true; }
    if (!g_bannedShopModels.empty()) {
        g_bannedShopModels.erase(g_bannedShopModels.begin());
        changed = true;
    }
    g_core.applyDecay();
    if (changed) requestSave(false);
}

static void performTruceAndRedemption() {
    for (auto& r : g_rivals) {
        if (r.status == STATUS_DEAD) continue;
        r.revenge = std::max(10, r.revenge - 35);
        if (r.status == STATUS_HUNTED) r.status = STATUS_ACTIVE;
    }
    g_killsPolice /= 2;
    g_killsShop /= 2;
    g_killsStreet /= 2;
    g_killsIllegalOp /= 2;
    g_killsMission /= 2;
    for (int t = 0; t < 5; ++t) g_killsGangs[t] /= 2;
    g_bannedShopModels.clear();
    g_pendingPoliceCalls.clear();
    if (g_honor < 0) adjustHonor(+12, nullptr);
    requestSave(true);
    pushNews(tr("[TREGUA] Tensao com faccoes reduzida e lojas desbloqueadas.",
                "[TRUCE] Faction heat cooled & shops unlocked.",
                "[TREGUA] Tension calmada y tiendas desbloqueadas.",
                "[TREVE] Tensions apaisees & boutiques debloquees.",
                "[WAFFENRUHE] Spannung gesenkt & Laeden entsperrt."));
    pushToast("TREGUA",
              tr("Tregua Geral Concluida", "General Truce Declared", "Tregua General", "Treve Generale", "Allgemeine Waffenruhe"),
              tr("Faccoes esfriadas e todas as lojas liberadas.", "Factions cooled & all shops unlocked.",
                 "Bandas calmadas y tiendas abiertas.", "Factions apaisees & magasins ouverts.", "Fraktionen beruhigt & Laeden offen."),
              leonida::kColHonorGood, 3600, true);
}

static void monitorWorldAndNemesis() {
    Ped me = PLAYER::PLAYER_PED_ID();
    bool playerDead = ENTITY::IS_ENTITY_DEAD(me) != FALSE;
    int wanted = PLAYER::GET_PLAYER_WANTED_LEVEL(me);
    Vector3 myPos = ENTITY::GET_ENTITY_COORDS(me, TRUE);
    int curTerr = detectTerritoryFromCoords(myPos);
    ULONGLONG now = GetTickCount64();
    bool protectedCtx = isPlayerProtectedByInteriorOrMission(me);

    // Tick 60fps: controle, janela de nocaute, chamadas 911, bloqueio de loja e debounce de save
    pollMergedGamepad(now);
    tickPendingPoliceCalls(me, wanted, now);
    tickDebouncedSave(now);

    // 0a. Janela de Escolha Moral no Nocaute (Poupar Y / Humilhar T / Executar com tiro)
    if (g_koChoice.active) {
        if (!g_koChoice.ped.valid() || !ENTITY::DOES_ENTITY_EXIST(g_koChoice.ped)) {
            resolveKnockoutChoice(3);
        } else if (ENTITY::IS_ENTITY_DEAD(g_koChoice.ped) != FALSE) {
            g_pendingProvoke = false;
            g_pendingDefuse  = false;
            resolveKnockoutChoice(2); // Executado!
        } else if (g_pendingDefuse) {
            g_pendingDefuse = false;
            resolveKnockoutChoice(0); // Poupado!
        } else if (g_pendingProvoke) {
            g_pendingProvoke = false;
            resolveKnockoutChoice(1); // Humilhado!
        } else if (now >= g_koChoice.expiresAtMs) {
            resolveKnockoutChoice(3); // Nocaute padrao
        }
        return;
    }

    // 0b. Interacao T / Y ou mira prolongada
    if (!playerDead && !g_menuOpen) {
        Entity aimed = getPlayerAimedPed(me);
        if (g_pendingDefuse) {
            g_pendingDefuse = false;
            g_lastAimProvokeMs = now;
            Ped target = resolveInteractionTarget(me, myPos, aimed);
            if (target.valid()) applyDefuseToPed(target, me, now);
        } else if (g_pendingProvoke) {
            g_pendingProvoke = false;
            if (g_cfg.provokeEnabled && !protectedCtx && (now - g_lastManualProvokeMs >= 700)) {
                g_lastManualProvokeMs = now;
                Ped target = resolveInteractionTarget(me, myPos, aimed);
                if (target.valid() && !isMissionEntitySafe(target)) {
                    applyProvocationToPed(target, me, curTerr, wanted, g_cfg.provokeStep, now, true);
                }
            }
        } else if (g_cfg.provokeEnabled && !protectedCtx && aimed.valid() &&
                   !isMissionEntitySafe(aimed) && (now - g_lastAimProvokeMs >= 3200)) {
            g_lastAimProvokeMs = now;
            applyProvocationToPed(aimed, me, curTerr, wanted, 8, now, false);
        }
    }

    // 0c. Lojista banido proximo (<= 4.5m) recusa atendimento
    if (!playerDead && !g_bannedShopModels.empty() && nativeExists(0x58807E9B3CC54789ull)) {
        Ped nearShop{};
        if (PED::GET_CLOSEST_PED(myPos, 4.5f, TRUE, TRUE, reinterpret_cast<uint64_t>(&nearShop), FALSE, TRUE, -1, 0) &&
            nearShop.valid() && ENTITY::DOES_ENTITY_EXIST(nearShop) && !ENTITY::IS_ENTITY_DEAD(nearShop)) {
            if (isShopBannedModel(getEntityModel64(nearShop))) {
                vhBlockGameKey(0x45); // E
                vhBlockGameKey(0x46); // F
                blockGameInput(VH_BLOCK_PAD_NAV);
                if (now - g_lastShopBanWarnMs > 4500) {
                    g_lastShopBanWarnMs = now;
                    char body[140];
                    std::snprintf(body, sizeof(body), "[%s / LT+A] %s",
                                  vkKeyLabel(g_cfg.defuseKeyVk),
                                  tr("Cumprimente p/ fazer as pazes ou use Tregua (F8).",
                                     "Greet to make peace or use Truce (F8).",
                                     "Saluda para hacer las paces o usa Tregua (F8).",
                                     "Saluez pour faire la paix ou Treve (F8).",
                                     "Gruesse fuer Frieden oder Waffenruhe (F8)."));
                    pushToast("LOJA",
                              tr("Lojista recusou atendimento!", "Shopkeeper refused service!",
                                 "Comerciante rechazo atenderte!", "Service refuse!", "Bedienung verweigert!"),
                              body, leonida::kColNemesisHostile, 3600, true);
                }
            }
        }
    }

    // Tick desacoplado de mundo (padrao 350ms)
    if (now - g_lastLogicTickMs < static_cast<ULONGLONG>(g_cfg.logicTickMs)) {
        return;
    }
    g_lastLogicTickMs = now;

    pruneAndCoolProvokedNpcs(now);
    tickMemoryDecay(now);

    // 0d. Defesa automatica de Aliados + Escala Policial em perseguicao
    if (!playerDead) {
        if (!g_allies.empty() && (now - g_lastAllyAssistScanMs >= 1200) && nativeExists(0x8173B594DC070A03ull)) {
            g_lastAllyAssistScanMs = now;
            struct { int count; int pad; Entity peds[24]; } nb{};
            nb.count = 24;
            PED::GET_PED_NEARBY_PEDS(me, reinterpret_cast<uint64_t>(&nb), -1);
            int n = (nb.count > 0 && nb.count <= 24) ? nb.count : 24;
            Ped aggressor{};
            for (int i = 0; i < n; ++i) {
                Ped p = nb.peds[i];
                if (!p.valid() || !ENTITY::DOES_ENTITY_EXIST(p) || p == me || ENTITY::IS_ENTITY_DEAD(p)) continue;
                if (findAllyByPed(p) != nullptr) continue;
                if (nativeExists(0x9959D871B7A60E03ull) && PED::IS_PED_IN_COMBAT(p, me)) {
                    aggressor = p;
                    break;
                }
            }
            if (aggressor.valid()) {
                for (auto& a : g_allies) {
                    if (a.friendship < 60 || (now - a.lastAssistMs < 6000)) continue;
                    Vector3 ap = ENTITY::GET_ENTITY_COORDS(a.ped, TRUE);
                    float dx = ap.x - myPos.x, dy = ap.y - myPos.y;
                    if (dx * dx + dy * dy <= 45.0f * 45.0f) {
                        a.lastAssistMs = now;
                        vhGiveWeapon(a.ped, (a.category == CAT_POLICE) ? kWeaponPistol : kWeaponShotgun);
                        if (nativeExists(0xF8453B7B0E991B7Bull)) TASK::TASK_COMBAT_PED(a.ped, aggressor, 0, 0, 16, 0);
                        pushToast("ALIADO",
                                  a.category == CAT_POLICE
                                      ? tr("Policial aliado te defendeu!", "Police ally defended you!", "Policia aliado te defendio!", "Policier allie vous defend!", "Polizei-Verbuendeter hilft!")
                                      : tr("Lojista aliado te defendeu!", "Shop ally defended you!", "Comerciante aliado te defendio!", "Commercant allie vous defend!", "Haendler-Verbuendeter hilft!"),
                                  tr("Entrou no combate ao seu lado.", "Engaged nearby attacker.", "Ataco al agresor.", "Attaque l'agresseur.", "Greift Angreifer an."),
                                  leonida::kColNemesisAlly, 3200, true);
                    }
                }
            }
        }

        if (wanted >= 1 && (now - g_lastPoliceLinkScanMs >= 2500)) {
            g_lastPoliceLinkScanMs = now;
            int maxLinked = wanted + 1;
            for (size_t i = 0; i < g_linkedChaseCops.size(); ) {
                Ped cp = g_linkedChaseCops[i];
                if (!cp.valid() || !ENTITY::DOES_ENTITY_EXIST(cp)) {
                    g_linkedChaseCops.erase(g_linkedChaseCops.begin() + static_cast<std::ptrdiff_t>(i));
                    continue;
                }
                if (isPedDefeated(cp)) {
                    bool ko = isPedKnockedOut(cp);
                    g_killsPolice += 1;
                    adjustHonor(ko ? -2 : -6, nullptr);
                    g_linkedChaseCops.erase(g_linkedChaseCops.begin() + static_cast<std::ptrdiff_t>(i));
                    continue;
                }
                ++i;
            }
            if (static_cast<int>(g_linkedChaseCops.size()) < maxLinked && nativeExists(0x8173B594DC070A03ull)) {
                struct { int count; int pad; Entity peds[24]; } nb{};
                nb.count = 24;
                PED::GET_PED_NEARBY_PEDS(me, reinterpret_cast<uint64_t>(&nb), -1);
                int n = (nb.count > 0 && nb.count <= 24) ? nb.count : 24;
                for (int i = 0; i < n && static_cast<int>(g_linkedChaseCops.size()) < maxLinked; ++i) {
                    Ped p = nb.peds[i];
                    if (!p.valid() || !ENTITY::DOES_ENTITY_EXIST(p) || p == me || ENTITY::IS_ENTITY_DEAD(p)) continue;
                    bool already = false;
                    for (Ped ex : g_linkedChaseCops) if (ex == p) { already = true; break; }
                    if (already || findAllyByPed(p) != nullptr) continue;
                    uint64_t mk = getEntityModel64(p);
                    int ccat = CAT_STREET, cterr = curTerr;
                    std::string cfac;
                    classifyModel(mk, false, wanted, curTerr, ccat, cterr, cfac);
                    if (ccat == CAT_POLICE) {
                        g_linkedChaseCops.push_back(p);
                        if (nativeExists(0xF8453B7B0E991B7Bull)) TASK::TASK_COMBAT_PED(p, me, 0, 0, 16, 0);
                    }
                }
            }
        } else if (wanted == 0 && !g_linkedChaseCops.empty()) {
            g_linkedChaseCops.clear();
        }
    }

    // 1. Jogador derrubado -> Rival sobe de patente e ganha traco Implacavel!
    if (playerDead && !g_playerWasDead) {
        g_playerWasDead = true;
        if (g_activeRivalIdx >= 0 && g_activeRivalIdx < static_cast<int>(g_rivals.size())) {
            RivalProfile& r = g_rivals[g_activeRivalIdx];
            r.rank = clampInt(r.rank + 1, 1, 4);
            r.killsOnPlayer += 1;
            r.revenge = clampInt(r.revenge + 25, 0, 100);
            registerDefeatAdaptation(r, CAUSE_KILLED_PLAYER);
            g_core.pushEvent(r, rankLabelLang(g_cfg.language, r.category, r.rank),
                             "matou_jogador", "Derrubou o jogador em " + std::string(territoryName(curTerr)));
            pushNews("[DERROTA] " + r.name + " subiu para " + rankLabelLang(g_cfg.language, r.category, r.rank));
            pushToast("DERROTA",
                      r.name + " — " + dynamicTitleForRival(g_cfg.language, r),
                      std::string(tr("Subiu para ", "Promoted to ", "Subio a ", "Promu ", "Befoerdert zu ")) +
                          rankLabelLang(g_cfg.language, r.category, r.rank) + "!",
                      leonida::kColNemesisHostile, 4200, true);
            clearActiveRival(false);
            requestSave(true);
        } else if (nativeExists(0x147B8D736C3749B2ull)) {
            Entity killer = PED::GET_PED_SOURCE_OF_DEATH(me);
            if (killer.valid() && ENTITY::DOES_ENTITY_EXIST(killer) && killer != me && !isProtectedStoryPed(killer, curTerr, wanted)) {
                uint64_t km = getEntityModel64(killer);
                int cat = CAT_STREET, rTerr = curTerr;
                std::string facHint;
                classifyModel(km, isMissionEntitySafe(killer), wanted, curTerr, cat, rTerr, facHint);
                int idx = promoteOrCaptureWorldNpc(killer, km, cat, rTerr, facHint, "matou_jogador",
                                                   "Eliminou o jogador em " + std::string(territoryName(curTerr)),
                                                   true, CAUSE_KILLED_PLAYER);
                const RivalProfile& nr = g_rivals[idx];
                pushToast("NOVO NEMESIS",
                          nr.name + " (" + nr.faction + ")",
                          std::string(tr("Te derrubou e virou ", "Took you down -> ", "Te derribo -> ", "Vous a abattu -> ", "Besiegte dich -> ")) +
                              rankLabelLang(g_cfg.language, nr.category, nr.rank),
                          categoryAccentColor(nr.category), 4200, true);
                requestSave(true);
            }
        }
        return;
    }
    if (!playerDead) g_playerWasDead = false;

    // 2. Monitorar Rival Ativo (Fuga, Nocaute com Escolha Moral, Morte com Bounty, Despawn > 155m)
    if (g_activeRivalIdx >= 0 && g_activeRivalIdx < static_cast<int>(g_rivals.size())) {
        RivalProfile& r = g_rivals[g_activeRivalIdx];
        if (!g_activePed.valid() || !ENTITY::DOES_ENTITY_EXIST(g_activePed)) {
            r.revenge = clampInt(r.revenge + (g_activeFleeing ? 18 : 10), 0, 100);
            g_core.pushEvent(r, rankLabelLang(g_cfg.language, r.category, r.rank),
                             "fuga", "Escapou vivo em " + std::string(territoryName(curTerr)));
            pushNews("[FUGA] " + r.name + " escapou vivo!");
            pushToast("FUGA",
                      r.name + " — " + tr("Escapou Vivo!", "Escaped Alive!", "Escapo Vivo!", "S'est Echappe!", "Lebend Entkommen!"),
                      tr("Guardou rancor para o proximo encontro.", "Holds a grudge for your next clash.",
                         "Guardo rencor.", "Garde rancune.", "Hegt Groll fuers naechste Mal."),
                      leonida::kColHonorBad, 3400, true);
            clearActiveRival(false);
            requestSave(false);
            return;
        }

        if (isPedDefeated(g_activePed)) {
            bool knockedOut = isPedKnockedOut(g_activePed) && (ENTITY::IS_ENTITY_DEAD(g_activePed) == FALSE);
            if (knockedOut) {
                // Abre a Janela de Escolha Moral de 6.5s (Poupar Y / Humilhar T / Executar)
                if (nativeExists(0xE9500D321E10C3EDull)) TASK::CLEAR_PED_TASKS(g_activePed, FALSE, FALSE);
                g_koChoice.active      = true;
                g_koChoice.rivalIdx    = g_activeRivalIdx;
                g_koChoice.ped         = g_activePed;
                g_koChoice.expiresAtMs = now + 6500;
                return;
            }

            // Derrota letal: detecta causa exata (tiro vs atropelamento), dropa bounty e adapta para retorno ou sucessao!
            int cause = detectDefeatCause(g_activePed, me, false);
            r.scars += 1;
            r.revenge = clampInt(r.revenge + 14, 0, 100);
            registerDefeatAdaptation(r, cause);

            incrementFactionKillCount(r.category, r.territory);
            if (r.category == CAT_GANG || r.category == CAT_ILLEGAL_OP) {
                adjustHonor(+4, nullptr);
                if (g_killsGangs[curTerr] > 1) --g_killsGangs[curTerr];
            } else if (r.category == CAT_POLICE || r.category == CAT_SHOP) {
                adjustHonor(-4, nullptr);
            }
            if (r.temperament == TEMP_LOYAL) {
                for (auto& ally : g_rivals) {
                    if (ally.id != r.id && ally.status != STATUS_DEAD && ally.category == r.category) {
                        ally.revenge = clampInt(ally.revenge + 8, 0, 100);
                    }
                }
            }

            const char* kindStr = (cause == CAUSE_VEHICLE) ? "atropelado" : "dano_tiro";
            g_core.pushEvent(r, rankLabelLang(g_cfg.language, r.category, r.rank),
                             kindStr, "Abatido em " + std::string(territoryName(curTerr)));
            pushNews("[DERROTADO] " + r.name + " (" + dynamicTitleForRival(g_cfg.language, r) + ") — Bounty $" + std::to_string(r.bountyDollars()));
            triggerSuccessionIfLeader(r, false);

            char body[160];
            std::snprintf(body, sizeof(body), "%s ($%d) | %s",
                          tr("Recompensa no corpo", "Cash dropped on body", "Botin en el cuerpo", "Prime au sol", "Kopfgeld am Boden"),
                          r.bountyDollars(),
                          tr("Pressao local reduzida", "Local heat cooled", "Presion reducida", "Pression reduite", "Druck gesenkt"));
            pushToast("VITORIA",
                      r.name + " — " + tr("Nemesis Derrotado!", "Nemesis Defeated!", "Nemesis Derrotado!", "Nemesis Vaincu!", "Nemesis Besiegt!"),
                      body, leonida::kColHonorGood, 3800, true);
            if (r.category == CAT_ILLEGAL_OP) {
                g_lastOpBossDefeatedMs = now;
                g_lastOpBossPos = myPos;
            }
            clearActiveRival(false);
            requestSave(false);
            return;
        }

        // Despawn limpo se ficar > 155m por 10s
        Vector3 rPos = ENTITY::GET_ENTITY_COORDS(g_activePed, TRUE);
        float rdx = rPos.x - myPos.x, rdy = rPos.y - myPos.y;
        if (rdx * rdx + rdy * rdy > 155.0f * 155.0f) {
            if (g_activeFarSinceMs == 0) g_activeFarSinceMs = now;
            else if (now - g_activeFarSinceMs >= 10000) {
                clearActiveRival(false);
                return;
            }
        } else {
            g_activeFarSinceMs = 0;
        }

        // Moral em Combate: Covardes fogem com vida < 35%
        if (g_cfg.combatMorale && !g_activeFleeing && r.temperament == TEMP_COWARD &&
            nativeExists(0x158C3F087DC97878ull) && nativeExists(0x9202831602BAE8A5ull)) {
            int curHp = ENTITY::GET_ENTITY_HEALTH(g_activePed);
            if (curHp > 0 && curHp < (g_activeMaxHp * 35 / 100)) {
                g_activeFleeing = true;
                TASK::TASK_FLEE_PED(g_activePed, me, 0, -1);
                setOverheadBark(g_activePed,
                                tr("\"Para! A gente se tromba depois!\"", "\"Back off! This isn't over!\"",
                                   "\"Basta! Nos veremos luego!\"", "\"Recule! Ce n'est pas fini!\"", "\"Genug! Wir sehen uns wieder!\""),
                                leonida::kColHonorBad, 3200);
                pushNews("[MORAL] " + r.name + " entrou em panico e fugiu!");
                pushToast("MORAL",
                          r.name + " — " + tr("Moral Quebrada!", "Morale Broken!", "Moral Rota!", "Moral Brise!", "Moral Gebrochen!"),
                          tr("Entrou em panico e esta fugindo!", "Panicked and is fleeing combat!",
                             "Entro en panico y huye!", "Panique et fuit le combat!", "Geriet in Panik und flieht!"),
                          leonida::kColHonorBad, 3200, true);
            }
        }
        return;
    }

    // 2b. Chefe Nemesis Garantido em Operacoes Ilegais: detecta tanto modelos conhecidos quanto qualquer guarda armado/hostil
    // de script em Operacao Ilegal (via GET_PED_NEARBY_PEDS + GET_CLOSEST_PED + mira), inclusive em interiores!
    bool storyMissionNow = g_cfg.missionProtection && leonida::isStoryMissionActive();
    if (g_cfg.opsAndMissions && !playerDead && g_activeRivalIdx < 0 && (now - g_lastOpBossScanMs >= 1000)) {
        g_lastOpBossScanMs = now;
        bool onSameOpCooldown = false;
        if (g_lastOpBossDefeatedMs != 0 && (now - g_lastOpBossDefeatedMs < 45000ULL)) {
            float odx = myPos.x - g_lastOpBossPos.x;
            float ody = myPos.y - g_lastOpBossPos.y;
            if (odx * odx + ody * ody < 75.0f * 75.0f) {
                onSameOpCooldown = true;
            } else {
                g_lastOpBossDefeatedMs = 0;
            }
        }
        if (!onSameOpCooldown) {
            std::vector<Ped> opCandidates;
            if (nativeExists(0x8173B594DC070A03ull)) {
                struct { int count; int pad; Entity peds[24]; } opBuf{};
                opBuf.count = 24;
                PED::GET_PED_NEARBY_PEDS(me, reinterpret_cast<uint64_t>(&opBuf), -1);
                int foundN = (opBuf.count > 0 && opBuf.count <= 24) ? opBuf.count : 24;
                for (int i = 0; i < foundN; ++i) {
                    if (opBuf.peds[i].valid()) opCandidates.push_back(opBuf.peds[i]);
                }
            }
            {
                Ped closest{};
                if (findClosestPedAny(myPos, 65.0f, me, closest)) {
                    opCandidates.push_back(closest);
                }
            }
            Entity aimedOp = getPlayerAimedPed(me);
            if (aimedOp.valid()) opCandidates.push_back(aimedOp);

            Ped bestPed{};
            uint64_t bestMk = 0;
            int bestTerr = curTerr;
            std::string bestFac;
            int bestScore = -1;
            float bestDistSq = 75.0f * 75.0f;

            for (Ped cand : opCandidates) {
                if (!cand.valid() || !ENTITY::DOES_ENTITY_EXIST(cand) || cand == me || isPedDefeated(cand)) continue;
                if (findAllyByPed(cand) != nullptr) continue;
                uint64_t cmk = getEntityModel64(cand);
                if (cmk == 0) continue;

                int cterr = curTerr;
                std::string cfac;
                bool knownOpModel = false;
                if (!isIllegalOpCandidate(cand, me, cmk, curTerr, wanted, cterr, cfac, knownOpModel)) continue;

                Vector3 cPos = ENTITY::GET_ENTITY_COORDS(cand, TRUE);
                float dx = cPos.x - myPos.x, dy = cPos.y - myPos.y;
                float d2 = dx * dx + dy * dy;
                if (d2 > 75.0f * 75.0f) continue;

                int score = isIllegalOpLeaderModel(cmk) ? 3 : (knownOpModel ? 2 : 1);
                if (findRivalByBoundPed(cand) >= 0) score = 4;
                if (score > bestScore || (score == bestScore && d2 < bestDistSq)) {
                    bestScore = score;
                    bestDistSq = d2;
                    bestPed = cand;
                    bestMk = cmk;
                    bestTerr = cterr;
                    bestFac = cfac;
                }
            }

            if (bestPed.valid()) {
                int existingIdx = findRivalByBoundPed(bestPed);
                bool isReturning = false;
                if (existingIdx < 0) {
                    int matchIdx = findMatchingIllegalOpRivalIdx(bestMk, bestTerr, bestFac);
                    if (matchIdx >= 0 && matchIdx < static_cast<int>(g_rivals.size()) &&
                        g_rivals[matchIdx].status != STATUS_DEAD &&
                        (!g_rivals[matchIdx].boundPed.valid() || !ENTITY::DOES_ENTITY_EXIST(g_rivals[matchIdx].boundPed))) {
                        existingIdx = matchIdx;
                        isReturning = true;
                        g_rivals[existingIdx].encounters += 1;
                    }
                }
                if (existingIdx < 0) {
                    existingIdx = promoteOrCaptureWorldNpc(
                        bestPed, bestMk, CAT_ILLEGAL_OP, bestTerr, bestFac,
                        "operacao_ilegal", "Chefe de Operacao Ilegal em " + std::string(territoryName(bestTerr)),
                        false, CAUSE_NONE);
                }
                char dbg[160];
                std::snprintf(dbg, sizeof(dbg), "[NemesisMod] Chefe Op. Ilegal ativado: %s (model=0x%llX, storyFlow=%d)",
                              g_rivals[existingIdx].name.c_str(), static_cast<unsigned long long>(bestMk), storyMissionNow ? 1 : 0);
                logLine(dbg);
                (void)isReturning;
                engageActiveNemesisEncounter(existingIdx, bestPed, me, true, false);
                requestSave(false);
                return;
            }
        }
    }

    // 3. Scanner Multi-Inimigo (GET_PED_NEARBY_PEDS): nao perde alvos em tiroteios com varios NPCs!
    if (now - g_lastWorldScanMs >= 450) {
        g_lastWorldScanMs = now;

        // 3a. Atualiza peds ja observados em combate
        for (size_t i = 0; i < g_watchedCombatPeds.size(); ) {
            WatchedCombatPed w = g_watchedCombatPeds[i];
            if (!w.ped.valid() || !ENTITY::DOES_ENTITY_EXIST(w.ped)) {
                int idx = promoteOrCaptureWorldNpc(Ped{}, w.modelKey, w.category, w.territory, w.factionHint,
                                                   "fuga", "Sobreviveu ferido em " + std::string(territoryName(w.territory)),
                                                   false, CAUSE_GUNSHOT);
                const RivalProfile& nr = g_rivals[idx];
                pushToast("SOBREVIVENTE",
                          nr.name + " (" + nr.faction + ")",
                          tr("Escapou ferido e jurou voltar!", "Escaped wounded and swore to return!",
                             "Escapo herido y volvera!", "S'est enfui blesse et reviendra!", "Entkam verwundet und kehrt zurueck!"),
                          categoryAccentColor(nr.category), 3600, true);
                g_watchedCombatPeds.erase(g_watchedCombatPeds.begin() + static_cast<std::ptrdiff_t>(i));
                continue;
            }
            if (isPedDefeated(w.ped)) {
                bool ko = isPedKnockedOut(w.ped) && (ENTITY::IS_ENTITY_DEAD(w.ped) == FALSE);
                int cause = detectDefeatCause(w.ped, me, ko);
                g_lastCountedKoPed = w.ped;
                g_lastCountedKoMs  = now;
                recordFactionKillEscalation(w.category, w.territory, w.factionHint, w.modelKey);
                if (ko && w.modelKey != 0) {
                    const char* koKind = (cause == CAUSE_VEHICLE) ? "atropelado" : "nocaute";
                    int idx = promoteOrCaptureWorldNpc(w.ped, w.modelKey, w.category, w.territory, w.factionHint,
                                                       koKind, "Nocauteado na rua em " + std::string(territoryName(w.territory)),
                                                       false, cause);
                    const RivalProfile& nr = g_rivals[idx];
                    adjustHonor((w.category == CAT_POLICE || w.category == CAT_SHOP || w.category == CAT_STREET) ? -1 : +1, nullptr);
                    pushToast("NOCAUTE",
                              nr.name + " — " + tr("Rival Nocauteado", "Rival Knocked Out", "Rival Noqueado", "Rival Assomme", "Rivale Ausgeknockt"),
                              tr("Sobreviveu e vai lembrar dos seus punhos.", "Survived and will remember your fists.",
                                 "Sobrevivio y recordara tus punos.", "A survecu et s'en souviendra.", "Ueberlebte und merkt sich deine Faeuste."),
                              leonida::kColHonorGood, 3000, true);
                } else {
                    adjustHonor((w.category == CAT_POLICE || w.category == CAT_SHOP || w.category == CAT_STREET) ? -7 : -2, nullptr);
                }
                g_watchedCombatPeds.erase(g_watchedCombatPeds.begin() + static_cast<std::ptrdiff_t>(i));
                continue;
            }
            if (now - w.taggedAtMs > 90000) {
                g_watchedCombatPeds.erase(g_watchedCombatPeds.begin() + static_cast<std::ptrdiff_t>(i));
                continue;
            }
            ++i;
        }

        // 3b. Escaneia ate 24 NPCs proximos procurando quem sofreu dano do jogador
        if (nativeExists(0xEEBC537984918413ull)) {
            std::vector<Ped> candidates;
            if (nativeExists(0x8173B594DC070A03ull)) {
                struct { int count; int pad; Entity peds[24]; } nb{};
                nb.count = 24;
                PED::GET_PED_NEARBY_PEDS(me, reinterpret_cast<uint64_t>(&nb), -1);
                int n = (nb.count > 0 && nb.count <= 24) ? nb.count : 24;
                for (int i = 0; i < n; ++i) if (nb.peds[i].valid()) candidates.push_back(nb.peds[i]);
            } else if (nativeExists(0x58807E9B3CC54789ull)) {
                Ped nearest{};
                if (PED::GET_CLOSEST_PED(myPos, 30.0f, TRUE, TRUE, reinterpret_cast<uint64_t>(&nearest), FALSE, TRUE, -1, 0)) {
                    candidates.push_back(nearest);
                }
            }

            for (Ped cand : candidates) {
                if (!cand.valid() || !ENTITY::DOES_ENTITY_EXIST(cand) || cand == me) continue;
                if (cand == g_lastCountedKoPed && (now - g_lastCountedKoMs < 15000)) continue;
                if (isProtectedStoryPed(cand, curTerr, wanted) || findAllyByPed(cand) != nullptr) continue;

                bool alreadyWatched = false;
                for (const auto& w : g_watchedCombatPeds) if (w.ped == cand) { alreadyWatched = true; break; }
                if (alreadyWatched) continue;

                if (!ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(cand, me, TRUE, TRUE)) continue;

                uint64_t mk = getEntityModel64(cand);
                if (mk == 0) continue;
                int cat = CAT_STREET, rTerr = curTerr;
                std::string facHint;
                bool knownOp = false;
                if (isIllegalOpCandidate(cand, me, mk, curTerr, wanted, rTerr, facHint, knownOp)) {
                    cat = CAT_ILLEGAL_OP;
                } else {
                    classifyModel(mk, isMissionEntitySafe(cand), wanted, curTerr, cat, rTerr, facHint);
                }
                if ((protectedCtx || storyMissionNow) && cat != CAT_ILLEGAL_OP) continue;

                if (isPedDefeated(cand)) {
                    bool ko = isPedKnockedOut(cand) && (ENTITY::IS_ENTITY_DEAD(cand) == FALSE);
                    g_lastCountedKoPed = cand;
                    g_lastCountedKoMs  = now;
                    recordFactionKillEscalation(cat, rTerr, facHint, mk);
                    if (ko) {
                        int idx = promoteOrCaptureWorldNpc(cand, mk, cat, rTerr, facHint,
                                                           "nocaute", "Nocauteado em " + std::string(territoryName(rTerr)),
                                                           false, CAUSE_MELEE_KO);
                        pushToast("NOCAUTE",
                                  g_rivals[idx].name + " — " + tr("Rival Registrado", "Rival Logged", "Rival Registrado", "Rival Enregistre", "Rivale Registriert"),
                                  tr("Nocaute registrado no dossie.", "Knockout logged in dossier.", "Nocaut registrado.", "KO enregistre.", "KO im Dossier."),
                                  leonida::kColHonorGood, 2800, true);
                    } else {
                        adjustHonor((cat == CAT_POLICE || cat == CAT_SHOP || cat == CAT_STREET) ? -7 : -2, nullptr);
                    }
                    continue;
                }

                if (g_watchedCombatPeds.size() < 12) {
                    g_watchedCombatPeds.push_back(WatchedCombatPed{cand, mk, cat, rTerr, facHint, now});
                }

                // Se entrou em luta direta e nao ha Nemesis ativo, promove o combatente vivo!
                if (g_activeRivalIdx < 0 && nativeExists(0x158C3F087DC97878ull)) {
                    int curHp = ENTITY::GET_ENTITY_HEALTH(cand);
                    if (curHp > 0 && curHp <= 180) {
                        int idx = promoteOrCaptureWorldNpc(cand, mk, cat, rTerr, facHint,
                                                           "rancor", "Combate direto em " + std::string(territoryName(rTerr)),
                                                           false, CAUSE_NONE);
                        engageActiveNemesisEncounter(idx, cand, me, false);
                        break;
                    }
                }
            }
        }
    }

    // 4. Retorno Automatico 100% Organico (pausado em interiores, agua e missoes da historia!)
    bool inWater = nativeExists(0x53BB98DC221A3EDAull) && (ENTITY::IS_ENTITY_IN_WATER(me) != FALSE);
    bool inVeh   = isPlayerInAnyVehicleSafe(me);
    float speed  = nativeExists(0x5ACC207E04945AEFull) ? ENTITY::GET_ENTITY_SPEED(me) : 0.0f;
    ULONGLONG baseCooldownMs = static_cast<ULONGLONG>(g_cfg.ambushCooldownS) * 1000ULL;
    ULONGLONG vehPenaltyMs   = inVeh ? 45000ULL : 0ULL;
    float maxAmbushSpeed     = inVeh ? 14.0f : 16.0f;

    if (g_cfg.autoAmbushes && !playerDead && !inWater && !protectedCtx && speed < maxAmbushSpeed && countLiveRivals() > 0) {
        // Prioridade 1: Rival marcado manualmente como ALVO DE CACA no Dossie
        for (int i = 0; i < static_cast<int>(g_rivals.size()); ++i) {
            if (g_rivals[i].status == STATUS_HUNTED &&
                (now - g_lastGangAmbushMs >= 25000ULL)) {
                spawnRivalByCategory(g_rivals[i].category, true, i);
                if (g_activeRivalIdx >= 0) return;
            }
        }

        if (g_cfg.policeNemesis && wanted >= 2 && (g_lastPoliceAmbushMs == 0 || now - g_lastPoliceAmbushMs >= (90000ULL + g_nextAmbushJitterMs))) {
            spawnRivalByCategory(CAT_POLICE, true);
        } else if (g_cfg.opsAndMissions && wanted == 0 && (g_killsIllegalOp >= 1 || g_killsMission >= 2) &&
                   (g_lastOpAmbushMs == 0 || now - g_lastOpAmbushMs >= (baseCooldownMs + vehPenaltyMs + g_nextAmbushJitterMs))) {
            spawnRivalByCategory((g_killsIllegalOp >= g_killsMission) ? CAT_ILLEGAL_OP : CAT_MISSION, true);
        } else if (wanted == 0 && (now - g_lastGangAmbushMs >= (baseCooldownMs + vehPenaltyMs + g_nextAmbushJitterMs))) {
            int topGang = pickBestRivalIdx(CAT_GANG, curTerr);
            if (topGang >= 0 && (g_rivals[topGang].revenge >= 35 || g_killsGangs[curTerr] >= 2)) {
                spawnRivalByCategory(CAT_GANG, true);
            }
        } else if (g_cfg.shopsAndStreet && wanted == 0 && (g_killsShop >= 2 || g_killsStreet >= 3) &&
                   (g_lastCivilAmbushMs == 0 || now - g_lastCivilAmbushMs >= (baseCooldownMs + 45000ULL + vehPenaltyMs + g_nextAmbushJitterMs))) {
            spawnRivalByCategory((g_killsShop >= 2) ? CAT_SHOP : CAT_STREET, true);
        }
    }
}

// ---- Desenho do HUD & Dossie Interativo Estilo GTA VI (Vidro Fosco) --------

static void drawNameCardOnTarget(Ped me, int curTerr) {
    if (!g_cfg.nameCard || g_menuOpen) return;
    Entity aimed = getPlayerAimedPed(me);
    int wanted = PLAYER::GET_PLAYER_WANTED_LEVEL(me);
    if (!aimed.valid() || isPedDefeated(aimed) || isProtectedStoryPed(aimed, curTerr, wanted)) return;

    int hp = nativeExists(0x158C3F087DC97878ull) ? ENTITY::GET_ENTITY_HEALTH(aimed) : 100;

    // 1. Rival especifico vinculado (sem falso positivo em todo policial do mesmo modelo!)
    int rIdx = findRivalByBoundPed(aimed);
    const RivalProfile* known = (rIdx >= 0 && rIdx < static_cast<int>(g_rivals.size())) ? &g_rivals[rIdx] : nullptr;

    // 2. Aliado Policial ou Lojista
    const AllyNpc* ally = findAllyByPed(aimed);

    // 3. NPC Provocado
    const ProvokedNpcState* prov = findProvokedState(aimed);

    if (!known && !ally && (!prov || (prov->anger <= 0 && !prov->calmed))) return;

    const float cx = 0.34f;
    const float cy = 0.022f;
    const float cw = 0.32f;
    const float ch = 0.064f;

    if (known) {
        uint32_t accent = categoryAccentColor(known->category);
        std::string title = known->name + " • " + dynamicTitleForRival(g_cfg.language, *known);
        char sub[200];
        std::snprintf(sub, sizeof(sub), "%s | HP:%d | %s:%d%% | $%d%s",
                      known->faction.c_str(), hp,
                      tr("Rancor", "Grudge", "Rencor", "Rancune", "Groll"),
                      known->revenge, known->bountyDollars(),
                      (aimed == g_activePed && g_activeFleeing) ? tr(" [FUGINDO]", " [FLEEING]", " [HUYENDO]", " [FUIT]", " [FLIEHT]") : "");
        drawRect(cx, cy, cw, ch, leonida::kColGlassBg);
        drawRect(cx, cy + 0.004f, 0.0032f, ch - 0.008f, accent);
        leonida::drawClippedText(title, cx + 0.010f, cy + 0.007f, 0.0158f, cw - 0.016f, categoryTitleColor(known->category), 0, 2);
        leonida::drawClippedText(sub,   cx + 0.010f, cy + 0.034f, 0.0124f, cw - 0.016f, leonida::kColTextSecondary, 0, 0);
        return;
    }

    if (ally) {
        std::string title = (ally->category == CAT_POLICE)
            ? tr("Policial Aliado (VCPD)", "Allied Officer (VCPD)", "Policia Aliado (VCPD)", "Policier Allie (VCPD)", "Verbuendeter Polizist")
            : tr("Lojista Aliado", "Allied Shopkeeper", "Comerciante Aliado", "Commercant Allie", "Verbuendeter Haendler");
        char sub[160];
        std::snprintf(sub, sizeof(sub), "HP:%d | %s: %d%% %s",
                      hp,
                      tr("Amizade", "Friendship", "Amistad", "Amitie", "Freundschaft"),
                      ally->friendship,
                      ally->friendship >= 60 ? tr("(Te defende)", "(Defends you)", "(Te defiende)", "(Vous defend)", "(Verteidigt dich)") : "");
        drawRect(cx, cy, cw, ch, leonida::kColGlassBg);
        drawRect(cx, cy + 0.004f, 0.0032f, ch - 0.008f, leonida::kColNemesisAlly);
        leonida::drawClippedText(title, cx + 0.010f, cy + 0.007f, 0.0154f, cw - 0.016f, leonida::kColNemesisAlly, 0, 2);
        leonida::drawClippedText(sub,   cx + 0.010f, cy + 0.034f, 0.0124f, cw - 0.016f, leonida::kColTextSecondary, 0, 0);
        return;
    }

    int cat = CAT_STREET, rTerr = curTerr;
    std::string facName;
    classifyModel(getEntityModel64(aimed), false, PLAYER::GET_PLAYER_WANTED_LEVEL(me), curTerr, cat, rTerr, facName);
    std::string title = facName + " [" + categoryLabelLang(g_cfg.language, cat) + "]";
    char sub[180];
    std::snprintf(sub, sizeof(sub), "HP:%d | %s (%d%%) | [%s / LT+A] %s",
                  hp, angerStageLabelLang(g_cfg.language, prov->anger, prov->calmed), prov->anger,
                  vkKeyLabel(g_cfg.defuseKeyVk),
                  tr("Acalmar", "Defuse", "Calmar", "Apaiser", "Beruhigen"));
    drawRect(cx, cy, cw, ch, leonida::kColGlassBg);
    drawRect(cx, cy + 0.004f, 0.0032f, ch - 0.008f, leonida::kColHonorBad);
    leonida::drawClippedText(title, cx + 0.010f, cy + 0.007f, 0.0152f, cw - 0.016f, leonida::kColHonorBad, 0, 0);
    leonida::drawClippedText(sub,   cx + 0.010f, cy + 0.034f, 0.0122f, cw - 0.016f, leonida::kColTextSecondary, 0, 0);
}

static void drawGlassMenuHeader(float x, float y, float w, const std::string& title, const std::string& subtitle, uint32_t accent) {
    drawRect(x, y, w, 0.068f, leonida::kColGlassHeader);
    drawRect(x, y, w, 0.0028f, accent);
    leonida::drawClippedText(title,    x + 0.012f, y + 0.009f, 0.0185f, w - 0.024f, leonida::kColTextPrimary, 0, 2);
    leonida::drawClippedText(subtitle, x + 0.012f, y + 0.040f, 0.0122f, w - 0.024f, leonida::kColTextSecondary, 0, 0);
}

static void drawHudAndMenu() {
    ULONGLONG now = GetTickCount64();
    g_popups.draw();
    g_vendettaBanner.draw();

    Ped me = PLAYER::PLAYER_PED_ID();
    int curTerr = detectTerritoryFromCoords(ENTITY::GET_ENTITY_COORDS(me, TRUE));

    drawWorld3dIndicators(g_cfg, now, g_pendingPoliceCalls, g_provokedNpcs, g_koChoice, g_rivals, g_activeBark);
    drawNameCardOnTarget(me, curTerr);

    // Mini-HUD temporario de Honra quando ela muda (5.5s, canto superior direito discreto se sem rival ativo)
    if (!g_menuOpen && g_activeRivalIdx < 0 && now < g_honorHudUntilMs) {
        drawRect(0.76f, 0.022f, 0.215f, 0.040f, leonida::kColGlassBg);
        drawHonorMeterBar(0.770f, 0.030f, 0.195f, g_honor, g_cfg.language);
    }

    // Card do Rival Ativo no canto superior direito + Placa 3D flutuante sobre a cabeca do chefe
    if (g_activeRivalIdx >= 0 && g_activeRivalIdx < static_cast<int>(g_rivals.size())) {
        const RivalProfile& r = g_rivals[g_activeRivalIdx];
        uint32_t accent = categoryAccentColor(r.category);
        drawRect(0.63f, 0.024f, 0.345f, 0.070f, leonida::kColGlassBg);
        drawRect(0.63f, 0.028f, 0.0034f, 0.062f, accent);

        std::string line1 = std::string(categoryLabelLang(g_cfg.language, r.category)) + ": " +
                            r.name + " • " + dynamicTitleForRival(g_cfg.language, r) +
                            (g_activeFleeing ? tr(" [FUGINDO!]", " [FLEEING!]", " [HUYENDO!]", " [FUIT!]", " [FLIEHT!]") : "");
        char line2[180];
        std::snprintf(line2, sizeof(line2), "%s | %s | $%d | %s:%d%%",
                      r.faction.c_str(),
                      tacticSummaryForRival(g_cfg.language, r),
                      r.bountyDollars(),
                      tr("Rancor", "Grudge", "Rencor", "Rancune", "Groll"),
                      r.revenge);
        leonida::drawClippedText(line1, 0.641f, 0.031f, 0.0160f, 0.326f, categoryTitleColor(r.category), 0, 2);
        leonida::drawClippedText(line2, 0.641f, 0.059f, 0.0124f, 0.326f, leonida::kColTextSecondary, 0, 0);

        if (g_cfg.worldPrompts3d && !g_menuOpen && g_activePed.valid() && ENTITY::DOES_ENTITY_EXIST(g_activePed) && !isPedDefeated(g_activePed)) {
            Vector3 bossPos = ENTITY::GET_ENTITY_COORDS(g_activePed, TRUE);
            Vector3 myPos3d = ENTITY::GET_ENTITY_COORDS(me, TRUE);
            float ddx = bossPos.x - myPos3d.x, ddy = bossPos.y - myPos3d.y;
            float distM = std::sqrt(ddx * ddx + ddy * ddy);
            if (distM <= 80.0f) {
                Vector3 headPos{bossPos.x, bossPos.y, bossPos.z + 1.18f};
                float sx = 0.0f, sy = 0.0f;
                if (leonida::worldToScreen(headPos, sx, sy)) {
                    int curHp = nativeExists(0x158C3F087DC97878ull) ? ENTITY::GET_ENTITY_HEALTH(g_activePed) : g_activeMaxHp;
                    int effHp = (curHp > 100) ? (curHp - 100) : curHp;
                    int effMax = (g_activeMaxHp > 100) ? (g_activeMaxHp - 100) : g_activeMaxHp;
                    if (effMax < 1) effMax = 1;
                    float hpFrac = static_cast<float>(effHp) / static_cast<float>(effMax);
                    if (hpFrac < 0.0f) hpFrac = 0.0f;
                    if (hpFrac > 1.0f) hpFrac = 1.0f;

                    const float bw = 0.145f;
                    const float bh = 0.044f;
                    float bx = sx - bw * 0.5f;
                    float by = sy - bh;
                    if (bx < 0.01f) bx = 0.01f;
                    if (bx + bw > 0.99f) bx = 0.99f - bw;
                    if (by < 0.09f) by = 0.09f;
                    if (by + bh > 0.92f) by = 0.92f - bh;

                    drawRect(bx, by, bw, bh, 0x090C12D8u);
                    drawRect(bx, by, bw, 0.0024f, accent);
                    std::string tag = r.name + " • " + rankLabelLang(g_cfg.language, r.category, r.rank);
                    leonida::drawClippedText(tag, bx + 0.006f, by + 0.005f, 0.0124f, bw - 0.012f, categoryTitleColor(r.category), 0, 2);
                    char meta[64];
                    std::snprintf(meta, sizeof(meta), "$%d | %.0fm", r.bountyDollars(), distM);
                    leonida::drawClippedText(meta, bx + 0.006f, by + 0.022f, 0.0102f, bw - 0.012f, leonida::kColTextSecondary, 0, 0);
                    drawRect(bx + 0.006f, by + bh - 0.007f, bw - 0.012f, 0.0042f, 0x262B38FFu);
                    drawRect(bx + 0.006f, by + bh - 0.007f, (bw - 0.012f) * hpFrac, 0.0042f, accent);
                }
            }
        }
    }

    if (!g_menuOpen) return;

    // Bloqueia teclas e D-Pad/A/B do controle enquanto o Dossie esta aberto
    vhBlockGameKey(VK_UP);
    vhBlockGameKey(VK_DOWN);
    vhBlockGameKey(VK_LEFT);
    vhBlockGameKey(VK_RIGHT);
    vhBlockGameKey(VK_RETURN);
    vhBlockGameKey(VK_BACK);
    vhBlockGameKey(VK_ESCAPE);
    blockGameInput(VH_BLOCK_PAD_NAV);

    const float x = 0.035f;
    const float y = 0.075f;
    const float w = 0.415f;
    const float headerH = 0.068f;
    const int lang = g_cfg.language;

    // ---- VIEW 1: DOSSIE DE RIVAIS (SELECIONAVEL) ---------------------------
    if (g_menuView == VIEW_ROSTER) {
        const int totalRivals = static_cast<int>(g_rivals.size());
        if (g_rosterSel >= totalRivals) g_rosterSel = std::max(0, totalRivals - 1);

        const int maxVisible = 9;
        int startIdx = 0;
        if (totalRivals > maxVisible) {
            startIdx = clampInt(g_rosterSel - maxVisible / 2, 0, totalRivals - maxVisible);
        }
        int visibleCount = std::min(maxVisible, totalRivals - startIdx);
        const float rowH = 0.034f;
        const float bodyH = (totalRivals == 0) ? 0.075f : (visibleCount * rowH + 0.014f);
        const float totalH = headerH + bodyH + 0.036f;

        drawRect(x, y, w, totalH, leonida::kColGlassBg);
        char sub[140];
        std::snprintf(sub, sizeof(sub), "%s: %d/%d | %s",
                      tr("Rivais Ativos", "Active Rivals", "Rivales Activos", "Rivaux Actifs", "Aktive Rivalen"),
                      countLiveRivals(), g_cfg.maxActiveNemeses,
                      tr("Enter / A: Abrir Ficha Completa", "Enter / A: Open Full Dossier",
                         "Enter / A: Abrir Ficha", "Enter / A: Ouvrir Fiche", "Enter / A: Akte Oeffnen"));
        drawGlassMenuHeader(x, y, w,
                            tr("DOSSIE DE RIVAIS — LEONIDA", "RIVALS DOSSIER — LEONIDA",
                               "DOSSIER DE RIVALES", "DOSSIER DES RIVAUX", "RIVALEN-DOSSIER"),
                            sub, leonida::kColNemesisHostile);

        if (totalRivals == 0) {
            leonida::drawClippedText(
                tr("Nenhum Nemesis registrado ainda. Conflitos reais nas ruas criarao seus rivais!",
                   "No Nemesis recorded yet. Real street conflicts will forge your rivals!",
                   "Ningun Nemesis registrado aun. Los conflictos reales crearan rivales!",
                   "Aucun Nemesis enregistre. Vos conflits creeront des rivaux!",
                   "Noch kein Nemesis. Echte Konflikte erschaffen deine Rivalen!"),
                x + 0.014f, y + headerH + 0.024f, 0.0132f, w - 0.028f, leonida::kColTextSecondary, 0, 0);
        } else {
            for (int vi = 0; vi < visibleCount; ++vi) {
                int idx = startIdx + vi;
                const auto& r = g_rivals[idx];
                float ry = y + headerH + 0.006f + vi * rowH;
                if (idx == g_rosterSel) {
                    drawRect(x + 0.006f, ry, w - 0.012f, rowH - 0.003f, leonida::kColGlassRowSel);
                    drawRect(x + 0.006f, ry, 0.0028f, rowH - 0.003f, categoryAccentColor(r.category));
                }
                const char* badge = (r.status == STATUS_DEAD)   ? "[X] "
                                  : (r.status == STATUS_HUNTED) ? "[ALVO] "
                                  : (idx == g_activeRivalIdx)   ? "[ATIVO] " : "";
                char row[200];
                std::snprintf(row, sizeof(row), "%s[%s] %s • %s (Nv.%d | R:%d%% | $%d)",
                              badge, categoryLabelLang(lang, r.category), r.name.c_str(),
                              dynamicTitleForRival(lang, r), r.rank, r.revenge, r.bountyDollars());
                uint32_t col = (r.status == STATUS_DEAD) ? leonida::kColTextMuted : categoryTitleColor(r.category);
                leonida::drawClippedText(row, x + 0.014f, ry + 0.006f, 0.0134f, w - 0.028f, col, 0, 0);
            }
        }
        leonida::drawClippedText(
            tr("Setas / D-Pad: Navegar  |  Enter / A: Inspecionar  |  Backspace / B: Voltar",
               "Arrows / D-Pad: Navigate  |  Enter / A: Inspect  |  Backspace / B: Back",
               "Flechas / D-Pad: Navegar  |  Enter / A: Ver  |  Backspace / B: Volver",
               "Fleches / D-Pad: Naviguer  |  Enter / A: Voir  |  Backspace / B: Retour",
               "Pfeile / D-Pad: Wahl  |  Enter / A: Akte  |  Backspace / B: Zurueck"),
            x + 0.012f, y + totalH - 0.026f, 0.0118f, w - 0.024f, leonida::kColTextMuted, 0, 0);
        return;
    }

    // ---- VIEW 2: FICHA COMPLETA DO RIVAL + HISTORICO RUST ------------------
    if (g_menuView == VIEW_RIVAL_DETAIL) {
        if (g_rosterSel < 0 || g_rosterSel >= static_cast<int>(g_rivals.size())) {
            g_menuView = VIEW_ROSTER;
            return;
        }
        const RivalProfile& r = g_rivals[g_rosterSel];
        if (g_cachedHistoryNpcId != r.id) {
            g_cachedHistoryNpcId = r.id;
            g_cachedRivalHistory = g_core.fetchRivalHistory(r.id, 4);
        }

        const float detailW = w + 0.035f;
        const int histLines = std::max(1, static_cast<int>(g_cachedRivalHistory.size()));
        const float totalH  = headerH + 0.165f + histLines * 0.022f + 3 * 0.033f + 0.040f;
        uint32_t accent     = categoryAccentColor(r.category);

        drawRect(x, y, detailW, totalH, leonida::kColGlassBg);
        std::string hTitle = r.name + " • " + dynamicTitleForRival(lang, r);
        std::string hSub   = r.faction + " (" + territoryName(r.territory) + ") | " +
                             rankLabelLang(lang, r.category, r.rank) + " | " +
                             temperamentLabelLang(lang, r.temperament);
        drawGlassMenuHeader(x, y, detailW, hTitle, hSub, accent);

        float cy = y + headerH + 0.010f;
        char stats1[180];
        std::snprintf(stats1, sizeof(stats1), "Nv.%d/4  |  %s: %d%%  |  %s: %d  |  %s: %d  |  %s: %d  |  Bounty: $%d",
                      r.rank,
                      tr("Rancor", "Grudge", "Rencor", "Rancune", "Groll"), r.revenge,
                      tr("Encontros", "Clashes", "Encuentros", "Rencontres", "Kämpfe"), r.encounters,
                      tr("Cicatrizes", "Scars", "Cicatrices", "Cicatrices", "Narben"), r.scars,
                      tr("Vitorias", "Kills on You", "Victorias", "Victoires", "Siege"), r.killsOnPlayer,
                      r.bountyDollars());
        leonida::drawClippedText(stats1, x + 0.012f, cy, 0.0128f, detailW - 0.024f, leonida::kColUsedCars, 0, 0);
        cy += 0.026f;

        std::string tacLine = std::string(tr("Tatica Adaptada: ", "Adapted Tactic: ", "Tactica Adaptada: ", "Tactique Adaptee: ", "Angepasste Taktik: ")) +
                              tacticSummaryForRival(lang, r);
        leonida::drawClippedText(tacLine, x + 0.012f, cy, 0.0128f, detailW - 0.024f, categoryTitleColor(r.category), 0, 0);
        cy += 0.024f;

        leonida::drawClippedText(memoryLineForRival(lang, r), x + 0.012f, cy, 0.0122f, detailW - 0.024f, leonida::kColTextSecondary, 0, 0);
        cy += 0.028f;

        // Historico cronologico real vindo do nemesis_core.dll (Rust)
        leonida::drawClippedText(
            tr("Historico no Motor Nemesis (Rust):", "Nemesis Core History (Rust):",
               "Historial del Motor (Rust):", "Historique Moteur (Rust):", "Nemesis-Kern Verlauf (Rust):"),
            x + 0.012f, cy, 0.0122f, detailW - 0.024f, leonida::kColNemesisAlly, 0, 0);
        cy += 0.022f;

        if (g_cachedRivalHistory.empty()) {
            leonida::drawClippedText(
                tr("• Sem entradas detalhadas registradas ainda.", "• No detailed entries logged yet.",
                   "• Sin entradas aun.", "• Aucun historique.", "• Noch keine Eintraege."),
                x + 0.016f, cy, 0.0116f, detailW - 0.030f, leonida::kColTextMuted, 0, 0);
            cy += 0.022f;
        } else {
            for (const auto& hl : g_cachedRivalHistory) {
                leonida::drawClippedText("• " + hl, x + 0.016f, cy, 0.0116f, detailW - 0.030f, leonida::kColTextSecondary, 0, 0);
                cy += 0.022f;
            }
        }
        cy += 0.010f;

        std::string actions[3];
        actions[0] = (r.status == STATUS_HUNTED)
            ? tr("Desmarcar Alvo de Caca Prioritaria", "Unmark Priority Hunt Target", "Desmarcar Objetivo de Caza", "Retirer Cible de Chasse", "Jagdziel aufheben")
            : tr("Marcar como Alvo de Caca na Zona", "Mark as Priority Hunt Target", "Marcar como Objetivo de Caza", "Marquer comme Cible de Chasse", "Als Jagdziel markieren");
        actions[1] = tr("Negociar Tregua Individual (-35% Rancor)", "Negotiate Personal Truce (-35% Grudge)",
                        "Negociar Tregua Individual (-35% Rencor)", "Negocier Treve (-35% Rancune)", "Persoenliche Waffenruhe (-35%)");
        actions[2] = tr("Arquivar / Remover Rival do Dossie", "Archive / Remove Rival from Dossier",
                        "Archivar / Eliminar Rival", "Archiver / Retirer du Dossier", "Rivalen aus Dossier entfernen");

        for (int a = 0; a < 3; ++a) {
            if (a == g_detailActionSel) {
                drawRect(x + 0.008f, cy, detailW - 0.016f, 0.030f, leonida::kColGlassRowSel);
                drawRect(x + 0.008f, cy, 0.0028f, 0.030f, accent);
            }
            leonida::drawClippedText(actions[a], x + 0.016f, cy + 0.005f, 0.0134f, detailW - 0.032f, leonida::kColTextPrimary, 0, 0);
            cy += 0.033f;
        }

        leonida::drawClippedText(
            tr("Enter / A: Executar Acao  |  Backspace / B: Voltar a Lista",
               "Enter / A: Execute Action  |  Backspace / B: Back to Roster",
               "Enter / A: Ejecutar  |  Backspace / B: Volver",
               "Enter / A: Executer  |  Backspace / B: Retour",
               "Enter / A: Ausfuehren  |  Backspace / B: Zurueck"),
            x + 0.012f, y + totalH - 0.026f, 0.0118f, detailW - 0.024f, leonida::kColTextMuted, 0, 0);
        return;
    }

    // ---- VIEW 3: REPUTACAO, CALOR DAS ZONAS & ALIADOS ----------------------
    if (g_menuView == VIEW_REPUTATION) {
        const float totalH = headerH + 0.305f;
        drawRect(x, y, w, totalH, leonida::kColGlassBg);
        drawGlassMenuHeader(x, y, w,
                            tr("REPUTACAO, ZONAS & ALIADOS", "REPUTATION, ZONES & ALLIES",
                               "REPUTACION, ZONAS Y ALIADOS", "REPUTATION, ZONES & ALLIES", "RUF, ZONEN & VERBUENDETE"),
                            tr("Impacto das suas escolhas pelas ruas de Leonida", "Impact of your street choices across Leonida",
                               "Impacto de tus decisiones en Leonida", "Impact de vos choix a Leonida", "Einfluss deiner Taten in Leonida"),
                            g_honor >= 0 ? leonida::kColHonorGood : leonida::kColHonorBad);

        float cy = y + headerH + 0.014f;
        drawHonorMeterBar(x + 0.014f, cy, w - 0.028f, g_honor, lang);
        cy += 0.036f;

        bool legendNow = g_cfg.livingLegend && (g_killsGangs[curTerr] >= 4 || g_killsPolice >= 4 || g_honor <= -40);
        std::string legTxt = std::string(tr("Status Lenda Viva: ", "Living Legend Effect: ", "Efecto Leyenda Viva: ", "Effet Legende Vivante: ", "Lebende-Legende-Effekt: ")) +
                             (legendNow ? tr("ATIVO (NPCs temem sua infamia)", "ACTIVE (NPCs fear your infamy)", "ACTIVO", "ACTIF", "AKTIV")
                                        : tr("Inativo (exige alta infamia)", "Inactive (requires high infamy)", "Inactivo", "Inactif", "Inaktiv"));
        leonida::drawClippedText(legTxt, x + 0.014f, cy, 0.0126f, w - 0.028f,
                                 legendNow ? leonida::kColHonorBad : leonida::kColTextSecondary, 0, 0);
        cy += 0.028f;

        int activeAllies = 0;
        for (const auto& a : g_allies) if (a.friendship >= 60) ++activeAllies;
        char allyLine[160];
        std::snprintf(allyLine, sizeof(allyLine), "%s: %d  |  %s: %d",
                      tr("Aliados Ativos (Policia/Lojas)", "Active Allies (Police/Shops)", "Aliados Activos", "Allies Actifs", "Aktive Verbuendete"),
                      activeAllies,
                      tr("Lojas Bloqueadas", "Locked Shops", "Tiendas Bloqueadas", "Boutiques Bloquees", "Gesperrte Laeden"),
                      static_cast<int>(g_bannedShopModels.size()));
        leonida::drawClippedText(allyLine, x + 0.014f, cy, 0.0128f, w - 0.028f, leonida::kColNemesisAlly, 0, 0);
        cy += 0.028f;

        // Calor territorial das 5 gangues + VCPD + Submundo
        for (int t = 0; t < 5; ++t) {
            char zl[150];
            std::snprintf(zl, sizeof(zl), "• %s (%s): %d %s",
                          territoryName(t), territoryGangName(t), g_killsGangs[t],
                          tr("baixas", "kills", "bajas", "pertes", "Kills"));
            leonida::drawClippedText(zl, x + 0.016f, cy, 0.0120f, w - 0.032f,
                                     (t == curTerr) ? leonida::kColTextPrimary : leonida::kColTextSecondary, 0, 0);
            cy += 0.022f;
        }
        char polLine[160];
        std::snprintf(polLine, sizeof(polLine), "• VCPD: %d  |  Op. Ilegais: %d  |  Lojas/Rua: %d/%d",
                      g_killsPolice, g_killsIllegalOp, g_killsShop, g_killsStreet);
        leonida::drawClippedText(polLine, x + 0.016f, cy, 0.0120f, w - 0.032f, leonida::kColPolice, 0, 0);
        cy += 0.030f;

        drawRect(x + 0.008f, cy, w - 0.016f, 0.031f, leonida::kColGlassRowSel);
        drawRect(x + 0.008f, cy, 0.0028f, 0.031f, leonida::kColHonorGood);
        leonida::drawClippedText(
            tr("[Enter / A] Fazer Tregua Geral & Desbloquear Lojas",
               "[Enter / A] Declare General Truce & Unlock Shops",
               "[Enter / A] Tregua General y Desbloquear Tiendas",
               "[Enter / A] Treve Generale & Debloquer Boutiques",
               "[Enter / A] Allgemeine Waffenruhe & Laeden oeffnen"),
            x + 0.016f, cy + 0.006f, 0.0132f, w - 0.032f, leonida::kColHonorGood, 0, 0);

        leonida::drawClippedText(
            tr("Backspace / B: Voltar ao Menu Principal", "Backspace / B: Back to Main Menu",
               "Backspace / B: Volver", "Backspace / B: Retour", "Backspace / B: Zurueck"),
            x + 0.012f, y + totalH - 0.026f, 0.0118f, w - 0.024f, leonida::kColTextMuted, 0, 0);
        return;
    }

    // ---- VIEW 4: FEED DE LEONIDA (COM SCROLL) ------------------------------
    if (g_menuView == VIEW_FEED) {
        const int totalNews = static_cast<int>(g_newsFeed.size());
        const int maxRows = 10;
        g_feedScroll = clampInt(g_feedScroll, 0, std::max(0, totalNews - maxRows));
        int showCount = std::min(maxRows, totalNews - g_feedScroll);
        const float rowH = 0.029f;
        const float totalH = headerH + std::max(1, showCount) * rowH + 0.048f;

        drawRect(x, y, w + 0.04f, totalH, leonida::kColGlassBg);
        drawGlassMenuHeader(x, y, w + 0.04f,
                            tr("FEED DE LEONIDA — HISTORICO VIVO", "LEONIDA FEED — LIVE CHRONICLE",
                               "FEED DE LEONIDA", "FIL DE LEONIDA", "LEONIDA-CHRONIK"),
                            tr("Promocoes, fugas, nocautes, poupados e sucessoes",
                               "Promotions, escapes, knockouts, mercies & successions",
                               "Ascensos, huidas, nocauts y sucesiones",
                               "Promotions, fuites, KO et successions",
                               "Aufstiege, Fluchten, KOs & Nachfolgen"),
                            leonida::kColPolice);

        for (int i = 0; i < showCount; ++i) {
            float ry = y + headerH + 0.008f + i * rowH;
            leonida::drawClippedText(g_newsFeed[g_feedScroll + i], x + 0.012f, ry, 0.0128f, w + 0.016f, leonida::kColTextSecondary, 0, 0);
        }
        leonida::drawClippedText(
            tr("Setas / D-Pad: Rolar  |  Backspace / B: Voltar", "Arrows / D-Pad: Scroll  |  Backspace / B: Back",
               "Flechas / D-Pad: Desplazar  |  Backspace / B: Volver", "Fleches: Defiler  |  Backspace: Retour", "Pfeile: Scrollen  |  Backspace: Zurueck"),
            x + 0.012f, y + totalH - 0.026f, 0.0118f, w, leonida::kColTextMuted, 0, 0);
        return;
    }

    // ---- VIEW 5: CONFIGURACOES, IDIOMA & INI -------------------------------
    if (g_menuView == VIEW_SETTINGS) {
        static constexpr int kCfgCount = 11;
        const char* onTxt  = tr("ON", "ON", "ON", "ON", "AN");
        const char* offTxt = tr("OFF", "OFF", "OFF", "OFF", "AUS");
        std::string cfgItems[kCfgCount] = {
            std::string(tr("Idioma / Language: ", "Language: ", "Idioma: ", "Langue: ", "Sprache: ")) + languageName(lang),
            std::string(tr("Preset Rapido: ", "Quick Preset: ", "Preset Rapido: ", "Preset Rapide: ", "Schnell-Preset: ")) +
                (g_cfg.presetFull ? tr("COMPLETO", "FULL", "COMPLETO", "COMPLET", "VOLL") : tr("LEVE", "LIGHT", "LIGERO", "LEGER", "LEICHT")),
            std::string(tr("Cartao ao Mirar (Name Card): ", "Name Card on Aim: ", "Tarjeta al Apuntar: ", "Carte de Visee: ", "Ziel-Infokarte: ")) + (g_cfg.nameCard ? onTxt : offTxt),
            std::string(tr("Tags 3D no Mundo (Ligacao/Falas/KO): ", "3D World Tags (911/Taunts/KO): ", "Indicadores 3D: ", "Tags 3D Monde: ", "3D-Weltanzeigen: ")) + (g_cfg.worldPrompts3d ? onTxt : offTxt),
            std::string(tr("Provocacao (T / LT+X): ", "Provocation (T / LT+X): ", "Provocacion (T / LT+X): ", "Provocation (T / LT+X): ", "Provokation (T / LT+X): ")) + (g_cfg.provokeEnabled ? onTxt : offTxt),
            std::string(tr("Retornos Organicos Automaticos: ", "Organic Auto-Returns: ", "Retornos Organicos: ", "Retours Organiques: ", "Organische Rueckkehr: ")) + (g_cfg.autoAmbushes ? onTxt : offTxt),
            std::string(tr("Policia Nemesis (2+ Estrelas): ", "Police Nemesis (2+ Stars): ", "Policia Nemesis (2+★): ", "Police Nemesis (2+★): ", "Polizei-Nemesis (2+★): ")) + (g_cfg.policeNemesis ? onTxt : offTxt),
            std::string(tr("Submundo / Operacoes Ilegais: ", "Illegal Operations: ", "Operaciones Ilegales: ", "Operations Illegales: ", "Illegale Operationen: ")) + (g_cfg.opsAndMissions ? onTxt : offTxt),
            std::string(tr("Lojas & Civis de Rua: ", "Shops & Street Civilians: ", "Tiendas y Civiles: ", "Magasins & Civils: ", "Laeden & Zivilisten: ")) + (g_cfg.shopsAndStreet ? onTxt : offTxt),
            std::string(tr("Moral / Fuga em Combate: ", "Combat Morale / Flee: ", "Moral en Combate: ", "Moral en Combat: ", "Kampfmoral / Flucht: ")) + (g_cfg.combatMorale ? onTxt : offTxt),
            tr("Recarregar nemesis_config.ini Agora", "Reload nemesis_config.ini Now", "Recargar nemesis_config.ini", "Recharger nemesis_config.ini", "nemesis_config.ini neu laden")
        };

        const float rowH = 0.032f;
        const float totalH = headerH + kCfgCount * rowH + 0.044f;
        drawRect(x, y, w, totalH, leonida::kColGlassBg);
        char sub[140];
        std::snprintf(sub, sizeof(sub), "Menu: %s (LB+Down) | Provocar: %s +%d%% | Acalmar: %s -%d%%",
                      vkKeyLabel(g_cfg.menuKeyVk), vkKeyLabel(g_cfg.provokeKeyVk), g_cfg.provokeStep,
                      vkKeyLabel(g_cfg.defuseKeyVk), g_cfg.defuseStep);
        drawGlassMenuHeader(x, y, w,
                            tr("CONFIGURACOES & IDIOMA (v1.1)", "SETTINGS & LANGUAGE (v1.1)",
                               "AJUSTES E IDIOMA (v1.1)", "PARAMETRES & LANGUE (v1.1)", "EINSTELLUNGEN & SPRACHE (v1.1)"),
                            sub, leonida::kColHonorGood);

        for (int i = 0; i < kCfgCount; ++i) {
            float ry = y + headerH + 0.006f + i * rowH;
            if (i == g_settingsSel) {
                drawRect(x + 0.006f, ry, w - 0.012f, rowH - 0.003f, leonida::kColGlassRowSel);
                drawRect(x + 0.006f, ry, 0.0028f, rowH - 0.003f, leonida::kColHonorGood);
            }
            leonida::drawClippedText(cfgItems[i], x + 0.014f, ry + 0.005f, 0.0136f, w - 0.028f, leonida::kColTextPrimary, 0, 0);
        }
        leonida::drawClippedText(
            tr("Enter / A: Alternar  |  Backspace / B: Voltar", "Enter / A: Toggle  |  Backspace / B: Back",
               "Enter / A: Cambiar  |  Backspace / B: Volver", "Enter / A: Basculer  |  Backspace / B: Retour", "Enter / A: Umschalten  |  Backspace / B: Zurueck"),
            x + 0.012f, y + totalH - 0.026f, 0.0118f, w - 0.024f, leonida::kColTextMuted, 0, 0);
        return;
    }

    // ---- VIEW 6: SIMULADOR & FERRAMENTAS (SANDBOX / DEBUG) -----------------
    if (g_menuView == VIEW_SANDBOX) {
        static constexpr int kSbCount = 9;
        std::string sbItems[kSbCount] = {
            tr("Promover NPC Real Mais Proximo a Nemesis", "Promote Nearest Loaded NPC to Nemesis",
               "Promover NPC Cercano a Nemesis", "Promouvoir PNJ Proche en Nemesis", "Naechsten NPC zu Nemesis machen"),
            std::string(tr("Testar Emboscada de Gangue (", "Test Gang Ambush (", "Probar Emboscada (", "Tester Embuscade (", "Gang-Hinterhalt (")) + territoryGangName(curTerr) + ")",
            tr("Testar Emboscada do Submundo / Op. Ilegal", "Test Illegal Op Ambush", "Probar Emboscada Op. Ilegal", "Tester Op. Illegale", "Illegal-Op-Hinterhalt"),
            tr("Testar Cacada Policial Nemesis (VCPD/SWAT)", "Test Police Nemesis Hunt", "Probar Caza Policial", "Tester Chasse VCPD", "Polizei-Nemesis testen"),
            tr("Testar Vinganca de Lojas / Civis", "Test Shop / Civilian Revenge", "Probar Venganza Civil", "Tester Vengeance Civile", "Zivilisten-Rache testen"),
            tr("Simular Evolucao (+1 Nivel no Rival Topo)", "Simulate Promotion (+1 Rank Top Rival)", "Simular Ascenso (+1 Nivel)", "Simuler Promotion (+1 Niv.)", "Befoerderung simulieren (+1)"),
            tr("Carregar Elenco Demonstrativo (5 Rivais)", "Load Demo Roster (5 Rivals)", "Cargar Elenco Demo (5 Rivales)", "Charger 5 Rivaux Demo", "5 Demo-Rivalen laden"),
            tr("Liberar Rival Ativo + Salvar Agora", "Clear Active Rival + Save Now", "Liberar Rival Activo + Guardar", "Liberer Rival Actif + Sauver", "Aktiven Rivalen loeschen + Speichern"),
            g_confirmReset
                ? tr("CONFIRMAR RESET TOTAL? (Aperte Enter/A)", "CONFIRM FULL RESET? (Press Enter/A)", "CONFIRMAR RESET? (Enter/A)", "CONFIRMER RESET? (Enter/A)", "RESET BESTAETIGEN? (Enter/A)")
                : tr("Resetar Dossie, Honra e Memoria", "Reset Dossier, Honor & Memory", "Reiniciar Dossier y Memoria", "Reinitialiser Dossier & Memoire", "Dossier & Speicher zuruecksetzen")
        };

        const float rowH = 0.032f;
        const float totalH = headerH + kSbCount * rowH + 0.044f;
        drawRect(x, y, w, totalH, leonida::kColGlassBg);
        drawGlassMenuHeader(x, y, w,
                            tr("SIMULADOR & FERRAMENTAS", "SANDBOX & DEBUG TOOLS",
                               "SIMULADOR Y HERRAMIENTAS", "SIMULATEUR & OUTILS", "SANDBOX & WERKZEUGE"),
                            tr("Ferramentas opcionais de teste (separadas do modo organico)",
                               "Optional test tools (kept separate from organic play)",
                               "Herramientas opcionales de prueba", "Outils optionnels de test", "Optionale Testwerkzeuge"),
                            leonida::kColTurfWars);

        for (int i = 0; i < kSbCount; ++i) {
            float ry = y + headerH + 0.006f + i * rowH;
            if (i == g_sandboxSel) {
                uint32_t selBg = (i == 8 && g_confirmReset) ? 0x7F1D1DEE : leonida::kColGlassRowSel;
                drawRect(x + 0.006f, ry, w - 0.012f, rowH - 0.003f, selBg);
                drawRect(x + 0.006f, ry, 0.0028f, rowH - 0.003f, leonida::kColTurfWars);
            }
            leonida::drawClippedText(sbItems[i], x + 0.014f, ry + 0.005f, 0.0136f, w - 0.028f, leonida::kColTextPrimary, 0, 0);
        }
        leonida::drawClippedText(
            tr("Enter / A: Executar  |  Backspace / B: Voltar", "Enter / A: Run  |  Backspace / B: Back",
               "Enter / A: Ejecutar  |  Backspace / B: Volver", "Enter / A: Lancer  |  Backspace / B: Retour", "Enter / A: Start  |  Backspace / B: Zurueck"),
            x + 0.012f, y + totalH - 0.026f, 0.0118f, w - 0.024f, leonida::kColTextMuted, 0, 0);
        return;
    }

    // ---- VIEW 0: MENU PRINCIPAL (CLEAN GTA VI GLASS) -----------------------
    static constexpr int kMainCount = 5;
    char dossieLabel[120];
    std::snprintf(dossieLabel, sizeof(dossieLabel), "%s (%d/%d)",
                  tr("Dossie de Rivais — Inspecionar, Cacar & Tregua",
                     "Rivals Dossier — Inspect, Hunt & Truce",
                     "Dossier de Rivales — Inspeccionar y Cazar",
                     "Dossier des Rivaux — Inspecter & Chasser",
                     "Rivalen-Dossier — Akten, Jagd & Waffenruhe"),
                  countLiveRivals(), g_cfg.maxActiveNemeses);

    std::string mainItems[kMainCount] = {
        dossieLabel,
        tr("Reputacao, Calor das Zonas & Aliados", "Reputation, Zone Heat & Allies",
           "Reputacion, Zonas y Aliados", "Reputation, Zones & Allies", "Ruf, Zonen & Verbuendete"),
        tr("Feed de Leonida (Cronicas & Eventos)", "Leonida Feed (Chronicle & Events)",
           "Feed de Leonida (Eventos)", "Fil de Leonida (Evenements)", "Leonida-Feed (Ereignisse)"),
        tr("Configuracoes, Idioma & INI", "Settings, Language & INI",
           "Ajustes, Idioma e INI", "Parametres, Langue & INI", "Einstellungen, Sprache & INI"),
        tr("Simulador & Ferramentas (Sandbox)", "Sandbox & Test Tools",
           "Simulador y Herramientas", "Simulateur & Outils", "Sandbox & Testwerkzeuge")
    };

    const float rowH = 0.036f;
    const float honorBoxH = 0.036f;
    const float totalH = headerH + honorBoxH + kMainCount * rowH + 0.044f;

    drawRect(x, y, w, totalH, leonida::kColGlassBg);
    char zoneSub[150];
    std::snprintf(zoneSub, sizeof(zoneSub), "%s: %s (%s)  |  %s",
                  tr("Zona", "Zone", "Zona", "Zone", "Zone"),
                  territoryName(curTerr), territoryGangName(curTerr),
                  isPlayerProtectedByInteriorOrMission(me)
                      ? tr("Protegido (Interior/Missao)", "Protected (Interior/Mission)", "Protegido", "Protege", "Geschuetzt")
                      : tr("Mundo Aberto Ativo", "Free Roam Active", "Mundo Abierto", "Monde Ouvert", "Freies Spiel"));
    drawGlassMenuHeader(x, y, w, kAuthorFull, zoneSub, leonida::kColNemesisHostile);

    drawHonorMeterBar(x + 0.012f, y + headerH + 0.008f, w - 0.024f, g_honor, lang);

    float listTop = y + headerH + honorBoxH + 0.006f;
    for (int i = 0; i < kMainCount; ++i) {
        float ry = listTop + i * rowH;
        if (i == g_mainSel) {
            drawRect(x + 0.006f, ry, w - 0.012f, rowH - 0.003f, leonida::kColGlassRowSel);
            drawRect(x + 0.006f, ry, 0.0028f, rowH - 0.003f, leonida::kColNemesisHostile);
        }
        leonida::drawClippedText(mainItems[i], x + 0.014f, ry + 0.007f, 0.0144f, w - 0.028f, leonida::kColTextPrimary, 0, 0);
    }

    char footer[160];
    std::snprintf(footer, sizeof(footer), "%s / LB+Down: %s  |  Setas/D-Pad  |  Enter/A",
                  vkKeyLabel(g_cfg.menuKeyVk),
                  tr("Fechar", "Close", "Cerrar", "Fermer", "Schliessen"));
    leonida::drawClippedText(footer, x + 0.012f, y + totalH - 0.026f, 0.0118f, w - 0.024f, leonida::kColTextMuted, 0, 0);
}

// ---- Entrada de Teclado + Controle (VK_GAMEPAD_*) --------------------------

static void onKey(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL, BOOL isUpNow) {
    if (isUpNow || !g_signatureValid) return;

    if (static_cast<int>(key) == g_cfg.menuKeyVk) {
        g_menuOpen = !g_menuOpen;
        g_menuView = VIEW_MAIN;
        g_confirmReset = false;
        if (!g_menuOpen && g_saveDirty) flushAllSavesNow();
        return;
    }

    if (!g_menuOpen) {
        if (static_cast<int>(key) == g_cfg.provokeKeyVk) {
            g_pendingProvoke = true;
        } else if (static_cast<int>(key) == g_cfg.defuseKeyVk) {
            g_pendingDefuse = true;
        }
        return;
    }

    const bool navUp     = (key == VK_UP     || key == VK_GAMEPAD_DPAD_UP);
    const bool navDown   = (key == VK_DOWN   || key == VK_GAMEPAD_DPAD_DOWN);
    const bool navSelect = (key == VK_RETURN || key == VK_GAMEPAD_A);
    const bool navBack   = (key == VK_BACK   || key == VK_ESCAPE || key == VK_GAMEPAD_B);

    if (g_menuView == VIEW_ROSTER) {
        int n = static_cast<int>(g_rivals.size());
        if (navUp && n > 0) g_rosterSel = (g_rosterSel + n - 1) % n;
        else if (navDown && n > 0) g_rosterSel = (g_rosterSel + 1) % n;
        else if (navSelect && n > 0) {
            g_detailActionSel = 0;
            g_cachedHistoryNpcId = 0;
            g_menuView = VIEW_RIVAL_DETAIL;
        } else if (navBack) {
            g_menuView = VIEW_MAIN;
        }
        return;
    }

    if (g_menuView == VIEW_RIVAL_DETAIL) {
        if (navUp) g_detailActionSel = (g_detailActionSel + 2) % 3;
        else if (navDown) g_detailActionSel = (g_detailActionSel + 1) % 3;
        else if (navSelect) g_pendingAction = 300 + g_detailActionSel;
        else if (navBack) g_menuView = VIEW_ROSTER;
        return;
    }

    if (g_menuView == VIEW_REPUTATION) {
        if (navSelect) g_pendingAction = 400;
        else if (navBack) g_menuView = VIEW_MAIN;
        return;
    }

    if (g_menuView == VIEW_FEED) {
        if (navUp && g_feedScroll > 0) --g_feedScroll;
        else if (navDown) ++g_feedScroll;
        else if (navBack) g_menuView = VIEW_MAIN;
        return;
    }

    if (g_menuView == VIEW_SETTINGS) {
        if (navUp) g_settingsSel = (g_settingsSel + 10) % 11;
        else if (navDown) g_settingsSel = (g_settingsSel + 1) % 11;
        else if (navSelect) g_pendingAction = 100 + g_settingsSel;
        else if (navBack) g_menuView = VIEW_MAIN;
        return;
    }

    if (g_menuView == VIEW_SANDBOX) {
        if (navUp) { g_sandboxSel = (g_sandboxSel + 8) % 9; g_confirmReset = false; }
        else if (navDown) { g_sandboxSel = (g_sandboxSel + 1) % 9; g_confirmReset = false; }
        else if (navSelect) g_pendingAction = 200 + g_sandboxSel;
        else if (navBack) { g_menuView = VIEW_MAIN; g_confirmReset = false; }
        return;
    }

    // VIEW_MAIN
    if (navUp) g_mainSel = (g_mainSel + 4) % 5;
    else if (navDown) g_mainSel = (g_mainSel + 1) % 5;
    else if (navBack) {
        g_menuOpen = false;
        if (g_saveDirty) flushAllSavesNow();
    } else if (navSelect) {
        g_pendingAction = g_mainSel;
    }
}

// ---- Acoes de Menu & Ciclo de Vida -----------------------------------------

static void applyPreset(bool fullMode) {
    g_cfg.presetFull    = fullMode;
    g_cfg.nameCard      = true;
    g_cfg.policeNemesis = true;
    g_cfg.combatMorale  = true;
    if (fullMode) {
        g_cfg.autoAmbushes   = true;
        g_cfg.opsAndMissions = true;
        g_cfg.shopsAndStreet = true;
    } else {
        g_cfg.autoAmbushes   = false;
        g_cfg.opsAndMissions = true;
        g_cfg.shopsAndStreet = false;
    }
    requestSave(false);
    pushToast("CONFIG",
              fullMode ? tr("Preset COMPLETO Ativado", "FULL Preset Enabled", "Preset COMPLETO", "Preset COMPLET", "VOLL-Preset")
                       : tr("Preset LEVE Ativado", "LIGHT Preset Enabled", "Preset LIGERO", "Preset LEGER", "LEICHT-Preset"),
              fullMode ? tr("Todos os retornos organicos ativos.", "All organic modules ON.", "Todos los modulos ON.", "Tous les modules ON.", "Alle Module AN.")
                       : tr("Sem emboscadas automaticas.", "Auto-ambushes paused.", "Sin emboscadas auto.", "Sans embuscades auto.", "Ohne Auto-Hinterhalte."),
              leonida::kColHonorGood, 2600, true);
}

static void promoteTopRivalManual() {
    Ped me = PLAYER::PLAYER_PED_ID();
    int curTerr = detectTerritoryFromCoords(ENTITY::GET_ENTITY_COORDS(me, TRUE));
    int idx = (g_activeRivalIdx >= 0) ? g_activeRivalIdx : pickBestRivalIdx(CAT_GANG, curTerr);
    if (idx < 0 && !g_rivals.empty()) idx = 0;
    if (idx < 0 || idx >= static_cast<int>(g_rivals.size())) {
        pushToast("CONFIG",
                  tr("Dossie vazio", "Dossier is empty", "Dossier vacio", "Dossier vide", "Dossier leer"),
                  tr("Promova um NPC proximo ou carregue o elenco demo.", "Promote a nearby NPC or load demo roster.",
                     "Promueve un NPC cercano.", "Promouvez un PNJ proche.", "Befoerdere einen nahen NPC."),
                  leonida::kColHonorBad, 2800, true);
        return;
    }
    RivalProfile& r = g_rivals[idx];
    r.rank = clampInt(r.rank + 1, 1, 4);
    r.scars += 1;
    r.revenge = clampInt(r.revenge + 15, 0, 100);
    r.weaponKey = weaponForRival(r);
    g_core.pushEvent(r, rankLabelLang(g_cfg.language, r.category, r.rank), "rancor", "Evolucao simulada no menu");
    g_cachedHistoryNpcId = 0;
    requestSave(false);
    pushToast("CONFIG",
              r.name + " -> " + rankLabelLang(g_cfg.language, r.category, r.rank),
              "Bounty: $" + std::to_string(r.bountyDollars()),
              categoryAccentColor(r.category), 2800, true);
}

static void resetAllMemory() {
    clearActiveRival(false);
    clearAllAllies();
    g_provokedNpcs.clear();
    g_pendingPoliceCalls.clear();
    g_watchedCombatPeds.clear();
    g_bannedShopModels.clear();
    g_honor = 0;
    g_cachedHistoryNpcId = 0;

    initCleanRosterState();
    if (!g_statePath.empty()) DeleteFileA(g_statePath.c_str());
    if (!g_rosterPath.empty()) DeleteFileA(g_rosterPath.c_str());
    if (!g_honorPath.empty()) DeleteFileA(g_honorPath.c_str());

    g_core.resetEngine(20261223ull);
    flushAllSavesNow();
    g_confirmReset = false;

    pushToast("CONFIG",
              tr("Dossie & Memoria Resetados!", "Dossier & Memory Reset!", "Dossier Reiniciado!", "Dossier Reinitialise!", "Dossier Zurueckgesetzt!"),
              tr("Sistema limpo e pronto para novos rivais organicos.", "Clean slate ready for new organic rivals.",
                 "Listo para nuevos rivales.", "Pret pour de nouveaux rivaux.", "Bereit fuer neue Rivalen."),
              leonida::kColHonorGood, 3400, true);
}

static void executePendingMenuAction(int act) {
    if (act >= 0 && act < 10) {
        switch (act) {
            case 0: g_menuView = VIEW_ROSTER; break;
            case 1: g_menuView = VIEW_REPUTATION; break;
            case 2: g_menuView = VIEW_FEED; g_feedScroll = 0; break;
            case 3: g_menuView = VIEW_SETTINGS; break;
            case 4: g_menuView = VIEW_SANDBOX; g_confirmReset = false; break;
            default: break;
        }
        return;
    }

    // VIEW_SETTINGS (100..110)
    if (act >= 100 && act < 200) {
        switch (act - 100) {
            case 0:
                g_cfg.language = (g_cfg.language + 1) % LANG_COUNT;
                requestSave(false);
                pushToast("CONFIG", languageName(g_cfg.language),
                          tr("Idioma atualizado instantaneamente.", "Language updated instantly.",
                             "Idioma actualizado.", "Langue mise a jour.", "Sprache aktualisiert."),
                          leonida::kColHonorGood, 2400, true);
                break;
            case 1: applyPreset(!g_cfg.presetFull); break;
            case 2: g_cfg.nameCard = !g_cfg.nameCard; writeNemesisIni(g_iniPath, g_cfg); requestSave(false); break;
            case 3: g_cfg.worldPrompts3d = !g_cfg.worldPrompts3d; writeNemesisIni(g_iniPath, g_cfg); requestSave(false); break;
            case 4: g_cfg.provokeEnabled = !g_cfg.provokeEnabled; writeNemesisIni(g_iniPath, g_cfg); requestSave(false); break;
            case 5: g_cfg.autoAmbushes = !g_cfg.autoAmbushes; requestSave(false); break;
            case 6: g_cfg.policeNemesis = !g_cfg.policeNemesis; requestSave(false); break;
            case 7: g_cfg.opsAndMissions = !g_cfg.opsAndMissions; requestSave(false); break;
            case 8: g_cfg.shopsAndStreet = !g_cfg.shopsAndStreet; requestSave(false); break;
            case 9: g_cfg.combatMorale = !g_cfg.combatMorale; requestSave(false); break;
            case 10:
                loadNemesisIniFile(g_iniPath, g_cfg);
                pushToast("CONFIG",
                          tr("nemesis_config.ini recarregado!", "nemesis_config.ini reloaded!",
                             "nemesis_config.ini recargado!", "nemesis_config.ini recharge!", "nemesis_config.ini neu geladen!"),
                          std::string("Menu: ") + vkKeyLabel(g_cfg.menuKeyVk) + " | Max Nemesis: " + std::to_string(g_cfg.maxActiveNemeses),
                          leonida::kColHonorGood, 3000, true);
                break;
            default: break;
        }
        return;
    }

    // VIEW_SANDBOX (200..208)
    if (act >= 200 && act < 300) {
        switch (act - 200) {
            case 0: promoteNearestLoadedNpcManual(); break;
            case 1: spawnRivalByCategory(CAT_GANG, false); break;
            case 2: spawnRivalByCategory(CAT_ILLEGAL_OP, false); break;
            case 3: spawnRivalByCategory(CAT_POLICE, false); break;
            case 4: spawnRivalByCategory((g_killsShop >= g_killsStreet) ? CAT_SHOP : CAT_STREET, false); break;
            case 5: promoteTopRivalManual(); break;
            case 6: populateDemoRivals(); break;
            case 7: clearActiveRival(true); flushAllSavesNow(); break;
            case 8:
                if (!g_confirmReset) {
                    g_confirmReset = true;
                } else {
                    resetAllMemory();
                }
                break;
            default: break;
        }
        return;
    }

    // VIEW_RIVAL_DETAIL (300..302)
    if (act >= 300 && act < 400) {
        if (g_rosterSel < 0 || g_rosterSel >= static_cast<int>(g_rivals.size())) return;
        RivalProfile& r = g_rivals[g_rosterSel];
        if (act == 300 && r.status != STATUS_DEAD) {
            r.status = (r.status == STATUS_HUNTED) ? STATUS_ACTIVE : STATUS_HUNTED;
            requestSave(false);
            pushToast("CONFIG",
                      r.name,
                      (r.status == STATUS_HUNTED)
                          ? tr("Marcado como Alvo Prioritario na zona dele!", "Marked as Priority Hunt Target!",
                               "Marcado como Objetivo de Caza!", "Marque comme Cible Prioritaire!", "Als Jagdziel markiert!")
                          : tr("Caca prioritaria desmarcada.", "Priority hunt cleared.",
                               "Objetivo desmarcado.", "Cible retiree.", "Jagdziel aufgehoben."),
                      leonida::kColUsedCars, 3000, true);
        } else if (act == 301 && r.status != STATUS_DEAD) {
            r.revenge = std::max(10, r.revenge - 35);
            if (r.status == STATUS_HUNTED) r.status = STATUS_ACTIVE;
            g_core.pushEvent(r, rankLabelLang(g_cfg.language, r.category, r.rank), "amenizado", "Tregua individual negociada");
            g_cachedHistoryNpcId = 0;
            requestSave(false);
            pushToast("TREGUA",
                      r.name + " — " + tr("Tregua Negociada", "Truce Negotiated", "Tregua Negociada", "Treve Negociee", "Waffenruhe"),
                      tr("Rancor reduzido em -35%.", "Grudge lowered by -35%.", "Rencor -35%.", "Rancune -35%.", "Groll -35%."),
                      leonida::kColHonorGood, 2800, true);
        } else if (act == 302) {
            if (g_rosterSel == g_activeRivalIdx) clearActiveRival(false);
            else if (g_activeRivalIdx > g_rosterSel) --g_activeRivalIdx;
            std::string removedName = r.name;
            g_rivals.erase(g_rivals.begin() + g_rosterSel);
            g_menuView = VIEW_ROSTER;
            requestSave(false);
            pushToast("CONFIG", removedName,
                      tr("Arquivado e removido do dossie.", "Archived from dossier.", "Eliminado del dossier.", "Retire du dossier.", "Aus Dossier entfernt."),
                      leonida::kColHonorGood, 2600, true);
        }
        return;
    }

    if (act == 400) {
        performTruceAndRedemption();
    }
}

static void onUnload() {
    // Sem locks nem threads destacadas: retorno instantaneo e seguro no hot-reload (Insert)
    clearActiveRival(false);
    clearAllAllies();
    flushAllSavesNow();
    g_core.unload();
    logLine("[NemesisMod] v1.1 descarregado com seguranca.");
}

static void scriptMain() {
    g_signatureValid = verifyAuthorIntegrity();
    if (!g_signatureValid) {
        logLine("[NemesisMod] ERRO CRITICO: assinatura de autoria adulterada!");
        for (;;) { WAIT(1000); }
    }

    logLine("[NemesisMod] Leonida Nemesis v1.1 - by LucVoid (All Rights Reserved).");
    bool coreOk = loadNemesisCoreAndFiles();

    ULONGLONG bootNow   = GetTickCount64();
    g_lastGangAmbushMs  = bootNow;
    g_lastOpAmbushMs    = bootNow;
    g_lastCivilAmbushMs = bootNow;
    g_lastDecayRealMs   = bootNow;

    if (!coreOk) {
        pushToast("NEMESIS",
                  "Erro ao carregar nemesis_core.dll",
                  "Coloque nemesis_core.dll na pasta mods.",
                  leonida::kColNemesisHostile, 4200, true);
    }

    for (;;) {
        if (g_pendingAction >= 0) {
            int act = g_pendingAction;
            g_pendingAction = -1;
            executePendingMenuAction(act);
        }

        monitorWorldAndNemesis();
        drawHudAndMenu();
        WAIT(0);
    }
}

} // namespace

BOOL WINAPI DllMain(HMODULE mod, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(mod);
        g_selfModule = mod;
        scriptRegister(mod, scriptMain);
        keyboardHandlerRegister(onKey);
        nemesis::vhUnloadHandlerRegister(mod, onUnload);
    } else if (reason == DLL_PROCESS_DETACH) {
        keyboardHandlerUnregister(onKey);
        scriptUnregister(mod);
    }
    return TRUE;
}
