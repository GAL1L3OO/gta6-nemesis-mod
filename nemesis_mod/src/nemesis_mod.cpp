// Leonida Nemesis v1.0 - Essential Edition for GTA VI (by LucVoid)
// ViceHook .asi (C++17) + nemesis_core.dll (Rust C-ABI)
// Arquitetura limpa, 100% organica e deterministica:
// - ZERO spawn artificial (CREATE_PED): promove e vincula apenas NPCs reais carregados pelo jogo
// - ZERO quadrantes de mapa chutando gangues: classificacao estrita por hash real de modelo
// - Maximo de 5 Nemesis memoraveis com Titulos Dinamicos, Cicatrizes, Nivel (1-4) e Moral
// - Tick de logica desacoplado (350ms), Interior Safety, Disfarce de Veiculo e Memory Decay
// - UI minimalista estilo GTA VI (leonida_ui.h) + Dossie enxuto em F8 (sem conflito com F11 Noclip)
#include "natives.h"
#include "nemesis_api.h"
#include "leonida_ui.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {

// ============================================================================
// Assinatura e Integridade v1.0 (nao alterar)
// ============================================================================
static const char kAuthorTag[]  = "by LucVoid";
static const char kAuthorFull[] = "Nemesis System v1.0 - by LucVoid";
static bool g_signatureValid = true;

static uint64_t fnv1a64Runtime(const char* s) {
    uint64_t h = 14695981039346656037ull;
    for (const volatile unsigned char* p = reinterpret_cast<const volatile unsigned char*>(s); *p != 0; ++p) {
        h ^= static_cast<uint64_t>(*p);
        h *= 1099511628211ull;
    }
    return h;
}

static bool verifyAuthorIntegrity() {
    return fnv1a64Runtime(kAuthorTag) == 0x2494C060BC6DF886ull &&
           fnv1a64Runtime(kAuthorFull) == 0xB7E703F98D142243ull;
}

// ============================================================================
// FFI com nemesis_core.dll (Rust)
// ============================================================================
using FnInit          = NemesisEngine* (*)(uint64_t);
using FnPushEventJson = char* (*)(NemesisEngine*, const char*);
using FnNextEncounter = char* (*)(NemesisEngine*);
using FnSave          = char* (*)(NemesisEngine*, const char*);
using FnLoad          = char* (*)(NemesisEngine*, const char*);
using FnFreeString    = void (*)(char*);
using FnShutdown      = void (*)(NemesisEngine*);

struct CoreApi {
    HMODULE dll = nullptr;
    NemesisEngine* engine = nullptr;
    FnInit init = nullptr;
    FnPushEventJson push_event_json = nullptr;
    FnNextEncounter next_encounter_json = nullptr;
    FnSave save = nullptr;
    FnLoad load = nullptr;
    FnFreeString free_string = nullptr;
    FnShutdown shutdown = nullptr;

    bool ready() const {
        return dll && engine && push_event_json && save && load && free_string && shutdown;
    }
};

// ============================================================================
// Categorias, Personalidades e Perfis
// ============================================================================
enum RivalCategory : int {
    CAT_POLICE = 0,
    CAT_GANG   = 1,
    CAT_STREET = 2
};

enum Temperament : int {
    TEMP_AGGRESSIVE = 0, // Nunca foge, +HP
    TEMP_COLD       = 1, // Calculista, +dano/rancor
    TEMP_COWARD     = 2  // Foge com vida < 35% e guarda rancor
};

struct RivalProfile {
    uint64_t    id = 0;
    int         category = CAT_STREET;
    int         temperament = TEMP_AGGRESSIVE;
    std::string name;
    std::string faction;
    uint64_t    modelKey = 0;
    int         rank = 1;           // 1..4
    int         revenge = 40;       // 10..100
    int         encounters = 1;
    int         scars = 0;
    int         killsOnPlayer = 0;
};

struct ProvokedNpcState {
    Ped       ped{};
    int       anger = 0;
    ULONGLONG lastTouchMs = 0;
    ULONGLONG lastDecayMs = 0;
    bool      turnedHostile = false;
    bool      calmed = false;
};

// ============================================================================
// Hashes reais de armas e modelos do GTA VI (classificacao estrita por modelo)
// ============================================================================
static constexpr uint32_t kWeaponPistol  = 0x63701876u; // Duke 1922 Pistol
static constexpr uint32_t kWeaponSmg     = 0x5EA6E528u; // BZI Vatra SMG
static constexpr uint32_t kWeaponShotgun = 0x62315124u; // Kozlov KVGA-12
static constexpr uint32_t kWeaponRifle   = 0x298D4E30u; // Duke 556 Rifle

// Policia & SWAT
static constexpr uint64_t kModelCopMale   = 0x905A787467808668ull;
static constexpr uint64_t kModelCopFemale = 0xD7514B926F90F07Dull;
static constexpr uint64_t kModelCopBike   = 0xB16CFC6294DBBBDCull;
static constexpr uint64_t kModelDirtyCop0 = 0x38F72C4759165F35ull;
static constexpr uint64_t kModelDirtyCop1 = 0xA818DEF90575E389ull;
static constexpr uint64_t kModelSwatLight = 0xF3DE794C9BFD8990ull;
static constexpr uint64_t kModelSwatHeavy = 0xE30935864A8FDB5Aull;

// Gangues reais de Leonida
static constexpr uint64_t kModelMafia0       = 0x60EF4825CE79BDFEull;
static constexpr uint64_t kModelMafia1       = 0xB8728E14ED8561C8ull;
static constexpr uint64_t kModelMafia2       = 0x89EA2441B3E2733Eull;
static constexpr uint64_t kModelKingfishersL = 0x259B29E87849AFEEull;
static constexpr uint64_t kModelKingfishers0 = 0xC6781EFA67D2DAE7ull;
static constexpr uint64_t kModelKingfishersG = 0x9BF5447492AEEFE2ull;
static constexpr uint64_t kModelM7MaraL      = 0x3A9068264B217056ull;
static constexpr uint64_t kModelM7Mara0      = 0x738D7DEA1347CCC9ull;
static constexpr uint64_t kModelM7Mara1      = 0x704825B738D59AD6ull;
static constexpr uint64_t kModelM7MaraG      = 0x6EE1534010E24B98ull;
static constexpr uint64_t kModelPolillaL     = 0x7905F33CCFC2E4E3ull;
static constexpr uint64_t kModelPolilla0     = 0xB71CA950F8EADFE5ull;
static constexpr uint64_t kModelPolilla1     = 0x99AAB817C549B47Eull;
static constexpr uint64_t kModelPolilla2     = 0xA7612A347C55134Dull;
static constexpr uint64_t kModelPolillaG     = 0xE3A74C7B8720055Eull;
static constexpr uint64_t kModelSan4SanL     = 0xAC15C475079DB8C2ull;
static constexpr uint64_t kModelSan4San0     = 0xBC50B64D025B33B9ull;
static constexpr uint64_t kModelSan4SanCooks = 0x9F0F8592F1316C90ull;
static constexpr uint64_t kModelSan4SanG     = 0xB878414F80DF5B42ull;
static constexpr uint64_t kModelSan4SanF     = 0x339426C6C267F239ull;

// ============================================================================
// Estado Global & Configuracao (nemesis_config.ini)
// ============================================================================
static HMODULE     g_selfModule = nullptr;
static CoreApi     g_core{};
static std::string g_statePath;
static std::string g_rosterPath;
static std::string g_iniPath;
static std::mutex  g_ioMutex;

static int  g_cfgLogicTickMs      = 350;
static int  g_cfgReturnCooldownS  = 180;
static int  g_cfgMemoryDecayHours = 6;
static int  g_cfgMaxNemeses       = 5;
static int  g_cfgNotifyLevel      = 1;     // 0=Silencioso, 1=Eventos Principais, 2=Completo
static bool g_cfgInteriorSafety   = true;
static bool g_cfgProvokeEnabled   = true;
static bool g_cfgNameCard         = true;
static int  g_cfgMenuKeyVk        = VK_F8;  // F8 (VK 119) - sem conflito com F4 (ViceMenu) nem F11 (Noclip)

static leonida::NativePopupQueue g_popups;
static std::vector<RivalProfile> g_rivals;
static uint64_t g_nextRivalId = 100;

// Rival ativo no mundo
static int       g_activeRivalIdx   = -1;
static Ped       g_activePed{};
static int       g_activeMarker     = -1;
static bool      g_activeFleeing    = false;
static int       g_activeMaxHp      = 200;
static ULONGLONG g_activeFarSinceMs = 0;

// Monitoramento organico do mundo
static bool        g_playerWasDead = false;
static Ped         g_watchedPed{};
static uint64_t    g_watchedModelKey = 0;
static int         g_watchedCategory = CAT_STREET;
static std::string g_watchedFaction;

static std::vector<ProvokedNpcState> g_provokedNpcs;
static bool      g_pendingProvoke   = false;
static bool      g_pendingDefuse    = false;
static ULONGLONG g_lastLogicTickMs  = 0;
static ULONGLONG g_lastReturnMs     = 0;
static ULONGLONG g_lastDecayRealMs  = 0;
static int       g_lastDecayClockHr = -1;
static WORD      g_prevPadButtons   = 0;

// Dossie Minimalista (F8)
static bool g_menuOpen      = false;
static bool g_showingRoster = false;
static bool g_confirmReset  = false;
static int  g_selected      = 0;
static int  g_pendingAction = -1;

static int clampInt(int v, int lo, int hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static std::string trimStr(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

static void notify(const std::string& title, const std::string& body,
                   uint32_t accent = leonida::kColNemesisHostile,
                   ULONGLONG ms = 3200, bool important = true) {
    if (g_cfgNotifyLevel <= 0) return;
    if (g_cfgNotifyLevel == 1 && !important) return;
    g_popups.push("NEMESIS", title, body, accent, ms);
}

// ============================================================================
// Labels & Titulos Dinamicos
// ============================================================================
static const char* categoryLabel(int cat) {
    switch (cat) {
        case CAT_POLICE: return "VCPD";
        case CAT_GANG:   return "GANGUE";
        default:         return "RIVAL";
    }
}

static const char* temperamentLabel(int t) {
    switch (t) {
        case TEMP_COLD:   return "Frio";
        case TEMP_COWARD: return "Covarde";
        default:          return "Agressivo";
    }
}

static const char* dynamicTitleForRival(const RivalProfile& r) {
    if (r.killsOnPlayer >= 2)            return "O Implacavel";
    if (r.killsOnPlayer == 1)            return "Carrasco";
    if (r.scars >= 3)                    return "Cicatriz de Ferro";
    if (r.scars >= 1 && r.rank >= 2)     return "Sobrevivente";
    if (r.revenge >= 85)                 return "Sede de Vinganca";
    if (r.category == CAT_POLICE && r.rank >= 2) return "Cacador da VCPD";
    if (r.temperament == TEMP_COWARD)    return "Oportunista";
    return "Rival de Leonida";
}

static uint32_t categoryColor(int cat) {
    switch (cat) {
        case CAT_POLICE: return leonida::kColPolice;
        case CAT_GANG:   return leonida::kColNemesisHostile;
        default:         return leonida::kColHonorBad;
    }
}

static uint32_t weaponForRank(int cat, int rank) {
    if (cat == CAT_POLICE) {
        if (rank >= 4) return kWeaponRifle;
        if (rank >= 3) return kWeaponShotgun;
        return kWeaponPistol;
    }
    if (rank >= 4) return kWeaponRifle;
    if (rank >= 3) return kWeaponShotgun;
    if (rank >= 2) return kWeaponSmg;
    return kWeaponPistol;
}

static std::string generateRivalName(int cat, uint64_t seed) {
    static const char* kPoliceNames[] = {
        "Oficial Ramirez", "Sargento Vance", "Tenente Morales",
        "Inspetor Castillo", "Agente Mercer", "Cabo Vega"
    };
    static const char* kStreetNames[] = {
        "Salvadore Cruz", "Victor Navarro", "Diego Mendoza", "Rafael Soto",
        "Hector Duarte", "Mateo Delgado", "Bruno Cortes", "Dante Rojas",
        "Rico Salazar", "Carlos Batista", "Niko Perez", "Lucca Moretti"
    };
    if (cat == CAT_POLICE) {
        return kPoliceNames[seed % (sizeof(kPoliceNames) / sizeof(kPoliceNames[0]))];
    }
    return kStreetNames[seed % (sizeof(kStreetNames) / sizeof(kStreetNames[0]))];
}

// Classificacao ESTRITA por modelo real do ped (zero quadrante de mapa)
static void classifyPedModel(uint64_t mk, int wantedLevel, int& outCat, std::string& outFaction) {
    if (mk == kModelCopMale || mk == kModelCopFemale || mk == kModelCopBike ||
        mk == kModelDirtyCop0 || mk == kModelDirtyCop1 ||
        mk == kModelSwatLight || mk == kModelSwatHeavy) {
        outCat = CAT_POLICE; outFaction = "VCPD"; return;
    }
    if (mk == kModelMafia0 || mk == kModelMafia1 || mk == kModelMafia2) {
        outCat = CAT_GANG; outFaction = "Italian Mafia"; return;
    }
    if (mk == kModelKingfishersL || mk == kModelKingfishers0 || mk == kModelKingfishersG) {
        outCat = CAT_GANG; outFaction = "Kingfishers"; return;
    }
    if (mk == kModelM7MaraL || mk == kModelM7Mara0 || mk == kModelM7Mara1 || mk == kModelM7MaraG) {
        outCat = CAT_GANG; outFaction = "M7 Mara"; return;
    }
    if (mk == kModelPolillaL || mk == kModelPolilla0 || mk == kModelPolilla1 ||
        mk == kModelPolilla2 || mk == kModelPolillaG) {
        outCat = CAT_GANG; outFaction = "Polilla Negra"; return;
    }
    if (mk == kModelSan4SanL || mk == kModelSan4San0 || mk == kModelSan4SanCooks ||
        mk == kModelSan4SanG || mk == kModelSan4SanF) {
        outCat = CAT_GANG; outFaction = "San4San"; return;
    }
    if (wantedLevel >= 2) {
        outCat = CAT_POLICE; outFaction = "VCPD"; return;
    }
    outCat = CAT_STREET;
    outFaction = "Ruas de Leonida";
}

// ============================================================================
// Configuracao INI + Persistencia (Rust nemesis_core.dll + nemesis_roster.dat)
// ============================================================================
static std::string getModuleDir(HMODULE mod) {
    char buf[MAX_PATH] = {};
    DWORD len = GetModuleFileNameA(mod, buf, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return ".";
    std::string s(buf, len);
    size_t pos = s.find_last_of("\\/");
    return (pos == std::string::npos) ? "." : s.substr(0, pos);
}

static void writeDefaultIni(const std::string& path) {
    if (path.empty()) return;
    std::lock_guard<std::mutex> lk(g_ioMutex);
    std::ofstream f(path, std::ios::trunc);
    if (!f) return;
    f << "# Leonida Nemesis v1.0 - Configuracao (by LucVoid)\n";
    f << "# Edite e recarregue no jogo em: F8 -> Recarregar nemesis_config.ini\n\n";
    f << "[Nemesis]\n";
    f << "logic_tick_ms=" << g_cfgLogicTickMs << "\n";
    f << "return_cooldown_sec=" << g_cfgReturnCooldownS << "\n";
    f << "memory_decay_hours=" << g_cfgMemoryDecayHours << "\n";
    f << "max_nemeses=" << g_cfgMaxNemeses << "\n";
    f << "notify_level=" << g_cfgNotifyLevel << "\n";
    f << "interior_safety=" << (g_cfgInteriorSafety ? 1 : 0) << "\n";
    f << "provoke_enabled=" << (g_cfgProvokeEnabled ? 1 : 0) << "\n";
    f << "name_card=" << (g_cfgNameCard ? 1 : 0) << "\n";
    f << "menu_key_vk=" << g_cfgMenuKeyVk << "\n";
}

static void loadIni(bool silent) {
    if (g_iniPath.empty()) return;
    std::ifstream f(g_iniPath);
    if (!f) {
        writeDefaultIni(g_iniPath);
        return;
    }
    std::string line;
    while (std::getline(f, line)) {
        std::string t = trimStr(line);
        if (t.empty() || t[0] == '#' || t[0] == ';' || t[0] == '[') continue;
        size_t eq = t.find('=');
        if (eq == std::string::npos) continue;
        std::string k = trimStr(t.substr(0, eq));
        std::string v = trimStr(t.substr(eq + 1));
        int iv = std::atoi(v.c_str());
        if (k == "logic_tick_ms")           g_cfgLogicTickMs = clampInt(iv, 100, 1500);
        else if (k == "return_cooldown_sec" || k == "ambush_cooldown_sec")
                                            g_cfgReturnCooldownS = clampInt(iv, 45, 600);
        else if (k == "memory_decay_hours") g_cfgMemoryDecayHours = clampInt(iv, 1, 72);
        else if (k == "max_nemeses" || k == "max_active_nemeses")
                                            g_cfgMaxNemeses = clampInt(iv, 3, 12);
        else if (k == "notify_level")       g_cfgNotifyLevel = clampInt(iv, 0, 2);
        else if (k == "interior_safety")    g_cfgInteriorSafety = (iv != 0);
        else if (k == "provoke_enabled")    g_cfgProvokeEnabled = (iv != 0);
        else if (k == "name_card")          g_cfgNameCard = (iv != 0);
        else if (k == "menu_key_vk")        g_cfgMenuKeyVk = clampInt(iv, 0x08, 0xFE);
    }
    if (!silent) {
        notify("Configuracao recarregada",
               "Tick " + std::to_string(g_cfgLogicTickMs) + "ms | Max Nemesis: " + std::to_string(g_cfgMaxNemeses),
               leonida::kColHonorGood, 2800, true);
    }
}

static void saveRoster(bool synchronous = false) {
    if (g_rosterPath.empty()) return;
    std::ostringstream out;
    out << "VER|1\n";
    for (const auto& r : g_rivals) {
        out << "RIVAL|" << r.id << "|" << r.category << "|" << r.temperament << "|"
            << r.name << "|" << r.faction << "|" << r.modelKey << "|"
            << r.rank << "|" << r.revenge << "|" << r.encounters << "|"
            << r.scars << "|" << r.killsOnPlayer << "\n";
    }
    std::string path = g_rosterPath;
    std::string payload = out.str();
    auto fn = [path, payload]() {
        std::lock_guard<std::mutex> lk(g_ioMutex);
        std::ofstream f(path, std::ios::trunc);
        if (f) f << payload;
    };
    if (synchronous) fn();
    else std::thread(fn).detach();
}

static void loadRoster() {
    if (g_rosterPath.empty()) return;
    std::lock_guard<std::mutex> lk(g_ioMutex);
    std::ifstream in(g_rosterPath);
    if (!in) return;

    std::string firstLine;
    if (!std::getline(in, firstLine) || firstLine != "VER|1") {
        // Ignora formato legado inflado (16 NPCs falsos) e comeca limpo
        return;
    }

    std::vector<RivalProfile> loaded;
    std::string line;
    uint64_t maxId = 99;
    while (std::getline(in, line)) {
        if (line.rfind("RIVAL|", 0) != 0) continue;
        std::vector<std::string> p;
        std::stringstream ss(line);
        std::string item;
        while (std::getline(ss, item, '|')) p.push_back(item);
        if (p.size() < 12) continue;
        try {
            RivalProfile r{};
            r.id            = std::stoull(p[1]);
            r.category      = clampInt(std::stoi(p[2]), CAT_POLICE, CAT_STREET);
            r.temperament   = clampInt(std::stoi(p[3]), TEMP_AGGRESSIVE, TEMP_COWARD);
            r.name          = p[4];
            r.faction       = p[5];
            r.modelKey      = std::stoull(p[6]);
            r.rank          = clampInt(std::stoi(p[7]), 1, 4);
            r.revenge       = clampInt(std::stoi(p[8]), 10, 100);
            r.encounters    = std::stoi(p[9]);
            r.scars         = std::stoi(p[10]);
            r.killsOnPlayer = std::stoi(p[11]);
            if (r.id > maxId) maxId = r.id;
            loaded.push_back(r);
        } catch (...) {}
    }
    g_rivals = std::move(loaded);
    g_nextRivalId = maxId + 1;
}

static void corePushEvent(uint64_t rivalId, const char* tipo, const char* desc) {
    if (!g_core.ready()) return;
    char json[320];
    std::snprintf(json, sizeof(json),
                  "{\"npc_id\":%llu,\"tipo\":\"%s\",\"descricao\":\"%s\"}",
                  static_cast<unsigned long long>(rivalId), tipo, desc);
    char* res = g_core.push_event_json(g_core.engine, json);
    if (res) g_core.free_string(res);
}

static void saveAll(bool synchronous = false) {
    saveRoster(synchronous);
    if (g_core.ready() && !g_statePath.empty()) {
        char* res = g_core.save(g_core.engine, g_statePath.c_str());
        if (res) g_core.free_string(res);
    }
}

static bool loadNemesisCore() {
    std::string dir = getModuleDir(g_selfModule);
    std::string dllPath = dir + "\\nemesis_core.dll";
    g_statePath  = dir + "\\nemesis_state.json";
    g_rosterPath = dir + "\\nemesis_roster.dat";
    g_iniPath    = dir + "\\nemesis_config.ini";

    g_rivals.clear();
    loadIni(true);
    loadRoster();

    g_core.dll = LoadLibraryA(dllPath.c_str());
    if (!g_core.dll) {
        logLine("[NemesisMod] nemesis_core.dll nao encontrada.");
        return false;
    }
    g_core.init                = reinterpret_cast<FnInit>(GetProcAddress(g_core.dll, "nemesis_init"));
    g_core.push_event_json     = reinterpret_cast<FnPushEventJson>(GetProcAddress(g_core.dll, "nemesis_push_event_json"));
    g_core.next_encounter_json = reinterpret_cast<FnNextEncounter>(GetProcAddress(g_core.dll, "nemesis_next_encounter_json"));
    g_core.save                = reinterpret_cast<FnSave>(GetProcAddress(g_core.dll, "nemesis_save"));
    g_core.load                = reinterpret_cast<FnLoad>(GetProcAddress(g_core.dll, "nemesis_load"));
    g_core.free_string         = reinterpret_cast<FnFreeString>(GetProcAddress(g_core.dll, "nemesis_free_string"));
    g_core.shutdown            = reinterpret_cast<FnShutdown>(GetProcAddress(g_core.dll, "nemesis_shutdown"));

    if (!g_core.init || !g_core.push_event_json || !g_core.save || !g_core.load || !g_core.free_string || !g_core.shutdown) {
        return false;
    }
    g_core.engine = g_core.init(20260606ull);
    if (!g_core.engine) return false;

    char* loaded = g_core.load(g_core.engine, g_statePath.c_str());
    if (loaded) g_core.free_string(loaded);
    return true;
}

// ============================================================================
// Helpers de Nativas (seguros e verificados)
// ============================================================================
static uint64_t getEntityModel64(Entity e) {
    if (!ENTITY::DOES_ENTITY_EXIST(e) || !nativeExists(0xA691AB3F8E47D276ull)) return 0;
    return static_cast<uint64_t>(ENTITY::GET_ENTITY_MODEL(e));
}

static bool isMissionEntitySafe(Entity e) {
    if (!ENTITY::DOES_ENTITY_EXIST(e) || !nativeExists(0xB24B442EEC7E6F09ull)) return false;
    return ENTITY::IS_ENTITY_A_MISSION_ENTITY(e) != FALSE;
}

static bool isPlayerInSafeInterior(Ped me) {
    if (!g_cfgInteriorSafety) return false;
    return nativeExists(0xA89B909E4BE89767ull) && (INTERIOR::GET_INTERIOR_FROM_ENTITY(me) != 0);
}

static bool isPlayerInVehicle(Ped me) {
    return nativeExists(0xE2DA35F466854298ull) && (PED::IS_PED_IN_ANY_VEHICLE(me, FALSE, FALSE, FALSE) != FALSE);
}

static Entity getPlayerAimedPed(Ped me) {
    if (nativeExists(0x64C129534DC77AFDull)) {
        Entity target{};
        if (PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(0, reinterpret_cast<uint64_t>(&target)) &&
            ENTITY::DOES_ENTITY_EXIST(target) && target != me && !ENTITY::IS_ENTITY_DEAD(target) &&
            ENTITY::IS_ENTITY_A_PED(target)) {
            return target;
        }
    }
    if (nativeExists(0x8837C0A8C723C972ull)) {
        Entity target{};
        if (PLAYER::GET_PLAYER_TARGET_ENTITY(0, reinterpret_cast<uint64_t>(&target)) &&
            ENTITY::DOES_ENTITY_EXIST(target) && target != me && !ENTITY::IS_ENTITY_DEAD(target) &&
            ENTITY::IS_ENTITY_A_PED(target)) {
            return target;
        }
    }
    return Entity{};
}

static void releaseNpcClean(Ped p) {
    if (!ENTITY::DOES_ENTITY_EXIST(p)) return;
    if (!ENTITY::IS_ENTITY_DEAD(p)) {
        if (nativeExists(0xE9500D321E10C3EDull)) TASK::CLEAR_PED_TASKS(p, TRUE, FALSE);
        if (nativeExists(0xD8B095E444631F88ull)) TASK::TASK_WANDER_STANDARD(p, 10.0f, 10);
    }
    if (nativeExists(0xC9AB631CDA6A22BDull)) {
        Ped tmp = p;
        ENTITY::SET_PED_AS_NO_LONGER_NEEDED(reinterpret_cast<uint64_t>(&tmp));
    }
}

static void clearActiveRival() {
    if (g_activeMarker >= 0) {
        mapMarkerRemove(g_activeMarker);
        g_activeMarker = -1;
    }
    releaseNpcClean(g_activePed);
    g_activePed = Ped{};
    g_activeRivalIdx = -1;
    g_activeFleeing = false;
    g_activeFarSinceMs = 0;
}

static int buffRivalPed(Ped p, const RivalProfile& r) {
    int baseHp = 190 + (r.rank * 45) + (r.scars * 12);
    if (r.temperament == TEMP_AGGRESSIVE) baseHp += 35;
    if (nativeExists(0x13275C57B4CF99ECull)) ENTITY::SET_ENTITY_MAX_HEALTH(p, baseHp);
    if (nativeExists(0xD3B46F5AA58B030Eull)) ENTITY::SET_ENTITY_HEALTH(p, baseHp, 0, 0);
    if (nativeExists(0xF5F5113792822C42ull)) {
        int armor = (r.category == CAT_POLICE ? 35 : 15) + (r.rank * 15);
        PED::SET_PED_ARMOUR(p, armor > 100 ? 100 : armor);
    }
    if (nativeExists(0x31E49B3380E9F154ull)) {
        PED::SET_PED_ACCURACY(p, clampInt(32 + r.rank * 10, 30, 75));
    }
    return baseHp;
}

static void equipRivalWeapon(Ped p, uint32_t weaponHash) {
    if (nativeExists(0xD4B65FA968BA0E38ull)) {
        WEAPON::GIVE_WEAPON_TO_PED(p, static_cast<Hash>(weaponHash), 180, FALSE, TRUE);
    }
}

// ============================================================================
// Gestao Organica dos Nemesis (max 5 memoraveis)
// ============================================================================
static int promoteOrUpdateRival(uint64_t modelKey, int cat, const std::string& faction,
                                const char* reason, bool killedPlayer) {
    // 1. Tenta atualizar rival existente com mesmo modelo/faccao
    for (int i = 0; i < static_cast<int>(g_rivals.size()); ++i) {
        auto& r = g_rivals[i];
        if ((modelKey != 0 && r.modelKey == modelKey) || (r.category == cat && r.faction == faction)) {
            if (killedPlayer) {
                r.killsOnPlayer += 1;
                r.rank = (r.rank < 4) ? (r.rank + 1) : 4;
                r.revenge = clampInt(r.revenge + 20, 10, 100);
            } else {
                r.revenge = clampInt(r.revenge + 15, 10, 100);
            }
            r.encounters += 1;
            corePushEvent(r.id, killedPlayer ? "derrotou_jogador" : "rancor", reason);
            saveAll();
            return i;
        }
    }

    // 2. Respeita o teto de Nemesis memoraveis (padrao 5) removendo o menos relevante nao-ativo
    size_t cap = static_cast<size_t>(clampInt(g_cfgMaxNemeses, 3, 12));
    while (g_rivals.size() >= cap) {
        int worst = -1;
        for (int i = 0; i < static_cast<int>(g_rivals.size()); ++i) {
            if (i == g_activeRivalIdx) continue;
            if (worst < 0 || g_rivals[i].revenge < g_rivals[worst].revenge) worst = i;
        }
        if (worst < 0) break;
        g_rivals.erase(g_rivals.begin() + worst);
        if (g_activeRivalIdx > worst) --g_activeRivalIdx;
    }

    RivalProfile nr{};
    nr.id            = g_nextRivalId++;
    nr.category      = cat;
    nr.temperament   = static_cast<int>((nr.id + modelKey) % 3);
    nr.name          = generateRivalName(cat, nr.id);
    nr.faction       = faction;
    nr.modelKey      = modelKey;
    nr.rank          = killedPlayer ? 2 : 1;
    nr.revenge       = killedPlayer ? 75 : 45;
    nr.encounters    = 1;
    nr.scars         = 0;
    nr.killsOnPlayer = killedPlayer ? 1 : 0;

    g_rivals.push_back(nr);
    int idx = static_cast<int>(g_rivals.size()) - 1;
    corePushEvent(nr.id, killedPlayer ? "derrotou_jogador" : "rancor", reason);
    saveAll();
    return idx;
}

static void bindLoadedPedAsActiveNemesis(Ped target, int rivalIdx, Ped me, bool isReturn) {
    clearActiveRival();
    RivalProfile& r = g_rivals[rivalIdx];

    g_activeMaxHp = buffRivalPed(target, r);
    equipRivalWeapon(target, weaponForRank(r.category, r.rank));
    if (nativeExists(0xF8453B7B0E991B7Bull)) {
        TASK::TASK_COMBAT_PED(target, me, 0, 0, 16, 0);
    }

    g_activeMarker = mapMarkerAddForEntity(target, VH_MARKER_OBJECTIVE);
    g_activePed = target;
    g_activeRivalIdx = rivalIdx;
    g_activeFleeing = false;
    g_activeFarSinceMs = 0;
    r.encounters += 1;
    g_lastReturnMs = GetTickCount64();

    std::string heading = isReturn
        ? (r.name + " retornou!")
        : (r.name + " virou seu Nemesis!");
    std::string sub = std::string(dynamicTitleForRival(r)) + " | " + r.faction + " (Nv." + std::to_string(r.rank) + ")";
    notify(heading, sub, categoryColor(r.category), 3800, true);
    saveAll();
}

// Tenta vincular um NPC REAL ja carregado na area a um rival existente (ZERO CREATE_PED)
static bool tryOrganicReturn(Ped me, int wanted, ULONGLONG now) {
    if (g_rivals.empty() || ENTITY::DOES_ENTITY_EXIST(g_activePed)) return false;
    if (!nativeExists(0x8173B594DC070A03ull)) return false;

    bool inVeh = isPlayerInVehicle(me);
    float speed = nativeExists(0x5ACC207E04945AEFull) ? ENTITY::GET_ENTITY_SPEED(me) : 0.0f;
    if (inVeh && speed > 8.0f) return false;
    if (!inVeh && speed > 14.0f) return false;

    ULONGLONG cdMs = static_cast<ULONGLONG>(g_cfgReturnCooldownS) * 1000ULL + (inVeh ? 60000ULL : 0ULL);
    if (g_lastReturnMs != 0 && (now - g_lastReturnMs < cdMs)) return false;

    struct { int count; int pad; Entity peds[24]; } nearBuf{};
    nearBuf.count = 24;
    PED::GET_PED_NEARBY_PEDS(me, reinterpret_cast<uint64_t>(&nearBuf), -1);
    int n = (nearBuf.count > 0 && nearBuf.count <= 24) ? nearBuf.count : 24;

    for (int i = 0; i < n; ++i) {
        Ped cand = nearBuf.peds[i];
        if (!ENTITY::DOES_ENTITY_EXIST(cand) || cand == me || ENTITY::IS_ENTITY_DEAD(cand)) continue;
        if (isMissionEntitySafe(cand)) continue;

        uint64_t mk = getEntityModel64(cand);
        int ccat = CAT_STREET;
        std::string cfac;
        classifyPedModel(mk, wanted, ccat, cfac);

        // Policia Nemesis so ativa durante perseguicao (2+ estrelas)
        if (ccat == CAT_POLICE && wanted < 2) continue;

        // Procura rival correspondente no dossie (por modelo ou faccao real)
        int bestIdx = -1;
        for (int r = 0; r < static_cast<int>(g_rivals.size()); ++r) {
            const auto& rv = g_rivals[r];
            if (rv.category != ccat) continue;
            if (ccat == CAT_GANG && rv.faction != cfac) continue;
            if (rv.revenge < 35) continue;
            if (bestIdx < 0 || rv.revenge > g_rivals[bestIdx].revenge) bestIdx = r;
        }
        if (bestIdx >= 0) {
            bindLoadedPedAsActiveNemesis(cand, bestIdx, me, true);
            return true;
        }
    }
    return false;
}

// ============================================================================
// Provocar (T / LT+X) & Acalmar (Y / LT+A) — 100% voluntario
// ============================================================================
static ProvokedNpcState* findProvoked(Ped p) {
    for (auto& s : g_provokedNpcs) {
        if (s.ped == p) return &s;
    }
    return nullptr;
}

static Ped resolveInteractionTarget(Ped me, const Vector3& myPos) {
    Entity aimed = getPlayerAimedPed(me);
    if (ENTITY::DOES_ENTITY_EXIST(aimed)) return aimed;
    if (nativeExists(0x58807E9B3CC54789ull)) {
        Ped nearPed{};
        if (PED::GET_CLOSEST_PED(myPos, 7.0f, TRUE, TRUE, reinterpret_cast<uint64_t>(&nearPed), FALSE, TRUE, -1, 0) &&
            ENTITY::DOES_ENTITY_EXIST(nearPed) && nearPed != me && !ENTITY::IS_ENTITY_DEAD(nearPed)) {
            return nearPed;
        }
    }
    return Ped{};
}

static void handleDefuse(Ped target, ULONGLONG now) {
    if (!ENTITY::DOES_ENTITY_EXIST(target) || ENTITY::IS_ENTITY_DEAD(target) || target == g_activePed) return;
    if (isMissionEntitySafe(target)) return;
    ProvokedNpcState* st = findProvoked(target);
    if (!st || st->anger <= 0) {
        notify("NPC tranquilo", "Sem tensao para acalmar.", leonida::kColHonorGood, 2000, false);
        return;
    }
    st->lastTouchMs = now;
    st->anger = (st->anger > 35) ? (st->anger - 35) : 0;
    if (st->anger == 0) {
        st->calmed = true;
        st->turnedHostile = false;
        if (nativeExists(0xE9500D321E10C3EDull)) TASK::CLEAR_PED_TASKS(target, TRUE, FALSE);
        notify("NPC acalmado", "A tensao baixou.", leonida::kColHonorGood, 2400, false);
    }
}

static void handleProvoke(Ped target, Ped me, int wanted, ULONGLONG now) {
    if (!g_cfgProvokeEnabled) return;
    if (!ENTITY::DOES_ENTITY_EXIST(target) || ENTITY::IS_ENTITY_DEAD(target) || target == g_activePed) return;
    // Nunca interfere com NPCs de missao/golpe da historia nem dentro de interiores/lojas
    if (isMissionEntitySafe(target) || isPlayerInSafeInterior(me)) return;
    ProvokedNpcState* st = findProvoked(target);
    if (!st) {
        if (g_provokedNpcs.size() >= 12) g_provokedNpcs.erase(g_provokedNpcs.begin());
        g_provokedNpcs.push_back(ProvokedNpcState{target, 0, now, now, false, false});
        st = &g_provokedNpcs.back();
    }
    if (st->turnedHostile) return;

    st->calmed = false;
    st->lastTouchMs = now;
    st->anger = clampInt(st->anger + 25, 0, 100);

    if (nativeExists(0xEEACAC53A52DC2BFull)) {
        TASK::TASK_TURN_PED_TO_FACE_ENTITY(target, me, 2500, 0.0f, 0.0f, 0.0f);
    }

    if (st->anger < 100) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "Tensao: %d%% (Y / LT+A para acalmar)", st->anger);
        notify("NPC provocado", buf, leonida::kColHonorBad, 2200, false);
        return;
    }

    st->turnedHostile = true;
    uint64_t mk = getEntityModel64(target);
    int cat = CAT_STREET;
    std::string fac;
    classifyPedModel(mk, wanted, cat, fac);

    int idx = promoteOrUpdateRival(mk, cat, fac, "provocado_ate_hostil", false);
    bindLoadedPedAsActiveNemesis(target, idx, me, false);
}

static void pollGamepad(ULONGLONG now) {
    static ULONGLONG lastPadMs = 0;
    VhPad pad{};
    if (!leonida::readMergedPad(&pad)) return;
    bool ltHeld = (pad.bLeftTrigger > 80);
    WORD pressed = static_cast<WORD>(pad.wButtons & ~g_prevPadButtons);
    g_prevPadButtons = pad.wButtons;
    if (!ltHeld || (now - lastPadMs < 260)) return;
    if (pressed & leonida::kPadX) { g_pendingProvoke = true; lastPadMs = now; }
    else if (pressed & leonida::kPadA) { g_pendingDefuse = true; lastPadMs = now; }
}

// ============================================================================
// Memory Decay (Esquecimento Gradual via relogio do jogo) & Tregua
// ============================================================================
static void tickMemoryDecay(ULONGLONG now) {
    if (g_rivals.empty()) return;
    int elapsedHrs = 0;
    if (nativeExists(0x3ABB7F5A20D02869ull) && nativeExists(0x3D4E6E6637D30DF7ull)) {
        int curTotal = CLOCK::GET_CLOCK_DAY_OF_MONTH() * 24 + CLOCK::GET_CLOCK_HOURS();
        if (g_lastDecayClockHr < 0) {
            g_lastDecayClockHr = curTotal;
            g_lastDecayRealMs = now;
            return;
        }
        int diff = curTotal - g_lastDecayClockHr;
        if (diff < 0) diff += 30 * 24;
        if (diff >= g_cfgMemoryDecayHours) {
            elapsedHrs = diff;
            g_lastDecayClockHr = curTotal;
            g_lastDecayRealMs = now;
        }
    }
    ULONGLONG fallbackMs = static_cast<ULONGLONG>(g_cfgMemoryDecayHours) * 120000ULL;
    if (elapsedHrs == 0 && g_lastDecayRealMs > 0 && (now - g_lastDecayRealMs >= fallbackMs)) {
        elapsedHrs = g_cfgMemoryDecayHours;
        g_lastDecayRealMs = now;
    }
    if (elapsedHrs <= 0) return;

    bool changed = false;
    for (int i = 0; i < static_cast<int>(g_rivals.size()); ++i) {
        if (i == g_activeRivalIdx) continue;
        if (g_rivals[i].revenge > 10) {
            g_rivals[i].revenge = clampInt(g_rivals[i].revenge - 8, 10, 100);
            changed = true;
        }
    }
    if (changed) saveAll();
}

static void performTruce() {
    clearActiveRival();
    for (auto& r : g_rivals) {
        r.revenge = clampInt(r.revenge - 30, 10, 100);
    }
    saveAll(true);
    notify("Tregua aplicada", "Rancor dos seus Nemesis foi reduzido.", leonida::kColHonorGood, 3200, true);
}

static void resetDossier() {
    clearActiveRival();
    g_rivals.clear();
    g_provokedNpcs.clear();
    g_nextRivalId = 100;
    g_confirmReset = false;
    saveAll(true);
    notify("Dossie resetado", "Memoria de Nemesis limpa.", leonida::kColHonorGood, 3000, true);
}

// ============================================================================
// Loop Principal de Mundo (60 FPS input/HUD + 350ms tick de logica)
// ============================================================================
static void tickWorld() {
    Ped me = PLAYER::PLAYER_PED_ID();
    bool playerDead = (ENTITY::IS_ENTITY_DEAD(me) != FALSE);
    int wanted = PLAYER::GET_PLAYER_WANTED_LEVEL(me);
    Vector3 myPos = ENTITY::GET_ENTITY_COORDS(me, TRUE);
    ULONGLONG now = GetTickCount64();

    // 1. Input rapido (60+ FPS)
    if (!playerDead && !g_menuOpen) {
        pollGamepad(now);
        if (g_pendingDefuse) {
            g_pendingDefuse = false;
            handleDefuse(resolveInteractionTarget(me, myPos), now);
        } else if (g_pendingProvoke) {
            g_pendingProvoke = false;
            handleProvoke(resolveInteractionTarget(me, myPos), me, wanted, now);
        }
    }

    // 2. Tick de logica desacoplado (padrao 350ms)
    if (now - g_lastLogicTickMs < static_cast<ULONGLONG>(g_cfgLogicTickMs)) return;
    g_lastLogicTickMs = now;

    // Esfriamento de NPCs provocados
    for (size_t i = 0; i < g_provokedNpcs.size(); ) {
        auto& s = g_provokedNpcs[i];
        if (!ENTITY::DOES_ENTITY_EXIST(s.ped) || ENTITY::IS_ENTITY_DEAD(s.ped) || (now - s.lastTouchMs > 90000)) {
            g_provokedNpcs.erase(g_provokedNpcs.begin() + i);
            continue;
        }
        if (!s.turnedHostile && s.anger > 0 && (now - s.lastTouchMs >= 6000) && (now - s.lastDecayMs >= 6000)) {
            s.lastDecayMs = now;
            s.anger = (s.anger > 8) ? (s.anger - 8) : 0;
        }
        ++i;
    }

    tickMemoryDecay(now);

    // 3. Jogador morreu -> promove o Nemesis ativo ou o agressor observado
    if (playerDead && !g_playerWasDead) {
        g_playerWasDead = true;
        if (g_activeRivalIdx >= 0 && g_activeRivalIdx < static_cast<int>(g_rivals.size())) {
            auto& r = g_rivals[g_activeRivalIdx];
            r.killsOnPlayer += 1;
            r.rank = (r.rank < 4) ? (r.rank + 1) : 4;
            r.revenge = clampInt(r.revenge + 20, 10, 100);
            corePushEvent(r.id, "derrotou_jogador", "jogador_abatido");
            saveAll();
            notify(r.name + " subiu de nivel!",
                   std::string(dynamicTitleForRival(r)) + " | Nv." + std::to_string(r.rank),
                   leonida::kColNemesisHostile, 3800, true);
        } else if (g_watchedModelKey != 0) {
            int idx = promoteOrUpdateRival(g_watchedModelKey, g_watchedCategory, g_watchedFaction, "derrotou_jogador", true);
            const auto& r = g_rivals[idx];
            notify("Novo Nemesis: " + r.name,
                   std::string(dynamicTitleForRival(r)) + " | " + r.faction,
                   categoryColor(r.category), 3800, true);
            g_watchedModelKey = 0;
            g_watchedPed = Ped{};
        }
        clearActiveRival();
        return;
    }
    if (!playerDead && g_playerWasDead) {
        g_playerWasDead = false;
    }

    // 4. Monitoramento do Nemesis ativo
    if (ENTITY::DOES_ENTITY_EXIST(g_activePed) && g_activeRivalIdx >= 0 &&
        g_activeRivalIdx < static_cast<int>(g_rivals.size())) {
        auto& r = g_rivals[g_activeRivalIdx];

        if (ENTITY::IS_ENTITY_DEAD(g_activePed)) {
            r.scars += 1;
            r.revenge = clampInt(r.revenge + 10, 10, 100);
            corePushEvent(r.id, "dano_grave", "derrotado_pelo_jogador");
            saveAll();
            notify(r.name + " derrotado!",
                   std::string(dynamicTitleForRival(r)) + " | Cicatrizes: " + std::to_string(r.scars),
                   leonida::kColHonorGood, 3600, true);
            clearActiveRival();
            return;
        }

        // Despawn limpo se ficar > 155m por mais de 10s
        Vector3 rPos = ENTITY::GET_ENTITY_COORDS(g_activePed, TRUE);
        float dx = rPos.x - myPos.x, dy = rPos.y - myPos.y;
        if (dx * dx + dy * dy > 155.0f * 155.0f) {
            if (g_activeFarSinceMs == 0) g_activeFarSinceMs = now;
            else if (now - g_activeFarSinceMs >= 10000) {
                clearActiveRival();
                return;
            }
        } else {
            g_activeFarSinceMs = 0;
        }

        // Moral: Covardes fogem com vida < 35%
        if (!g_activeFleeing && r.temperament == TEMP_COWARD &&
            nativeExists(0x158C3F087DC97878ull) && nativeExists(0x9202831602BAE8A5ull)) {
            int hp = ENTITY::GET_ENTITY_HEALTH(g_activePed);
            if (hp > 0 && hp < (g_activeMaxHp * 35 / 100)) {
                g_activeFleeing = true;
                TASK::TASK_FLEE_PED(g_activePed, me, 0, -1);
                notify(r.name + " esta fugindo!", "Moral quebrada — ele vai lembrar disso.",
                       leonida::kColHonorBad, 3200, true);
            }
        }
        return;
    }

    // 5. Observa combate real contra NPCs do mundo (ignora NPCs de missao/golpe para nunca quebrar a historia)
    if (!playerDead && nativeExists(0x58807E9B3CC54789ull) && nativeExists(0x705FE49B8DEFB065ull)) {
        Ped nearPed{};
        if (PED::GET_CLOSEST_PED(myPos, 18.0f, TRUE, TRUE, reinterpret_cast<uint64_t>(&nearPed), FALSE, TRUE, -1, 0) &&
            ENTITY::DOES_ENTITY_EXIST(nearPed) && nearPed != me && !isMissionEntitySafe(nearPed)) {
            bool damagedByMe = (ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(nearPed, me, TRUE) != FALSE);
            bool damagedMe   = (ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(me, nearPed, TRUE) != FALSE);
            if (damagedByMe || damagedMe) {
                uint64_t mk = getEntityModel64(nearPed);
                int cat = CAT_STREET;
                std::string fac;
                classifyPedModel(mk, wanted, cat, fac);
                g_watchedPed = nearPed;
                g_watchedModelKey = mk;
                g_watchedCategory = cat;
                g_watchedFaction = fac;

                // Se feriu o NPC e ele ainda esta vivo, promove diretamente em combate
                if (damagedByMe && !ENTITY::IS_ENTITY_DEAD(nearPed) && !ENTITY::DOES_ENTITY_EXIST(g_activePed)) {
                    int idx = promoteOrUpdateRival(mk, cat, fac, "sobreviveu_combate", false);
                    bindLoadedPedAsActiveNemesis(nearPed, idx, me, false);
                    return;
                }
            }
        }
    }

    // 6. Retorno organico (somente fora de interiores, fora da agua, usando NPC real carregado)
    bool inWater = nativeExists(0x53BB98DC221A3EDAull) && (ENTITY::IS_ENTITY_IN_WATER(me) != FALSE);
    if (!playerDead && !inWater && !isPlayerInSafeInterior(me)) {
        tryOrganicReturn(me, wanted, now);
    }
}

// ============================================================================
// HUD Minimalista estilo GTA VI + Dossie F8
// ============================================================================
static void drawNameCard() {
    if (!g_cfgNameCard || g_menuOpen) return;
    Ped me = PLAYER::PLAYER_PED_ID();
    if (ENTITY::IS_ENTITY_DEAD(me)) return;
    Entity aimed = getPlayerAimedPed(me);
    if (!ENTITY::DOES_ENTITY_EXIST(aimed)) return;

    const RivalProfile* known = nullptr;
    if (aimed == g_activePed && g_activeRivalIdx >= 0 && g_activeRivalIdx < static_cast<int>(g_rivals.size())) {
        known = &g_rivals[g_activeRivalIdx];
    }
    ProvokedNpcState* pst = findProvoked(aimed);
    if (!known && (!pst || pst->anger <= 0)) return;

    const float cw = 0.235f, ch = 0.048f;
    const float cx = (1.0f - cw) * 0.5f, cy = 0.022f;
    uint32_t accent = known ? categoryColor(known->category) : leonida::kColHonorBad;

    drawRect(cx, cy, cw, ch, 0x0B0E14CC);
    drawRect(cx, cy + 0.004f, 0.0026f, ch - 0.008f, accent);

    if (known) {
        std::string title = known->name + " - " + dynamicTitleForRival(*known);
        int hp = nativeExists(0x158C3F087DC97878ull) ? ENTITY::GET_ENTITY_HEALTH(aimed) : 100;
        char sub[128];
        std::snprintf(sub, sizeof(sub), "%s | %s | HP:%d | Rancor:%d%s",
                      known->faction.c_str(), temperamentLabel(known->temperament),
                      hp, known->revenge, g_activeFleeing ? " | FUGINDO" : "");
        drawTextFont(title.c_str(), cx + 0.009f, cy + 0.006f, 0.0135f, 0xF8FAFCFF, 0, 0);
        drawTextFont(sub,           cx + 0.009f, cy + 0.025f, 0.0112f, 0xCBD5E1EB, 0, 0);
    } else if (pst) {
        char sub[96];
        std::snprintf(sub, sizeof(sub), "Tensao: %d%% | T: Provocar | Y: Acalmar", pst->anger);
        drawTextFont("NPC de Leonida", cx + 0.009f, cy + 0.006f, 0.0135f, 0xF8FAFCFF, 0, 0);
        drawTextFont(sub,              cx + 0.009f, cy + 0.025f, 0.0112f, 0xCBD5E1EB, 0, 0);
    }
}

static void drawHudAndDossier() {
    if (!g_signatureValid) return;

    g_popups.draw();
    drawNameCard();

    // Banner compacto do Nemesis ativo (canto superior direito)
    if (ENTITY::DOES_ENTITY_EXIST(g_activePed) && g_activeRivalIdx >= 0 &&
        g_activeRivalIdx < static_cast<int>(g_rivals.size())) {
        const auto& r = g_rivals[g_activeRivalIdx];
        const float bw = 0.250f, bh = 0.048f;
        const float bx = 1.0f - bw - 0.014f, by = 0.018f;
        drawRect(bx, by, bw, bh, 0x0B0E14CC);
        drawRect(bx, by + 0.004f, 0.0026f, bh - 0.008f, categoryColor(r.category));

        char l1[128], l2[128];
        std::snprintf(l1, sizeof(l1), "%s: %s (%s)%s",
                      categoryLabel(r.category), r.name.c_str(), dynamicTitleForRival(r),
                      g_activeFleeing ? " [FUGINDO]" : "");
        std::snprintf(l2, sizeof(l2), "%s | Nv.%d | %s | R:%d",
                      r.faction.c_str(), r.rank, temperamentLabel(r.temperament), r.revenge);
        drawTextFont(l1, bx + 0.009f, by + 0.006f, 0.0130f, 0xF8FAFCFF, 0, 0);
        drawTextFont(l2, bx + 0.009f, by + 0.025f, 0.0112f, 0xCBD5E1EB, 0, 0);
    }

    if (!g_menuOpen) return;

    const float x = 0.020f, y = 0.14f, w = 0.285f, headerH = 0.046f, rowH = 0.032f;

    if (g_showingRoster) {
        int rows = g_rivals.empty() ? 1 : static_cast<int>(g_rivals.size());
        float totalH = headerH + rows * rowH + 0.034f;
        drawRect(x, y, w, totalH, 0x0B0E14E6);
        drawRect(x, y, w, headerH, 0x1E293BFF);
        drawTextFont("DOSSIE DE NEMESIS", x + 0.010f, y + 0.007f, 0.0150f, 0xF8FAFCFF, 0, 0);
        char sub[64];
        std::snprintf(sub, sizeof(sub), "%d / %d rivais ativos", static_cast<int>(g_rivals.size()), g_cfgMaxNemeses);
        drawTextFont(sub, x + 0.010f, y + 0.026f, 0.0115f, 0x94A3B8FF, 0, 0);

        if (g_rivals.empty()) {
            drawTextFont("Nenhum Nemesis ainda. Jogue naturalmente!", x + 0.010f, y + headerH + 0.008f, 0.0125f, 0xCBD5E1FF, 0, 0);
        } else {
            for (int i = 0; i < static_cast<int>(g_rivals.size()); ++i) {
                const auto& r = g_rivals[i];
                float ry = y + headerH + 0.006f + i * rowH;
                char row[140];
                std::snprintf(row, sizeof(row), "[%s] %s - %s (Nv.%d | R:%d)",
                              categoryLabel(r.category), r.name.c_str(), dynamicTitleForRival(r), r.rank, r.revenge);
                drawTextFont(row, x + 0.010f, ry, 0.0122f, categoryColor(r.category), 0, 0);
            }
        }
        drawTextFont("Backspace / Esc: Voltar", x + 0.010f, y + totalH - 0.022f, 0.0110f, 0x94A3B8FF, 0, 0);
        return;
    }

    static constexpr int kItems = 4;
    std::string items[kItems];
    items[0] = "Ver Dossie de Nemesis (" + std::to_string(g_rivals.size()) + "/" + std::to_string(g_cfgMaxNemeses) + ")";
    items[1] = "Tregua / Esfriar Rancor";
    items[2] = "Recarregar nemesis_config.ini";
    items[3] = g_confirmReset ? "CONFIRMAR RESET? (Aperte Enter)" : "Resetar Dossie";

    float totalH = headerH + kItems * rowH + 0.036f;
    drawRect(x, y, w, totalH, 0x0B0E14E6);
    drawRect(x, y, w, headerH, 0x7F1D1DFF);
    drawTextFont(kAuthorFull, x + 0.010f, y + 0.008f, 0.0148f, 0xFFFFFFFF, 0, 0);
    drawTextFont("T/LT+X: Provocar  |  Y/LT+A: Acalmar", x + 0.010f, y + 0.027f, 0.0110f, 0xFCA5A5FF, 0, 0);

    for (int i = 0; i < kItems; ++i) {
        float ry = y + headerH + 0.006f + i * rowH;
        if (i == g_selected) {
            drawRect(x + 0.005f, ry - 0.002f, w - 0.010f, rowH - 0.003f,
                     (i == 3 && g_confirmReset) ? 0xB91C1CFF : 0xDC2626FF);
        }
        drawTextFont(items[i].c_str(), x + 0.012f, ry + 0.004f, 0.0132f,
                     (i == g_selected) ? 0xFFFFFFFF : 0xE2E8F0FF, 0, 0);
    }
    drawTextFont("Setas: Navegar | Enter: OK | F8: Fechar", x + 0.010f, y + totalH - 0.022f, 0.0108f, 0x94A3B8FF, 0, 0);
}

// ============================================================================
// Teclado, Unload e Entrypoint ViceHook
// ============================================================================
static void onKey(DWORD key, WORD, BYTE, BOOL isExtended, BOOL, BOOL isUpNow) {
    (void)isExtended;
    if (isUpNow || !g_signatureValid) return;

    if (static_cast<int>(key) == g_cfgMenuKeyVk) {
        g_menuOpen = !g_menuOpen;
        g_showingRoster = false;
        g_confirmReset = false;
        return;
    }

    if (!g_menuOpen) {
        if (key == 0x54) g_pendingProvoke = true; // T
        else if (key == 0x59) g_pendingDefuse = true; // Y
        return;
    }

    if (g_showingRoster) {
        if (key == VK_BACK || key == VK_ESCAPE) g_showingRoster = false;
        return;
    }

    if (key == VK_UP) {
        g_selected = (g_selected + 3) % 4;
        g_confirmReset = false;
    } else if (key == VK_DOWN) {
        g_selected = (g_selected + 1) % 4;
        g_confirmReset = false;
    } else if (key == VK_BACK || key == VK_ESCAPE) {
        g_menuOpen = false;
        g_confirmReset = false;
    } else if (key == VK_RETURN) {
        g_pendingAction = g_selected;
    }
}

static void onUnload() {
    clearActiveRival();
    saveAll(true);
    if (g_core.engine && g_core.shutdown) {
        g_core.shutdown(g_core.engine);
        g_core.engine = nullptr;
    }
    if (g_core.dll) {
        FreeLibrary(g_core.dll);
        g_core.dll = nullptr;
    }
}

static void scriptMain() {
    g_signatureValid = verifyAuthorIntegrity();
    if (!g_signatureValid) {
        logLine("[NemesisMod] Falha na verificacao de assinatura (by LucVoid).");
        for (;;) WAIT(1000);
    }

    bool coreOk = loadNemesisCore();
    ULONGLONG bootNow = GetTickCount64();
    g_lastReturnMs = bootNow;
    g_lastDecayRealMs = bootNow;

    if (!coreOk) {
        notify("nemesis_core.dll nao carregada", "Verifique se nemesis_core.dll esta na pasta mods.",
               leonida::kColNemesisHostile, 3800, true);
    }

    for (;;) {
        if (g_pendingAction >= 0) {
            int act = g_pendingAction;
            g_pendingAction = -1;
            switch (act) {
                case 0: g_showingRoster = true; break;
                case 1: performTruce(); break;
                case 2: loadIni(false); break;
                case 3:
                    if (!g_confirmReset) {
                        g_confirmReset = true;
                        notify("Confirmar Reset", "Aperte Enter novamente para limpar o dossie.",
                               leonida::kColHonorBad, 2800, true);
                    } else {
                        resetDossier();
                    }
                    break;
                default: break;
            }
        }

        tickWorld();
        drawHudAndDossier();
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
        unloadHandlerRegister(mod, onUnload);
    } else if (reason == DLL_PROCESS_DETACH) {
        keyboardHandlerUnregister(onKey);
        scriptUnregister(mod);
    }
    return TRUE;
}
