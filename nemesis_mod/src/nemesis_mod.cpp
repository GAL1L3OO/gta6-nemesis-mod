// Leonida Nemesis v1.0 - Living Leonida Modpack for GTA VI (by LucVoid)
// ViceHook .asi (C++17) + nemesis_core.dll (Rust C-ABI)
// Recursos v1.0:
// - Popups nativos estilo GTA VI (leonida_ui.h) + Codigo de Cores Living Leonida
// - Curva suave de hostilidade (T/LT+X +10%, mira +3%/3.5s, dano +18%, esfriamento -6%/6s)
// - Honra / Reputacao estilo RDR2 (-100..+100) + Memoria gradual por NPC
// - Civis e Lojistas chamam a policia (1 estrela) e fogem quando voce mata demais; lojistas hostis bloqueiam compras
// - Amizade seletiva (Policia e Lojistas): aliados marcados em azul defendem voce de agressores na rua
// - Pool organico de NPCs carregados (GET_PED_NEARBY_PEDS) + Policia vinculada por nivel de procurado (estrelas + 1)
// - Assinatura LucVoid + VERSIONINFO 1.0.0.0 + verificacao FNV-1a anti-hex-edit
#include "natives.h"
#include "nemesis_api.h"
#include "leonida_ui.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {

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
        return dll && engine && push_event_json && next_encounter_json && save && free_string && shutdown;
    }
};

enum RivalCategory : int {
    CAT_POLICE     = 0,
    CAT_GANG       = 1,
    CAT_SHOP       = 2,
    CAT_STREET     = 3,
    CAT_ILLEGAL_OP = 4,
    CAT_MISSION    = 5
};

enum GangTerritory : int {
    TERR_VICE_BEACH    = 0, // Italian Mafia   (Leste: x >= 1000)
    TERR_DOWNTOWN      = 1, // Kingfishers     (Centro)
    TERR_KEYS          = 2, // San4San         (Sul: y < -2200)
    TERR_GRASSRIVERS   = 3, // Polilla Negra   (Norte: y > 2400)
    TERR_PORT_GELLHORN = 4  // M7 Mara         (Oeste: x < -1500)
};

enum Temperament : int {
    TEMP_AGGRESSIVE = 0, // Nunca foge, +HP extra
    TEMP_COLD       = 1, // Calculista, traz escolta mais cedo
    TEMP_COWARD     = 2, // Foge com vida < 35% e guarda rancor
    TEMP_LOYAL      = 3  // Se cair, enfurece aliados da mesma faccao
};

enum MenuView : int {
    VIEW_MAIN     = 0,
    VIEW_ROSTER   = 1,
    VIEW_FEED     = 2,
    VIEW_SETTINGS = 3
};

struct RivalProfile {
    uint64_t id = 0;
    int category = CAT_GANG;
    int territory = TERR_DOWNTOWN;
    int temperament = TEMP_AGGRESSIVE;
    std::string name;
    std::string faction;
    uint64_t modelKey = 0;
    uint32_t weaponKey = 0x63701876u;
    int rank = 1;
    int revenge = 25;
    int encounters = 0;
    int scars = 0;
    int killsOnPlayer = 0;
};

// Armas reais do GTA VI
static constexpr uint32_t kWeaponPistol  = 0x63701876u; // Duke 1922 Pistol
static constexpr uint32_t kWeaponSmg     = 0x5EA6E528u; // BZI Vatra SMG
static constexpr uint32_t kWeaponShotgun = 0x62315124u; // Kozlov KVGA-12 Shotgun
static constexpr uint32_t kWeaponRifle   = 0x298D4E30u; // Duke 556 Assault Rifle

// Policia & SWAT
static constexpr uint64_t kModelCopMale       = 0x905A787467808668ull;
static constexpr uint64_t kModelCopFemale     = 0xD7514B926F90F07Dull;
static constexpr uint64_t kModelCopBike       = 0xB16CFC6294DBBBDCull;
static constexpr uint64_t kModelDirtyCop0     = 0x38F72C4759165F35ull;
static constexpr uint64_t kModelDirtyCop1     = 0xA818DEF90575E389ull;
static constexpr uint64_t kModelSwatLight     = 0xF3DE794C9BFD8990ull;
static constexpr uint64_t kModelSwatHeavy     = 0xE30935864A8FDB5Aull;

// Gangues Territoriais & Operacoes Ilegais
static constexpr uint64_t kModelMafia0        = 0x60EF4825CE79BDFEull;
static constexpr uint64_t kModelMafia1        = 0xB8728E14ED8561C8ull;
static constexpr uint64_t kModelMafia2        = 0x89EA2441B3E2733Eull;
static constexpr uint64_t kModelKingfishersL  = 0x259B29E87849AFEEull;
static constexpr uint64_t kModelKingfishers0  = 0xC6781EFA67D2DAE7ull;
static constexpr uint64_t kModelKingfishersG  = 0x9BF5447492AEEFE2ull;
static constexpr uint64_t kModelM7MaraL       = 0x3A9068264B217056ull;
static constexpr uint64_t kModelM7Mara0       = 0x738D7DEA1347CCC9ull;
static constexpr uint64_t kModelM7Mara1       = 0x704825B738D59AD6ull;
static constexpr uint64_t kModelM7MaraG       = 0x6EE1534010E24B98ull;
static constexpr uint64_t kModelPolillaL      = 0x7905F33CCFC2E4E3ull;
static constexpr uint64_t kModelPolilla0      = 0xB71CA950F8EADFE5ull;
static constexpr uint64_t kModelPolilla1      = 0x99AAB817C549B47Eull;
static constexpr uint64_t kModelPolilla2      = 0xA7612A347C55134Dull;
static constexpr uint64_t kModelPolillaG      = 0xE3A74C7B8720055Eull;
static constexpr uint64_t kModelSan4SanL      = 0xAC15C475079DB8C2ull;
static constexpr uint64_t kModelSan4San0      = 0xBC50B64D025B33B9ull;
static constexpr uint64_t kModelSan4SanCooks  = 0x9F0F8592F1316C90ull;
static constexpr uint64_t kModelSan4SanG      = 0xB878414F80DF5B42ull;
static constexpr uint64_t kModelSan4SanF      = 0x339426C6C267F239ull;

// Operacoes Ilegais especificas
static constexpr uint64_t kModelKolt0         = 0xBC9FF63ECE77DB3Cull;
static constexpr uint64_t kModelKoltG         = 0x575AB5E9B00466E4ull;
static constexpr uint64_t kModelKoltL         = 0x28A737E2064ED4DCull;
static constexpr uint64_t kModelGuardia0      = 0x3A978560BD62CDE3ull;
static constexpr uint64_t kModelGuardiaG      = 0x47A40FB31D871395ull;
static constexpr uint64_t kModelGuardiaL      = 0xAD1E45F84BBCB6C0ull;
static constexpr uint64_t kModelCashCity      = 0x724ABB11BF7F968Full;
static constexpr uint64_t kModelFap0          = 0xDB2B16EA614DF668ull;
static constexpr uint64_t kModelFap1          = 0x206AF37D527CB3E0ull;
static constexpr uint64_t kModelFap2          = 0x344FA2B9A6AEA164ull;
static constexpr uint64_t kModelFinalChap0    = 0xF409F72CEE49EDE6ull;
static constexpr uint64_t kModelFinalChapG    = 0x760B47539CCB62EFull;
static constexpr uint64_t kModelFinalChapL    = 0x82CE64EDB982F29Bull;
static constexpr uint64_t kModelCartel        = 0x052C28DD4E645BE0ull;
static constexpr uint64_t kModelCmpCcart0     = 0xE530E201D561E896ull;
static constexpr uint64_t kModelCmpCcartG     = 0x708B2157705DF8BCull;
static constexpr uint64_t kModelCmpChop0      = 0x24EBDE8C8D81E063ull;
static constexpr uint64_t kModelCmpChopG      = 0x0E84B9588F32D6CFull;
static constexpr uint64_t kModelCmpCmush0     = 0x932B9BE7DE2F92F8ull;
static constexpr uint64_t kModelCmpCmushG     = 0xE3A6DDD7804AD39Dull;
static constexpr uint64_t kModelCmpDrgkpG     = 0xBEBFDB72998D5E23ull;
static constexpr uint64_t kModelCmpEctsy0     = 0xAC60C214EDB55AB7ull;
static constexpr uint64_t kModelCmpGrlab0     = 0x604BDCAD272422B4ull;
static constexpr uint64_t kModelCmpIndwg0     = 0x8B26CEBE69D22564ull;
static constexpr uint64_t kModelCmpIndwgG     = 0x0C97856545CC05F1ull;
static constexpr uint64_t kModelCmpNarbr0     = 0x7A0C70B1A3894E98ull;
static constexpr uint64_t kModelCmpWpnex0     = 0x68DB25F75050B20Cull;
static constexpr uint64_t kModelCmpWpnexG     = 0x78887FE89F963AE0ull;
static constexpr uint64_t kModelFroBarbw      = 0xE018217AD4C1AF4Full;
static constexpr uint64_t kModelFroCigar      = 0x412877577E3D366Full;
static constexpr uint64_t kModelFroExotc      = 0xFB846FF0C0C37648ull;
static constexpr uint64_t kModelFroGasme      = 0x21976FDE3AD55F1Dull;

// NPCs de Missoes / Historia
static constexpr uint64_t kModelCsDirtyCop1   = 0xDFD6736EAE43BE37ull;
static constexpr uint64_t kModelCsDirtyCop2   = 0x1BEA588ACACF75ADull;
static constexpr uint64_t kModelCsRacer1      = 0xBA9458B2C1AD3E81ull;
static constexpr uint64_t kModelCsRacer2      = 0x6811406FFB4ED77Eull;
static constexpr uint64_t kModelCsS4sArt1     = 0x9745BC8892786254ull;
static constexpr uint64_t kModelCsTomasC0     = 0x372F027E73771625ull;
static constexpr uint64_t kModelMissionAble   = 0x65DEA5D335DBF7C4ull;

// Lojas, Comercio & Seguranca Privada
static constexpr uint64_t kModelAmmuCity      = 0x4FA07D230E619966ull;
static constexpr uint64_t kModelAmmuRural     = 0x76B312E007E2F9A3ull;
static constexpr uint64_t kModelGasStation    = 0x8E717F7A58C010DDull;
static constexpr uint64_t kModelPawnShop      = 0xA6FCB79C76D2293Dull;
static constexpr uint64_t kModelClothingShop  = 0xCF4C4762DD48829Dull;
static constexpr uint64_t kModelJewelryShop   = 0xE634C959A2AA58D7ull;
static constexpr uint64_t kModelBurgerShot    = 0xA88970ABD6230A33ull;
static constexpr uint64_t kModelBankTeller    = 0xD8FDA990E6DBF97Aull;
static constexpr uint64_t kModelBouncerHigh   = 0xF63449A8E51DB6A3ull;
static constexpr uint64_t kModelPrivSecHigh   = 0x416BE529F9324D33ull;
static constexpr uint64_t kModelPentSec       = 0x0CF7D6E42B585A9Full;

// Civis / Rua Aleatorios
static constexpr uint64_t kModelStreetCrimC   = 0xF469F100A0C99134ull;
static constexpr uint64_t kModelStreetCrimR   = 0xCFEB96B30B150631ull;
static constexpr uint64_t kModelCorporate     = 0x37E46824DE0001A9ull;
static constexpr uint64_t kModelTourist       = 0x96826311FB061B98ull;
static constexpr uint64_t kModelDaywear       = 0x1DAA0FB76A94FC2Cull;
static constexpr uint64_t kModelMechanic      = 0x203B84A16BA6BC77ull;
static constexpr uint64_t kModelBarStaff      = 0x87E77BD9C80374F1ull;

static const char* kCopNames[] = {
    "Oficial Ramirez", "Sargento Vance", "Detetive Morales",
    "Tenente Kovacs", "Capitao Briggs", "Agente Cortez"
};
static const char* kGangNames[] = {
    "Salvadore Cruz", "Victor Navarro", "Diego Mendoza",
    "Rafael Soto", "Hector Duarte", "Bruno Castelo"
};
static const char* kShopNames[] = {
    "Gerente Marcus", "Dono da Loja Ray", "Seguranca Cole",
    "Chefe Gus", "Atendente Ortiz", "Guarda Steele"
};
static const char* kStreetNames[] = {
    "Tommy da Rua", "Lukas Justiceiro", "Ricky Motoboy",
    "Dante da Praia", "Vini Mecanico", "Mateo Vingador"
};
static const char* kIllegalOpNames[] = {
    "Kolt Jr.", "Irmao Guardia", "Lil Yung PTT",
    "Capataz do Lab", "Chefe do Desmanche", "Contrabandista Rico"
};
static const char* kMissionNames[] = {
    "Tira Corrupto Vance", "Sobrevivente da Missao", "Mercenario Able",
    "Corredor Fantasma", "Capanga da Historia", "Alvo Vingativo"
};

static std::vector<RivalProfile> g_rivals;
static std::vector<std::string>  g_newsFeed;
static uint64_t g_nextRivalId = 100;

// Contadores crescentes de abates por faccao / categoria
static int g_killsPolice = 0;
static int g_killsGangs[5] = {0, 0, 0, 0, 0};
static int g_killsShop = 0;
static int g_killsStreet = 0;
static int g_killsIllegalOp = 0;
static int g_killsMission = 0;

// Idiomas suportados (troca instantanea no menu F8 -> Configuracoes)
enum LangId : int {
    LANG_PT = 0,
    LANG_EN = 1,
    LANG_ES = 2,
    LANG_FR = 3,
    LANG_DE = 4,
    LANG_COUNT = 5
};

// Configuracoes Modulares + Presets (COMPLETO / LEVE) + Idioma + INI (v1.0)
static int  g_cfgLanguage        = LANG_PT;
static bool g_cfgPresetFull      = true;
static bool g_cfgNameCard        = true;
static bool g_cfgAutoAmbushes    = true;
static bool g_cfgPoliceNemesis   = true;
static bool g_cfgOpsAndMissions  = true;
static bool g_cfgShopsAndStreet  = true;
static bool g_cfgCombatMorale    = true;

// Fase 1-3 (nemesis_config.ini)
static int  g_cfgLogicTickMs      = 350;
static int  g_cfgAmbushCooldownS  = 180;
static int  g_cfgMemoryDecayHours = 6;
static int  g_cfgMaxActiveNemeses = 5;
static int  g_cfgNotifyLevel      = 1;     // 0=Silencioso, 1=Eventos Principais, 2=Completo
static bool g_cfgLivingLegend     = true;
static bool g_cfgInteriorSafety   = true;
static bool g_cfgProvokeEnabled   = true;
static int  g_cfgCallWindowMs     = 3500;
static std::string g_iniPath;

static const char* tr(const char* pt, const char* en, const char* es, const char* fr, const char* de) {
    switch (g_cfgLanguage) {
        case LANG_EN: return en;
        case LANG_ES: return es;
        case LANG_FR: return fr;
        case LANG_DE: return de;
        default:      return pt;
    }
}

static const char* languageName(int lang) {
    switch (lang) {
        case LANG_EN: return "English (US)";
        case LANG_ES: return "Espanol";
        case LANG_FR: return "Francais";
        case LANG_DE: return "Deutsch";
        default:      return "Portugues (BR)";
    }
}

static HMODULE g_selfModule = nullptr;
static CoreApi g_core{};
static std::string g_statePath;
static std::string g_rosterPath;
static std::mutex g_ioMutex;

static constexpr int kMaxIllegalOpRivals = 3;

// PRNG leve (xorshift64) para spawn aleatorio organico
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

// Provocacao & Amenizacao de NPCs (sem marcador no mapa ate atingir HOSTIL = 100)
struct ProvokedNpcState {
    Ped ped{};
    int anger = 0;
    ULONGLONG lastTouchMs = 0;
    ULONGLONG lastDecayMs = 0;
    bool turnedHostile = false;
    bool calmed = false;
};
static std::vector<ProvokedNpcState> g_provokedNpcs;
static bool      g_pendingProvoke = false;
static bool      g_pendingDefuse  = false;
static ULONGLONG g_lastAimProvokeMs = 0;
static ULONGLONG g_lastManualProvokeMs = 0;
static Ped       g_lastCountedKoPed{};
static ULONGLONG g_lastCountedKoMs = 0;
static ULONGLONG g_nextAmbushJitterMs = 0;

// Fase 1-3: Tick de logica desacoplado, Relogio de Esquecimento, Chamada Policial Interrompivel e Despawn Inteligente
static ULONGLONG g_lastLogicTickMs = 0;
static int       g_lastDecayClockHours = -1;
static ULONGLONG g_lastDecayRealMs = 0;
static ULONGLONG g_activeFarSinceMs = 0;

struct PendingPoliceCall {
    Ped         caller{};
    int         category = CAT_STREET;
    std::string facHint;
    ULONGLONG   triggerAtMs = 0;
};
static std::vector<PendingPoliceCall> g_pendingPoliceCalls;

// Living Leonida v1.0: Popups nativos, Honra (RDR2), Amizade Seletiva, Lojistas Hostis e Policia Vinculada
static leonida::NativePopupQueue g_popups;
static int       g_honor = 0; // -100 (Fora-da-Lei) .. +100 (Honrado)
static ULONGLONG g_honorHudUntilMs = 0;
static std::string g_honorPath;

struct AllyNpc {
    Ped       ped{};
    uint64_t  modelKey = 0;
    int       category = CAT_POLICE; // Somente CAT_POLICE ou CAT_SHOP
    int       friendship = 0;        // 0..100 (>= 60 = Aliado com bolinha azul)
    int       markerId = -1;
    ULONGLONG lastAssistMs = 0;
};
static std::vector<AllyNpc>  g_allies;
static std::vector<uint64_t> g_bannedShopModels;
static std::vector<Ped>      g_linkedChaseCops;
static ULONGLONG             g_lastPoliceLinkScanMs = 0;
static ULONGLONG             g_lastShopBanWarnMs = 0;
static ULONGLONG             g_lastAllyAssistScanMs = 0;

static void pushNativePopup(const char* tag, const std::string& title, const std::string& body,
                            uint32_t accent = leonida::kColNemesisHostile, ULONGLONG ms = 3200,
                            bool important = true) {
    if (g_cfgNotifyLevel <= 0) return;
    if (g_cfgNotifyLevel == 1 && !important) return;
    g_popups.push(tag, title, body, accent, ms);
}

static void notifySubtle(const char* msg) {
    if (!msg || !msg[0]) return;
    if (g_cfgNotifyLevel <= 0) return;
    g_popups.push("NEMESIS", msg, "", leonida::kColNemesisHostile, 3200);
}
#define showNotification(msg) notifySubtle(msg)

static std::string trimIniStr(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

static int clampIntVal(int v, int lo, int hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static void writeDefaultNemesisIni(const std::string& path) {
    if (path.empty()) return;
    std::lock_guard<std::mutex> lk(g_ioMutex);
    std::ofstream f(path, std::ios::trunc);
    if (!f) return;
    f << "# Leonida Nemesis v1.0 - Configuracao (by LucVoid)\n";
    f << "# Edite e use F8 -> Configuracoes -> Recarregar INI dentro do jogo.\n\n";
    f << "[Nemesis]\n";
    f << "logic_tick_ms=" << g_cfgLogicTickMs << "\n";
    f << "ambush_cooldown_sec=" << g_cfgAmbushCooldownS << "\n";
    f << "memory_decay_hours=" << g_cfgMemoryDecayHours << "\n";
    f << "max_active_nemeses=" << g_cfgMaxActiveNemeses << "\n";
    f << "notify_level=" << g_cfgNotifyLevel << "\n";
    f << "living_legend=" << (g_cfgLivingLegend ? 1 : 0) << "\n";
    f << "interior_safety=" << (g_cfgInteriorSafety ? 1 : 0) << "\n";
    f << "provoke_enabled=" << (g_cfgProvokeEnabled ? 1 : 0) << "\n";
    f << "call_window_ms=" << g_cfgCallWindowMs << "\n";
    f << "name_card=" << (g_cfgNameCard ? 1 : 0) << "\n";
}

static void loadNemesisIni(bool silent) {
    if (g_iniPath.empty()) return;
    std::ifstream f(g_iniPath);
    if (!f) {
        writeDefaultNemesisIni(g_iniPath);
        return;
    }
    std::string line;
    while (std::getline(f, line)) {
        std::string t = trimIniStr(line);
        if (t.empty() || t[0] == '#' || t[0] == ';' || t[0] == '[') continue;
        size_t eq = t.find('=');
        if (eq == std::string::npos) continue;
        std::string k = trimIniStr(t.substr(0, eq));
        std::string v = trimIniStr(t.substr(eq + 1));
        int iv = std::atoi(v.c_str());
        if (k == "logic_tick_ms")            g_cfgLogicTickMs = clampIntVal(iv, 100, 1500);
        else if (k == "ambush_cooldown_sec" || k == "return_cooldown_sec")
                                             g_cfgAmbushCooldownS = clampIntVal(iv, 45, 600);
        else if (k == "memory_decay_hours")  g_cfgMemoryDecayHours = clampIntVal(iv, 1, 72);
        else if (k == "max_active_nemeses" || k == "max_nemeses")
                                             g_cfgMaxActiveNemeses = clampIntVal(iv, 3, 24);
        else if (k == "notify_level")        g_cfgNotifyLevel = clampIntVal(iv, 0, 2);
        else if (k == "living_legend")       g_cfgLivingLegend = (iv != 0);
        else if (k == "interior_safety")     g_cfgInteriorSafety = (iv != 0);
        else if (k == "provoke_enabled")     g_cfgProvokeEnabled = (iv != 0);
        else if (k == "call_window_ms")      g_cfgCallWindowMs = clampIntVal(iv, 1500, 8000);
        else if (k == "name_card")           g_cfgNameCard = (iv != 0);
    }
    if (!silent) {
        pushNativePopup("CONFIG", "nemesis_config.ini recarregado",
                        "Tick " + std::to_string(g_cfgLogicTickMs) + "ms | Max Nemesis: " + std::to_string(g_cfgMaxActiveNemeses),
                        leonida::kColHonorGood, 3000, true);
    }
}

static const char* dynamicTitleForRival(const RivalProfile& r) {
    if (r.killsOnPlayer >= 2) {
        return tr("O Implacavel", "The Relentless", "El Implacable", "L'Implacable", "Der Gnadenlose");
    }
    if (r.killsOnPlayer == 1) {
        return tr("Carrasco", "Executioner", "Verdugo", "Bourreau", "Henker");
    }
    if (r.scars >= 3) {
        return tr("Cicatriz de Ferro", "Iron-Scarred", "Cicatriz de Hierro", "Balafre de Fer", "Eisennarbe");
    }
    if (r.scars >= 1 && r.rank >= 3) {
        return tr("Sobrevivente", "The Survivor", "El Superviviente", "Le Survivant", "Der Ueberlebende");
    }
    if (r.revenge >= 85) {
        return tr("Sede de Vinganca", "Bloodsworn", "Sed de Venganza", "Assoiffe de Vengeance", "Blutgeschworen");
    }
    if (r.category == CAT_POLICE && r.rank >= 3) {
        return tr("Cacador da VCPD", "VCPD Hunter", "Cazador VCPD", "Chasseur VCPD", "VCPD-Jaeger");
    }
    if (r.category == CAT_ILLEGAL_OP) {
        return tr("Chefe do Submundo", "Underworld Boss", "Jefe del Submundo", "Chef du Milieu", "Unterweltboss");
    }
    if (r.temperament == TEMP_COWARD) {
        return tr("Oportunista", "Opportunist", "Oportunista", "Opportuniste", "Opportunist");
    }
    return tr("Rival de Leonida", "Leonida Rival", "Rival de Leonida", "Rival de Leonida", "Leonida-Rivale");
}

static bool isPlayerInSafeInterior(Ped me) {
    if (!g_cfgInteriorSafety) return false;
    if (nativeExists(0xA89B909E4BE89767ull)) {
        return INTERIOR::GET_INTERIOR_FROM_ENTITY(me) != 0;
    }
    return false;
}

static bool isPlayerInAnyVehicle(Ped me) {
    if (nativeExists(0xE2DA35F466854298ull)) {
        return PED::IS_PED_IN_ANY_VEHICLE(me, FALSE, FALSE, FALSE) != FALSE;
    }
    return false;
}

static void saveHonorFile() {
    if (g_honorPath.empty()) return;
    std::lock_guard<std::mutex> lk(g_ioMutex);
    std::ofstream f(g_honorPath, std::ios::trunc);
    if (!f) return;
    f << "honor=" << g_honor << "\n";
    for (uint64_t mk : g_bannedShopModels) {
        f << "banned_shop=" << mk << "\n";
    }
}

static void loadHonorFile() {
    if (g_honorPath.empty()) return;
    std::ifstream f(g_honorPath);
    if (!f) return;
    std::string line;
    while (std::getline(f, line)) {
        if (line.rfind("honor=", 0) == 0) {
            g_honor = std::atoi(line.c_str() + 6);
            if (g_honor < -100) g_honor = -100;
            if (g_honor > 100) g_honor = 100;
        } else if (line.rfind("banned_shop=", 0) == 0) {
            uint64_t mk = std::strtoull(line.c_str() + 12, nullptr, 10);
            if (mk != 0) g_bannedShopModels.push_back(mk);
        }
    }
}

static void adjustHonor(int delta, const char* reasonPt) {
    int prev = g_honor;
    g_honor += delta;
    if (g_honor < -100) g_honor = -100;
    if (g_honor > 100) g_honor = 100;
    g_honorHudUntilMs = GetTickCount64() + 5500;
    if (g_honor != prev) {
        saveHonorFile();
        if (reasonPt && reasonPt[0] != '\0') {
            char b[128];
            std::snprintf(b, sizeof(b), "%s (Honra: %+d)", reasonPt, g_honor);
            pushNativePopup("HONRA", delta >= 0 ? "Reputacao Positiva" : "Reputacao Negativa", b,
                            delta >= 0 ? leonida::kColHonorGood : leonida::kColHonorBad, 3600);
        }
    }
}

static bool isShopBannedModel(uint64_t mk) {
    for (uint64_t m : g_bannedShopModels) {
        if (m == mk) return true;
    }
    return false;
}

static void banShopModel(uint64_t mk) {
    if (mk == 0 || isShopBannedModel(mk)) return;
    if (g_bannedShopModels.size() >= 24) g_bannedShopModels.erase(g_bannedShopModels.begin());
    g_bannedShopModels.push_back(mk);
    saveHonorFile();
}

static AllyNpc* findAllyByPed(Ped p) {
    for (auto& a : g_allies) {
        if (a.ped == p) return &a;
    }
    return nullptr;
}

static void clearAllAllies() {
    for (auto& a : g_allies) {
        if (a.markerId >= 0) mapMarkerRemove(a.markerId);
    }
    g_allies.clear();
}

// Suporte nativo a controle (XInput dinamico): LT+X (Zombar/Ameacar) e LT+A (Cumprimentar/Amenizar)
struct NemXInputGamepad {
    WORD  wButtons;
    BYTE  bLeftTrigger;
    BYTE  bRightTrigger;
    SHORT sThumbLX;
    SHORT sThumbLY;
    SHORT sThumbRX;
    SHORT sThumbRY;
};
struct NemXInputState {
    DWORD dwPacketNumber;
    NemXInputGamepad Gamepad;
};
using FnXInputGetState = DWORD (WINAPI *)(DWORD, NemXInputState*);

static HMODULE          g_xinputDll = nullptr;
static FnXInputGetState g_xinputGetState = nullptr;
static bool             g_xinputInitTried = false;
static WORD             g_prevPadButtons[4] = {};
static ULONGLONG        g_lastPadActionMs = 0;

static constexpr WORD kPadBtnA = 0x1000; // XINPUT_GAMEPAD_A (Cumprimentar / Amenizar)
static constexpr WORD kPadBtnX = 0x4000; // XINPUT_GAMEPAD_X (Zombar / Provocar-Ameacar)
static constexpr BYTE kPadTriggerThreshold = 60;

static void pollGamepadInteractions(ULONGLONG now) {
    if (!g_xinputInitTried) {
        g_xinputInitTried = true;
        static const char* kXInputDlls[] = { "xinput1_4.dll", "xinput9_1_0.dll", "xinput1_3.dll" };
        for (const char* name : kXInputDlls) {
            g_xinputDll = LoadLibraryA(name);
            if (g_xinputDll) {
                g_xinputGetState = reinterpret_cast<FnXInputGetState>(GetProcAddress(g_xinputDll, "XInputGetState"));
                if (g_xinputGetState) break;
                FreeLibrary(g_xinputDll);
                g_xinputDll = nullptr;
            }
        }
    }
    if (!g_xinputGetState) return;

    for (DWORD u = 0; u < 4; ++u) {
        NemXInputState st{};
        if (g_xinputGetState(u, &st) == 0) {
            WORD cur = st.Gamepad.wButtons;
            WORD prev = g_prevPadButtons[u];
            g_prevPadButtons[u] = cur;
            WORD justPressed = static_cast<WORD>(cur & ~prev);
            if (st.Gamepad.bLeftTrigger >= kPadTriggerThreshold && (now - g_lastPadActionMs >= 350)) {
                if (justPressed & kPadBtnX) {
                    g_pendingProvoke = true;
                    g_lastPadActionMs = now;
                } else if (justPressed & kPadBtnA) {
                    g_pendingDefuse = true;
                    g_lastPadActionMs = now;
                }
            }
        } else {
            g_prevPadButtons[u] = 0;
        }
    }
}

static const char* angerStageLabel(int anger, bool calmed = false) {
    if (calmed && anger <= 0) return tr("De Boa",   "Chill",    "Tranquilo", "Detendu", "Entspannt");
    if (anger >= 100)         return tr("HOSTIL",   "HOSTILE",  "HOSTIL",    "HOSTILE", "FEINDLICH");
    if (anger >= 65)          return tr("Furioso",  "Furious",  "Furioso",   "Furieux", "Wuetend");
    if (anger >= 30)          return tr("Irritado", "Annoyed",  "Molesto",   "Agace",   "Genervt");
    return                           tr("Calmo",    "Calm",     "Calmado",   "Calme",   "Ruhig");
}

// UI state (F8)
static bool g_menuOpen = false;
static int  g_menuView = VIEW_MAIN;
static bool g_confirmReset = false;
static int  g_selected = 0;
static int  g_settingsSel = 0;
static int  g_pendingAction = -1;

// Active rival + escorts + morale state
static int              g_activeRivalIdx = -1;
static Ped              g_activePed{};
static int              g_activeMarker = -1;
static bool             g_activeFleeing = false;
static int              g_activeMaxHp = 200;
static std::vector<Ped> g_escortPeds;

// World NPC tracking
static bool        g_playerWasDead = false;
static Ped         g_watchedWorldPed{};
static uint64_t    g_watchedModelKey = 0;
static int         g_watchedCategory = CAT_STREET;
static int         g_watchedTerritory = TERR_DOWNTOWN;
static std::string g_watchedFactionHint;
static ULONGLONG   g_lastWorldScanMs = 0;
static ULONGLONG   g_lastPoliceAmbushMs = 0;
static ULONGLONG   g_lastGangAmbushMs = 0;
static ULONGLONG   g_lastOpAmbushMs = 0;
static ULONGLONG   g_lastCivilAmbushMs = 0;

static const char* territoryName(int terr) {
    switch (terr) {
        case TERR_VICE_BEACH:    return "Vice Beach";
        case TERR_DOWNTOWN:      return "Downtown VC";
        case TERR_KEYS:          return "Leonida Keys";
        case TERR_GRASSRIVERS:   return "Grassrivers";
        case TERR_PORT_GELLHORN: return "Port Gellhorn";
        default:                 return "Leonida";
    }
}

static const char* territoryGangName(int terr) {
    switch (terr) {
        case TERR_VICE_BEACH:    return "Italian Mafia";
        case TERR_DOWNTOWN:      return "Kingfishers";
        case TERR_KEYS:          return "San4San";
        case TERR_GRASSRIVERS:   return "Polilla Negra";
        case TERR_PORT_GELLHORN: return "M7 Mara";
        default:                 return "Gangue Local";
    }
}

static uint64_t territoryBaseModel(int terr) {
    switch (terr) {
        case TERR_VICE_BEACH:    return kModelMafia0;
        case TERR_DOWNTOWN:      return kModelKingfishersL;
        case TERR_KEYS:          return kModelSan4SanL;
        case TERR_GRASSRIVERS:   return kModelPolillaL;
        case TERR_PORT_GELLHORN: return kModelM7MaraL;
        default:                 return kModelGuardiaL;
    }
}

static int detectTerritoryFromCoords(const Vector3& pos) {
    if (pos.y < -2200.0f) return TERR_KEYS;
    if (pos.x >= 1000.0f) return TERR_VICE_BEACH;
    if (pos.y > 2400.0f && pos.x >= -3000.0f) return TERR_GRASSRIVERS;
    if (pos.x < -1500.0f) return TERR_PORT_GELLHORN;
    return TERR_DOWNTOWN;
}

static const char* categoryLabel(int cat) {
    switch (cat) {
        case CAT_POLICE:     return tr("POLICIA",   "POLICE",     "POLICIA",   "POLICE",      "POLIZEI");
        case CAT_GANG:       return tr("GANGUE",    "GANG",       "BANDA",     "GANG",        "GANG");
        case CAT_SHOP:       return tr("LOJAS/SEG", "SHOPS/SEC",  "TIENDAS",   "MAGASINS",    "LADEN/SEC");
        case CAT_STREET:     return tr("RUA/CIVIL", "STREET",     "CALLE",     "RUE",         "STRASSE");
        case CAT_ILLEGAL_OP: return tr("OP.ILEGAL", "ILLEGAL OP", "OP.ILEGAL", "OP.ILLEGALE", "ILLEGAL OP");
        case CAT_MISSION:    return tr("MISSAO",    "MISSION",    "MISION",    "MISSION",     "MISSION");
        default:             return tr("RIVAL",     "RIVAL",      "RIVAL",     "RIVAL",       "RIVALE");
    }
}

static const char* temperamentLabel(int t) {
    switch (t) {
        case TEMP_AGGRESSIVE: return tr("Agressivo", "Aggressive", "Agresivo", "Agressif", "Aggressiv");
        case TEMP_COLD:       return tr("Frio",      "Cold",       "Frio",     "Froid",    "Kalt");
        case TEMP_COWARD:     return tr("Covarde",   "Cowardly",   "Cobarde",  "Lache",    "Feige");
        case TEMP_LOYAL:      return tr("Leal",      "Loyal",      "Leal",     "Loyal",    "Loyal");
        default:              return tr("Agressivo", "Aggressive", "Agresivo", "Agressif", "Aggressiv");
    }
}

static const char* rankLabel(int cat, int rank) {
    if (cat == CAT_POLICE) {
        switch (rank) {
            case 1: return tr("Oficial VCPD",   "VCPD Officer",     "Oficial VCPD",   "Officier VCPD",      "VCPD-Beamter");
            case 2: return tr("Sargento VCPD",  "VCPD Sergeant",    "Sargento VCPD",  "Sergent VCPD",       "VCPD-Sergeant");
            case 3: return tr("Tenente SWAT",   "SWAT Lieutenant",  "Teniente SWAT",  "Lieutenant SWAT",    "SWAT-Leutnant");
            default: return tr("Capitao Tatico", "Tactical Captain", "Capitan Tactico", "Capitaine Tactique", "Taktik-Kapitaen");
        }
    }
    if (cat == CAT_SHOP) {
        switch (rank) {
            case 1: return tr("Atendente Armado",   "Armed Clerk",      "Dependiente Armado", "Vendeur Arme",     "Bewaffneter Verkaeufer");
            case 2: return tr("Gerente de Loja",    "Store Manager",    "Gerente de Tienda",  "Gerant de Magasin","Filialleiter");
            case 3: return tr("Seguranca Privada",  "Private Security", "Seguridad Privada",  "Securite Privee",  "Privatsicherheit");
            default: return tr("Chefe da Seguranca", "Security Chief",   "Jefe de Seguridad",  "Chef de Securite", "Sicherheitschef");
        }
    }
    if (cat == CAT_STREET) {
        switch (rank) {
            case 1: return tr("Civil Furioso",         "Furious Civilian", "Civil Furioso",      "Civil Furieux",    "Wuetender Zivilist");
            case 2: return tr("Justiceiro de Rua",     "Street Vigilante", "Justiciero Callejero","Justicier de Rue", "Strassenraecher");
            case 3: return tr("Cacador de Recompensa", "Bounty Hunter",    "Cazarrecompensas",   "Chasseur de Primes","Kopfgeldjaeger");
            default: return tr("Vingador da Cidade",   "City Avenger",     "Vengador Urbano",    "Vengeur Urbain",   "Stadtraecher");
        }
    }
    if (cat == CAT_ILLEGAL_OP) {
        switch (rank) {
            case 1: return tr("Vigia de Operacao", "Op Lookout",     "Vigia de Operacion", "Guetteur d'Op",    "Op-Aufpasser");
            case 2: return tr("Operador Ilegal",   "Illegal Operator","Operador Ilegal",    "Operateur Illegal","Illegaler Operator");
            case 3: return tr("Chefe de Operacao", "Op Boss",        "Jefe de Operacion",  "Chef d'Operation", "Op-Boss");
            default: return tr("Barao do Crime",   "Crime Baron",    "Baron del Crimen",   "Baron du Crime",   "Verbrecherbaron");
        }
    }
    if (cat == CAT_MISSION) {
        switch (rank) {
            case 1: return tr("Alvo de Missao",         "Mission Target",   "Objetivo de Mision",      "Cible de Mission",     "Missionsziel");
            case 2: return tr("Sobrevivente de Missao", "Mission Survivor", "Superviviente de Mision", "Survivant de Mission", "Missionsueberlebender");
            case 3: return tr("Rival de Historia",      "Story Rival",      "Rival de Historia",       "Rival d'Histoire",     "Story-Rivale");
            default: return tr("Arquivilao",            "Archvillain",      "Archivillano",            "Super-Vilain",         "Erzschurke");
        }
    }
    switch (rank) {
        case 1: return tr("Capanga",        "Enforcer",     "Maton",         "Homme de Main", "Schlaeger");
        case 2: return tr("Tenente",        "Lieutenant",   "Teniente",      "Lieutenant",    "Leutnant");
        case 3: return tr("Capitao",        "Captain",      "Capitan",       "Capitaine",     "Kapitaen");
        default: return tr("Chefao Nemesis", "Nemesis Boss", "Jefe Nemesis",  "Boss Nemesis",  "Nemesis-Boss");
    }
}

static uint32_t weaponForRank(int cat, int rank) {
    if (cat == CAT_STREET) {
        if (rank >= 4) return kWeaponShotgun;
        if (rank >= 2) return kWeaponSmg;
        return kWeaponPistol;
    }
    if (rank >= 4) return kWeaponRifle;
    if (rank == 3) return kWeaponShotgun;
    if (rank == 2) return kWeaponSmg;
    return kWeaponPistol;
}

static uint64_t effectiveModelForRival(const RivalProfile& r) {
    if (r.category == CAT_POLICE) {
        if (r.rank >= 4) return kModelSwatHeavy;
        if (r.rank == 3) return kModelSwatLight;
    } else if (r.category == CAT_SHOP) {
        if (r.rank >= 4) return kModelPrivSecHigh;
        if (r.rank == 3) return kModelBouncerHigh;
    }
    return r.modelKey ? r.modelKey : kModelKoltL;
}

static uint32_t categoryAccentColor(int cat) {
    switch (cat) {
        case CAT_POLICE:     return 0x3B82F6FF;
        case CAT_GANG:       return 0xEF4444FF;
        case CAT_SHOP:       return 0xF59E0BFF;
        case CAT_STREET:     return 0x10B981FF;
        case CAT_ILLEGAL_OP: return 0xEAB308FF;
        case CAT_MISSION:    return 0xA855F7FF;
        default:             return 0x94A3B8FF;
    }
}

static uint32_t categoryTitleColor(int cat) {
    switch (cat) {
        case CAT_POLICE:     return 0x60A5FAFF;
        case CAT_GANG:       return 0xF87171FF;
        case CAT_SHOP:       return 0xFBBF24FF;
        case CAT_STREET:     return 0x34D399FF;
        case CAT_ILLEGAL_OP: return 0xFDE047FF;
        case CAT_MISSION:    return 0xC084FCFF;
        default:             return 0xE5E7EBFF;
    }
}

static void pushNews(const std::string& headline) {
    g_newsFeed.insert(g_newsFeed.begin(), headline);
    if (g_newsFeed.size() > 24) g_newsFeed.resize(24);
}

static bool isMissionEntitySafe(Entity e) {
    if (!nativeExists(0xB24B442EEC7E6F09ull)) return false;
    return ENTITY::IS_ENTITY_A_MISSION_ENTITY(e) != FALSE;
}

// Detecta nocaute/desmaio nao-letal (briga corpo a corpo, taser, queda incapacitante)
static bool isPedKnockedOut(Ped p) {
    if (!ENTITY::DOES_ENTITY_EXIST(p)) return false;
    if (ENTITY::IS_ENTITY_DEAD(p) != FALSE) return false;
    if (nativeExists(0x7736AFC7CCE82124ull) && PED::IS_PED_DEAD_OR_DYING(p, TRUE) != FALSE) return true;
    if (nativeExists(0xA912A57F27C6BAF8ull) && PED::IS_PED_FATALLY_INJURED(p) != FALSE) return true;
    if (nativeExists(0x4BEC7117B045331Cull) && PED::IS_PED_BEING_STUNNED(p, 0) != FALSE) return true;
    if (nativeExists(0xA7E3A4AAB81B1688ull) && nativeExists(0x158C3F087DC97878ull)) {
        if (PED::IS_PED_RAGDOLL(p) != FALSE) {
            int hp = ENTITY::GET_ENTITY_HEALTH(p);
            if (hp > 0 && hp <= 115) return true;
        }
    }
    return false;
}

static bool isPedDefeated(Ped p) {
    if (!ENTITY::DOES_ENTITY_EXIST(p)) return false;
    return (ENTITY::IS_ENTITY_DEAD(p) != FALSE) || isPedKnockedOut(p);
}

static void classifyModel(uint64_t modelKey, bool isMissionEnt, int wantedLevel, int currentTerr,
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
        outCategory = CAT_ILLEGAL_OP; outFaction = "Outros Criminosos"; return;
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
        outCategory = CAT_GANG; outTerritory = TERR_VICE_BEACH; outFaction = "Italian Mafia"; return;
    }
    if (modelKey == kModelKingfishersL || modelKey == kModelKingfishers0 || modelKey == kModelKingfishersG) {
        outCategory = isMissionEnt ? CAT_ILLEGAL_OP : CAT_GANG; outTerritory = TERR_DOWNTOWN; outFaction = "Kingfishers"; return;
    }
    if (modelKey == kModelM7MaraL || modelKey == kModelM7Mara0 || modelKey == kModelM7Mara1 || modelKey == kModelM7MaraG) {
        outCategory = isMissionEnt ? CAT_ILLEGAL_OP : CAT_GANG; outTerritory = TERR_PORT_GELLHORN; outFaction = "M7 Mara"; return;
    }
    if (modelKey == kModelPolillaL || modelKey == kModelPolilla0 || modelKey == kModelPolilla1 ||
        modelKey == kModelPolilla2 || modelKey == kModelPolillaG) {
        outCategory = CAT_GANG; outTerritory = TERR_GRASSRIVERS; outFaction = "Polilla Negra"; return;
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
    if (wantedLevel >= 1) {
        outCategory = CAT_POLICE; outFaction = "VCPD";
    } else {
        outCategory = CAT_STREET;
        outFaction = std::string("Rua (") + territoryName(currentTerr) + ")";
    }
}

static std::string getModuleDir(HMODULE mod) {
    char buf[MAX_PATH] = {};
    DWORD len = GetModuleFileNameA(mod, buf, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return ".";
    std::string s(buf, len);
    size_t pos = s.find_last_of("\\/");
    return (pos == std::string::npos) ? "." : s.substr(0, pos);
}

static void initDefaultRoster() {
    g_rivals.clear();
    g_newsFeed.clear();
    g_nextRivalId = 100;
    g_killsPolice = 0;
    for (int i = 0; i < 5; ++i) g_killsGangs[i] = 0;
    g_killsShop = 0;
    g_killsStreet = 0;
    g_killsIllegalOp = 0;
    g_killsMission = 0;

    // 5 Gangues Territoriais
    g_rivals.push_back({1, CAT_GANG, TERR_VICE_BEACH,    TEMP_COLD,       "Salvadore Cruz", "Italian Mafia", kModelMafia0,       kWeaponSmg,     2, 35, 0, 0, 0});
    g_rivals.push_back({2, CAT_GANG, TERR_DOWNTOWN,      TEMP_AGGRESSIVE, "Victor Navarro", "Kingfishers",   kModelKingfishersL, kWeaponShotgun, 2, 30, 0, 0, 0});
    g_rivals.push_back({3, CAT_GANG, TERR_PORT_GELLHORN, TEMP_LOYAL,      "Diego Mendoza",  "M7 Mara",       kModelM7MaraL,      kWeaponRifle,   3, 40, 0, 0, 0});
    g_rivals.push_back({4, CAT_GANG, TERR_GRASSRIVERS,   TEMP_COWARD,     "Rafael Soto",    "Polilla Negra", kModelPolillaL,     kWeaponSmg,     2, 25, 0, 0, 0});
    g_rivals.push_back({5, CAT_GANG, TERR_KEYS,          TEMP_AGGRESSIVE, "Hector Duarte",  "San4San",       kModelSan4SanL,     kWeaponShotgun, 2, 25, 0, 0, 0});

    // Operacoes Ilegais (trio fixo de no maximo 3 NPCs especificos que evoluem a cada abate)
    g_rivals.push_back({40, CAT_ILLEGAL_OP, TERR_DOWNTOWN,   TEMP_COLD,   "Kolt Jr.",      "Kolt e Associados", kModelKoltL,    kWeaponPistol, 1, 30, 0, 0, 0});
    g_rivals.push_back({41, CAT_ILLEGAL_OP, TERR_KEYS,       TEMP_LOYAL,  "Irmao Guardia", "Irmaos Guardia",    kModelGuardiaL, kWeaponPistol, 1, 30, 0, 0, 0});
    g_rivals.push_back({42, CAT_ILLEGAL_OP, TERR_VICE_BEACH, TEMP_COWARD, "Lil Yung PTT",  "PTT Youngin$",      kModelCashCity, kWeaponPistol, 1, 25, 0, 0, 0});

    // Missoes / Historia
    g_rivals.push_back({50, CAT_MISSION, TERR_DOWNTOWN,   TEMP_COLD,       "Tira Corrupto",   "Missao de Historia", kModelCsDirtyCop1, kWeaponShotgun, 2, 30, 0, 0, 0});
    g_rivals.push_back({51, CAT_MISSION, TERR_VICE_BEACH, TEMP_AGGRESSIVE, "Mercenario Able", "Missao de Historia", kModelMissionAble, kWeaponRifle,   2, 30, 0, 0, 0});

    // Policia (VCPD / SWAT)
    g_rivals.push_back({10, CAT_POLICE, TERR_DOWNTOWN,   TEMP_LOYAL,      "Oficial Ramirez", "VCPD",        kModelCopMale,   kWeaponPistol,  1, 30, 0, 0, 0});
    g_rivals.push_back({11, CAT_POLICE, TERR_VICE_BEACH, TEMP_AGGRESSIVE, "Sargento Vance",  "VCPD Tatica", kModelCopFemale, kWeaponShotgun, 2, 40, 0, 0, 0});

    // Lojas & Seguranca
    g_rivals.push_back({20, CAT_SHOP, TERR_DOWNTOWN,   TEMP_COWARD, "Dono da Ammu-Nation", "Comercio VC",  kModelAmmuCity,    kWeaponShotgun, 1, 20, 0, 0, 0});
    g_rivals.push_back({21, CAT_SHOP, TERR_VICE_BEACH, TEMP_LOYAL,  "Seguranca Cole",      "Seg. Privada", kModelBouncerHigh, kWeaponSmg,     2, 25, 0, 0, 0});

    // Civis & Rua
    g_rivals.push_back({30, CAT_STREET, TERR_DOWNTOWN, TEMP_COWARD,     "Tommy da Rua",  "Civis de Leonida", kModelStreetCrimC, kWeaponPistol, 1, 20, 0, 0, 0});
    g_rivals.push_back({31, CAT_STREET, TERR_KEYS,     TEMP_AGGRESSIVE, "Vini Mecanico", "Oficinas & Rua",   kModelMechanic,    kWeaponPistol, 1, 15, 0, 0, 0});

    pushNews(tr(
        "[LEONIDA] Sistema Nemesis v0.6 ativo em Vice City.",
        "[LEONIDA] Nemesis System v0.6 active in Vice City.",
        "[LEONIDA] Sistema Nemesis v0.6 activo en Vice City.",
        "[LEONIDA] Systeme Nemesis v0.6 actif a Vice City.",
        "[LEONIDA] Nemesis-System v0.6 in Vice City aktiv."
    ));
    pushNews(tr(
        "[VCPD] Patrulhas de Leonida em alerta para reincidentes.",
        "[VCPD] Leonida patrols on alert for repeat offenders.",
        "[VCPD] Patrullas de Leonida en alerta por reincidentes.",
        "[VCPD] Patrouilles de Leonida en alerte pour recidivistes.",
        "[VCPD] Leonida-Streifen in Alarmbereitschaft."
    ));
}

static void enforceIllegalOpCap() {
    std::vector<int> opIdxs;
    for (int i = 0; i < static_cast<int>(g_rivals.size()); ++i) {
        if (g_rivals[i].category == CAT_ILLEGAL_OP) opIdxs.push_back(i);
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
            if (g_rivals[i].category == CAT_ILLEGAL_OP) opIdxs.push_back(i);
        }
    }
}

static std::string buildRosterSnapshotText() {
    std::ostringstream out;
    out << "CFG|" << (g_cfgPresetFull ? 1 : 0) << "|" << (g_cfgNameCard ? 1 : 0) << "|"
        << (g_cfgAutoAmbushes ? 1 : 0) << "|" << (g_cfgPoliceNemesis ? 1 : 0) << "|"
        << (g_cfgOpsAndMissions ? 1 : 0) << "|" << (g_cfgShopsAndStreet ? 1 : 0) << "|"
        << (g_cfgCombatMorale ? 1 : 0) << "|" << g_cfgLanguage << "\n";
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
            << r.temperament << "\n";
    }
    for (const auto& n : g_newsFeed) {
        out << "NEWS|" << n << "\n";
    }
    return out.str();
}

static void saveRosterFileAsync(bool synchronous = false) {
    if (g_rosterPath.empty()) return;
    std::string path = g_rosterPath;
    std::string payload = buildRosterSnapshotText();
    auto writeFn = [path, payload]() {
        std::lock_guard<std::mutex> lock(g_ioMutex);
        std::ofstream out(path, std::ios::trunc);
        if (out) out << payload;
    };
    if (synchronous) {
        writeFn();
    } else {
        std::thread(writeFn).detach();
    }
}

static void loadRosterFile() {
    if (g_rosterPath.empty()) return;
    std::lock_guard<std::mutex> lock(g_ioMutex);
    std::ifstream in(g_rosterPath);
    if (!in) return;
    std::vector<RivalProfile> loaded;
    std::vector<std::string> loadedNews;
    std::string line;
    uint64_t maxId = 99;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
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
                g_cfgPresetFull     = (std::stoi(p[1]) != 0);
                g_cfgNameCard       = (std::stoi(p[2]) != 0);
                g_cfgAutoAmbushes   = (std::stoi(p[3]) != 0);
                g_cfgPoliceNemesis  = (std::stoi(p[4]) != 0);
                g_cfgOpsAndMissions = (std::stoi(p[5]) != 0);
                g_cfgShopsAndStreet = (std::stoi(p[6]) != 0);
                g_cfgCombatMorale   = (std::stoi(p[7]) != 0);
                if (p.size() >= 9) {
                    int lang = std::stoi(p[8]);
                    if (lang >= 0 && lang < LANG_COUNT) g_cfgLanguage = lang;
                }
            } else if (p[0] == "COUNTERS" && p.size() >= 9) {
                g_killsPolice = std::stoi(p[1]);
                for (int i = 0; i < 5; ++i) g_killsGangs[i] = std::stoi(p[2 + i]);
                g_killsShop = std::stoi(p[7]);
                g_killsStreet = std::stoi(p[8]);
                if (p.size() >= 11) {
                    g_killsIllegalOp = std::stoi(p[9]);
                    g_killsMission = std::stoi(p[10]);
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
                r.rank          = std::stoi(p[8]);
                r.revenge       = std::stoi(p[9]);
                r.encounters    = std::stoi(p[10]);
                r.scars         = std::stoi(p[11]);
                r.killsOnPlayer = std::stoi(p[12]);
                r.temperament   = (p.size() >= 14) ? std::stoi(p[13]) : static_cast<int>(r.id % 4);
                if (r.id > maxId) maxId = r.id;
                loaded.push_back(r);
            }
        } catch (...) {
        }
    }
    if (!loaded.empty()) {
        g_rivals = std::move(loaded);
        g_nextRivalId = maxId + 1;
        enforceIllegalOpCap();
    }
    if (!loadedNews.empty()) {
        g_newsFeed = std::move(loadedNews);
        if (g_newsFeed.size() > 24) g_newsFeed.resize(24);
    }
}

static bool loadNemesisCore() {
    // ViceHook carrega .asi a partir de copias em %TEMP%/ViceHook; ViceHook.dll fica na pasta real mods
    HMODULE vhMod = GetModuleHandleA("ViceHook.dll");
    std::string vhDir  = vhMod ? getModuleDir(vhMod) : std::string();
    std::string modDir = getModuleDir(g_selfModule);
    std::string exeDir = getModuleDir(nullptr);
    std::string candidates[5] = {
        vhDir,
        modDir,
        exeDir + "\\mods",
        exeDir,
        ".\\mods"
    };
    std::string resolvedDir = !vhDir.empty() ? vhDir : modDir;
    for (const auto& c : candidates) {
        if (c.empty()) continue;
        std::string testDll = c + "\\nemesis_core.dll";
        if (GetFileAttributesA(testDll.c_str()) != INVALID_FILE_ATTRIBUTES) {
            resolvedDir = c;
            break;
        }
    }

    std::string dllPath = resolvedDir + "\\nemesis_core.dll";
    g_statePath  = resolvedDir + "\\nemesis_state.json";
    g_rosterPath = resolvedDir + "\\nemesis_roster.txt";

    // Sempre carrega o dossie/roster mesmo se a DLL falhar, para o sistema nunca ficar zerado
    initDefaultRoster();
    loadRosterFile();

    g_core.dll = LoadLibraryA(dllPath.c_str());
    if (!g_core.dll) {
        g_core.dll = LoadLibraryA("nemesis_core.dll");
    }
    if (!g_core.dll) {
        logLine(("[NemesisMod] ERRO: nao foi possivel carregar nemesis_core.dll em " + dllPath).c_str());
        return false;
    }

    g_core.init                = reinterpret_cast<FnInit>(GetProcAddress(g_core.dll, "nemesis_init"));
    g_core.push_event_json     = reinterpret_cast<FnPushEventJson>(GetProcAddress(g_core.dll, "nemesis_push_event_json"));
    g_core.next_encounter_json = reinterpret_cast<FnNextEncounter>(GetProcAddress(g_core.dll, "nemesis_next_encounter_json"));
    g_core.save                = reinterpret_cast<FnSave>(GetProcAddress(g_core.dll, "nemesis_save"));
    g_core.load                = reinterpret_cast<FnLoad>(GetProcAddress(g_core.dll, "nemesis_load"));
    g_core.free_string         = reinterpret_cast<FnFreeString>(GetProcAddress(g_core.dll, "nemesis_free_string"));
    g_core.shutdown            = reinterpret_cast<FnShutdown>(GetProcAddress(g_core.dll, "nemesis_shutdown"));

    if (!g_core.init || !g_core.push_event_json || !g_core.next_encounter_json ||
        !g_core.save || !g_core.free_string || !g_core.shutdown) {
        logLine("[NemesisMod] ERRO: exports C-ABI ausentes em nemesis_core.dll");
        return false;
    }

    g_core.engine = g_core.init(20261216ull);
    if (!g_core.engine) {
        logLine("[NemesisMod] ERRO: nemesis_init retornou null");
        return false;
    }

    if (g_core.load && GetFileAttributesA(g_statePath.c_str()) != INVALID_FILE_ATTRIBUTES) {
        char* res = g_core.load(g_core.engine, g_statePath.c_str());
        if (res) {
            logLine(("[NemesisMod] load: " + std::string(res)).c_str());
            g_core.free_string(res);
        }
    }

    logLine(("[NemesisMod] v1.0 conectado ao nemesis_core.dll em " + resolvedDir).c_str());
    return true;
}

static void corePushEvent(uint64_t npcId, const char* kind, const char* tag) {
    if (!g_core.ready()) return;
    char json[512];
    std::snprintf(
        json, sizeof(json),
        "{\"npc_id\":%llu,\"kind\":\"%s\",\"severity\":1.0,\"context\":\"%s\"}",
        static_cast<unsigned long long>(npcId), kind, tag
    );
    char* resp = g_core.push_event_json(g_core.engine, json);
    if (resp) g_core.free_string(resp);
}

static void coreSaveAll(bool synchronous = false) {
    saveRosterFileAsync(synchronous);
    if (!g_core.ready()) return;
    char* resp = g_core.save(g_core.engine, g_statePath.c_str());
    if (resp) g_core.free_string(resp);
}

static uint64_t getEntityModel64(Entity e) {
    if (!ENTITY::DOES_ENTITY_EXIST(e)) return 0;
    return vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, e);
}

static void releaseNpcClean(Ped p) {
    if (!ENTITY::DOES_ENTITY_EXIST(p)) return;
    if (!ENTITY::IS_ENTITY_DEAD(p) && nativeExists(0xD8B095E444631F88ull)) {
        TASK::TASK_WANDER_STANDARD(p, 10.0f, 10);
    }
    if (nativeExists(0xC9AB631CDA6A22BDull)) {
        ENTITY::SET_PED_AS_NO_LONGER_NEEDED(reinterpret_cast<uint64_t>(&p));
    }
}

static void clearActiveRival(bool notify) {
    if (g_activeMarker >= 0) {
        mapMarkerRemove(g_activeMarker);
        g_activeMarker = -1;
    }
    releaseNpcClean(g_activePed);
    for (Ped ep : g_escortPeds) releaseNpcClean(ep);
    g_activePed = Ped{};
    g_escortPeds.clear();
    g_activeRivalIdx = -1;
    g_activeFleeing = false;
    g_activeMaxHp = 200;
    if (notify) showNotification(tr(
        "Nemesis: rival ativo liberado.",
        "Nemesis: active rival cleared.",
        "Nemesis: rival activo liberado.",
        "Nemesis: rival actif efface.",
        "Nemesis: aktiver Rivale entfernt."
    ));
}

static void applyPreset(bool fullMode) {
    g_cfgPresetFull = fullMode;
    g_cfgNameCard = true;
    g_cfgPoliceNemesis = true;
    g_cfgCombatMorale = true;
    if (fullMode) {
        g_cfgAutoAmbushes = true;
        g_cfgOpsAndMissions = true;
        g_cfgShopsAndStreet = true;
        showNotification(tr(
            "Nemesis: Preset COMPLETO ativado (todos os modulos ON)",
            "Nemesis: FULL preset enabled (all modules ON)",
            "Nemesis: Preset COMPLETO activado (todos los modulos ON)",
            "Nemesis: Preset COMPLET active (tous les modules ON)",
            "Nemesis: VOLL-Preset aktiviert (alle Module AN)"
        ));
    } else {
        g_cfgAutoAmbushes = false;
        g_cfgOpsAndMissions = true;
        g_cfgShopsAndStreet = false;
        showNotification(tr(
            "Nemesis: Preset LEVE ativado (sem emboscadas automaticas)",
            "Nemesis: LIGHT preset enabled (no auto-ambushes)",
            "Nemesis: Preset LIGERO activado (sin emboscadas auto)",
            "Nemesis: Preset LEGER active (sans embuscades auto)",
            "Nemesis: LEICHT-Preset aktiviert (ohne Auto-Hinterhalte)"
        ));
    }
    coreSaveAll();
}

static void cycleLanguage() {
    g_cfgLanguage = (g_cfgLanguage + 1) % LANG_COUNT;
    coreSaveAll();
    char msg[128];
    std::snprintf(msg, sizeof(msg), "%s: %s",
                  tr("Nemesis Idioma", "Nemesis Language", "Nemesis Idioma", "Nemesis Langue", "Nemesis Sprache"),
                  languageName(g_cfgLanguage));
    showNotification(msg);
}

static void resetRankingAndMemory() {
    clearActiveRival(false);
    g_provokedNpcs.clear();
    g_watchedWorldPed = Ped{};
    g_watchedModelKey = 0;
    g_watchedFactionHint.clear();
    g_lastPoliceAmbushMs = 0;
    g_lastGangAmbushMs = 0;
    g_lastOpAmbushMs = 0;
    g_lastCivilAmbushMs = 0;

    initDefaultRoster();
    DeleteFileA(g_statePath.c_str());
    DeleteFileA(g_rosterPath.c_str());

    if (g_core.dll && g_core.shutdown && g_core.init) {
        if (g_core.engine) {
            g_core.shutdown(g_core.engine);
            g_core.engine = nullptr;
        }
        g_core.engine = g_core.init(20261216ull);
    }

    coreSaveAll(true);
    g_confirmReset = false;
    showNotification(tr(
        "Nemesis: Ranking, Feed e memoria RESETADOS!",
        "Nemesis: Ranking, Feed and memory RESET!",
        "Nemesis: Ranking, Feed y memoria REINICIADOS!",
        "Nemesis: Classement, Fil et memoire REINITIALISES!",
        "Nemesis: Rangliste, Feed und Speicher ZURUECKGESETZT!"
    ));
    logLine("[NemesisMod] Ranking e memoria resetados pelo usuario.");
}

static int pickBestRivalIdx(int wantCategory, int preferTerritory) {
    int bestTerr = -1;
    int bestAny = -1;
    for (int i = 0; i < static_cast<int>(g_rivals.size()); ++i) {
        const auto& r = g_rivals[i];
        if (r.category != wantCategory) continue;
        int score = r.revenge + r.rank * 15 + r.killsOnPlayer * 10;
        if (bestAny < 0 || score > (g_rivals[bestAny].revenge + g_rivals[bestAny].rank * 15 + g_rivals[bestAny].killsOnPlayer * 10)) {
            bestAny = i;
        }
        if ((wantCategory == CAT_GANG || wantCategory == CAT_ILLEGAL_OP) &&
            preferTerritory >= 0 && r.territory == preferTerritory) {
            if (bestTerr < 0 || score > (g_rivals[bestTerr].revenge + g_rivals[bestTerr].rank * 15 + g_rivals[bestTerr].killsOnPlayer * 10)) {
                bestTerr = i;
            }
        }
    }
    return (bestTerr >= 0) ? bestTerr : bestAny;
}

static int getFactionKillCount(int cat, int terr) {
    if (cat == CAT_POLICE)     return g_killsPolice;
    if (cat == CAT_SHOP)       return g_killsShop;
    if (cat == CAT_STREET)     return g_killsStreet;
    if (cat == CAT_ILLEGAL_OP) return g_killsIllegalOp;
    if (cat == CAT_MISSION)    return g_killsMission;
    if (terr >= 0 && terr < 5) return g_killsGangs[terr];
    return 0;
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

static void triggerSuccessionIfLeader(const RivalProfile& fallen) {
    if (fallen.rank < 4) return;
    for (auto& ally : g_rivals) {
        if (ally.id != fallen.id && ally.category == fallen.category && ally.rank < 4) {
            ally.rank += 1;
            ally.revenge = (ally.revenge + 15 > 100) ? 100 : (ally.revenge + 15);
            ally.weaponKey = weaponForRank(ally.category, ally.rank);
            char news[180];
            std::snprintf(news, sizeof(news), tr(
                "[SUCESSAO] %s assumiu como %s (%s)!",
                "[SUCCESSION] %s rose as %s (%s)!",
                "[SUCESION] %s asumio como %s (%s)!",
                "[SUCCESSION] %s devient %s (%s)!",
                "[NACHFOLGE] %s uebernahm als %s (%s)!"
            ), ally.name.c_str(), rankLabel(ally.category, ally.rank), ally.faction.c_str());
            pushNews(news);
            showNotification(news);
            break;
        }
    }
}

static int findMatchingIllegalOpRivalIdx(uint64_t modelKey, int terr, const std::string& factionHint) {
    int byModel = -1;
    int byFaction = -1;
    int byTerr = -1;
    int lowestRank = -1;
    for (int i = 0; i < static_cast<int>(g_rivals.size()); ++i) {
        const auto& r = g_rivals[i];
        if (r.category != CAT_ILLEGAL_OP) continue;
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

static void recordFactionKillEscalation(int cat, int terr, const std::string& factionHint, uint64_t killedModelKey = 0) {
    int count = incrementFactionKillCount(cat, terr);

    // Operacoes Ilegais: trio fixo (max 3 NPCs especificos) que sobem de nivel diretamente a cada abate
    if (cat == CAT_ILLEGAL_OP) {
        int idx = findMatchingIllegalOpRivalIdx(killedModelKey, terr, factionHint);
        if (idx >= 0) {
            RivalProfile& r = g_rivals[idx];
            r.scars += 1;
            r.revenge = (r.revenge + 15 > 100) ? 100 : (r.revenge + 15);
            bool leveledUp = false;
            if (r.rank < 4) {
                r.rank += 1;
                r.weaponKey = weaponForRank(r.category, r.rank);
                leveledUp = true;
            }
            corePushEvent(r.id, "rancor", "abate_op_ilegal_especifico");
            char msg[220];
            if (leveledUp) {
                std::snprintf(msg, sizeof(msg), tr(
                    "OP. ILEGAL [%s]: %s subiu para Nivel %d (%s)!",
                    "ILLEGAL OP [%s]: %s leveled up to Rank %d (%s)!",
                    "OP. ILEGAL [%s]: %s subio a Nivel %d (%s)!",
                    "OP. ILLEGALE [%s]: %s monte Niveau %d (%s)!",
                    "ILLEGAL OP [%s]: %s stieg auf Rang %d (%s)!"
                ), r.faction.c_str(), r.name.c_str(), r.rank, rankLabel(r.category, r.rank));
                pushNews(std::string(tr("[OP.ILEGAL] ", "[ILLEGAL OP] ", "[OP.ILEGAL] ", "[OP.ILLEGALE] ", "[ILLEGAL OP] ")) + r.name + " -> Nv." + std::to_string(r.rank) + " (" + rankLabel(r.category, r.rank) + ")");
            } else {
                std::snprintf(msg, sizeof(msg), tr(
                    "OP. ILEGAL [%s]: %s no Nivel MAX (%s | Rancor %d)",
                    "ILLEGAL OP [%s]: %s at MAX Rank (%s | Grudge %d)",
                    "OP. ILEGAL [%s]: %s en Nivel MAX (%s | Rencor %d)",
                    "OP. ILLEGALE [%s]: %s au Niveau MAX (%s | Rancune %d)",
                    "ILLEGAL OP [%s]: %s auf MAX-Rang (%s | Groll %d)"
                ), r.faction.c_str(), r.name.c_str(), rankLabel(r.category, r.rank), r.revenge);
            }
            coreSaveAll();
            showNotification(msg);
            logLine((std::string("[NemesisMod] ") + msg).c_str());
            return;
        }
    }

    int idx = pickBestRivalIdx(cat, terr);
    if (idx >= 0) {
        RivalProfile& r = g_rivals[idx];
        r.revenge = (r.revenge + 8 > 100) ? 100 : (r.revenge + 8);
        bool promoted = false;
        if (count % 3 == 0 && r.rank < 4) {
            r.rank += 1;
            r.weaponKey = weaponForRank(r.category, r.rank);
            promoted = true;
        }
        corePushEvent(r.id, "rancor", "abate_mesma_faccao");

        const char* facLabel = factionHint.empty() ? r.faction.c_str() : factionHint.c_str();
        char msg[220];
        if (promoted) {
            std::snprintf(msg, sizeof(msg), tr(
                "ABATES [%s]: %d! %s subiu para %s!",
                "KILLS [%s]: %d! %s promoted to %s!",
                "BAJAS [%s]: %d! %s subio a %s!",
                "ELIMINATIONS [%s]: %d! %s promu %s!",
                "KILLS [%s]: %d! %s befoerdert zu %s!"
            ), facLabel, count, r.name.c_str(), rankLabel(r.category, r.rank));
            pushNews(std::string(tr("[PROMOCAO] ", "[PROMOTED] ", "[ASCENSO] ", "[PROMOTION] ", "[AUFSTIEG] ")) + r.name + " -> " + rankLabel(r.category, r.rank) + " (" + facLabel + ")");
        } else {
            std::snprintf(msg, sizeof(msg), tr(
                "Abates [%s]: %d (Rancor de %s: %d)",
                "Kills [%s]: %d (%s Grudge: %d)",
                "Bajas [%s]: %d (Rencor de %s: %d)",
                "Eliminations [%s]: %d (Rancune %s: %d)",
                "Kills [%s]: %d (%s Groll: %d)"
            ), facLabel, count, r.name.c_str(), r.revenge);
        }
        coreSaveAll();
        showNotification(msg);
        logLine((std::string("[NemesisMod] ") + msg).c_str());
    } else {
        coreSaveAll();
    }
}

static int promoteOrCaptureWorldNpc(uint64_t modelKey, int category, int territory,
                                    const std::string& factionHint,
                                    const char* reasonTag, bool killedPlayer) {
    for (int i = 0; i < static_cast<int>(g_rivals.size()); ++i) {
        if (g_rivals[i].category == category && g_rivals[i].modelKey == modelKey) {
            RivalProfile& r = g_rivals[i];
            if (killedPlayer) {
                r.killsOnPlayer += 1;
                r.rank = (r.rank < 4) ? (r.rank + 1) : 4;
                r.revenge = (r.revenge + 25 > 100) ? 100 : (r.revenge + 25);
            } else {
                r.scars += 1;
                r.revenge = (r.revenge + 15 > 100) ? 100 : (r.revenge + 15);
            }
            r.encounters += 1;
            r.weaponKey = weaponForRank(r.category, r.rank);
            corePushEvent(r.id, killedPlayer ? "rancor" : "dano_grave", reasonTag);
            coreSaveAll();
            return i;
        }
    }

    // Respeita limite fixo de no maximo 3 NPCs especificos nas Operacoes Ilegais
    if (category == CAT_ILLEGAL_OP) {
        int opCount = 0;
        for (const auto& r : g_rivals) if (r.category == CAT_ILLEGAL_OP) ++opCount;
        if (opCount >= kMaxIllegalOpRivals) {
            int idx = findMatchingIllegalOpRivalIdx(modelKey, territory, factionHint);
            if (idx >= 0) {
                RivalProfile& r = g_rivals[idx];
                if (killedPlayer) {
                    r.killsOnPlayer += 1;
                    r.rank = (r.rank < 4) ? (r.rank + 1) : 4;
                    r.revenge = (r.revenge + 25 > 100) ? 100 : (r.revenge + 25);
                } else {
                    r.scars += 1;
                    r.revenge = (r.revenge + 15 > 100) ? 100 : (r.revenge + 15);
                }
                r.encounters += 1;
                r.weaponKey = weaponForRank(r.category, r.rank);
                corePushEvent(r.id, killedPlayer ? "rancor" : "dano_grave", reasonTag);
                coreSaveAll();
                return idx;
            }
        }
    }

    size_t capNemeses = static_cast<size_t>(clampIntVal(g_cfgMaxActiveNemeses, 3, 24));
    while (g_rivals.size() >= capNemeses) {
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
    nr.id = g_nextRivalId++;
    nr.category = category;
    nr.territory = territory;
    nr.temperament = static_cast<int>((nr.id ^ modelKey) % 4);

    if (category == CAT_POLICE) {
        nr.name = kCopNames[nr.id % (sizeof(kCopNames) / sizeof(kCopNames[0]))];
        nr.faction = factionHint.empty() ? "VCPD" : factionHint;
        nr.modelKey = modelKey ? modelKey : kModelCopMale;
    } else if (category == CAT_SHOP) {
        nr.name = kShopNames[nr.id % (sizeof(kShopNames) / sizeof(kShopNames[0]))];
        nr.faction = factionHint.empty() ? "Lojas & Seguranca" : factionHint;
        nr.modelKey = modelKey ? modelKey : kModelAmmuCity;
    } else if (category == CAT_STREET) {
        nr.name = kStreetNames[nr.id % (sizeof(kStreetNames) / sizeof(kStreetNames[0]))];
        nr.faction = factionHint.empty() ? (std::string("Rua (") + territoryName(territory) + ")") : factionHint;
        nr.modelKey = modelKey ? modelKey : kModelStreetCrimC;
    } else if (category == CAT_ILLEGAL_OP) {
        nr.name = kIllegalOpNames[nr.id % (sizeof(kIllegalOpNames) / sizeof(kIllegalOpNames[0]))];
        nr.faction = factionHint.empty() ? "Operacao Ilegal" : factionHint;
        nr.modelKey = modelKey ? modelKey : kModelKoltL;
    } else if (category == CAT_MISSION) {
        nr.name = kMissionNames[nr.id % (sizeof(kMissionNames) / sizeof(kMissionNames[0]))];
        nr.faction = factionHint.empty() ? "Missao de Historia" : factionHint;
        nr.modelKey = modelKey ? modelKey : kModelCsDirtyCop1;
    } else {
        nr.name = kGangNames[nr.id % (sizeof(kGangNames) / sizeof(kGangNames[0]))];
        nr.faction = factionHint.empty() ? territoryGangName(territory) : factionHint;
        nr.modelKey = modelKey ? modelKey : territoryBaseModel(territory);
    }

    nr.rank = killedPlayer ? 2 : 1;
    nr.weaponKey = weaponForRank(nr.category, nr.rank);
    nr.revenge = killedPlayer ? 55 : 40;
    nr.encounters = 1;
    nr.scars = killedPlayer ? 0 : 1;
    nr.killsOnPlayer = killedPlayer ? 1 : 0;

    g_rivals.push_back(nr);
    int newIdx = static_cast<int>(g_rivals.size()) - 1;
    corePushEvent(nr.id, killedPlayer ? "rancor" : "dano_grave", reasonTag);
    pushNews(std::string(tr("[NOVO RIVAL] ", "[NEW RIVAL] ", "[NUEVO RIVAL] ", "[NOUVEAU RIVAL] ", "[NEUER RIVALE] ")) + nr.name + " (" + nr.faction + " | " + temperamentLabel(nr.temperament) + ")");
    coreSaveAll();
    return newIdx;
}

static int buffRivalPed(Ped ped, const RivalProfile& r) {
    int maxHp = 200 + (r.rank - 1) * 90 + (r.temperament == TEMP_AGGRESSIVE ? 40 : 0);
    if (nativeExists(0x7A68274AE9918309ull)) {
        ENTITY::SET_ENTITY_MAX_HEALTH(ped, maxHp);
    }
    ENTITY::SET_ENTITY_HEALTH(ped, maxHp, Entity{}, FALSE, FALSE);
    return maxHp;
}

static bool promoteLoadedMapNpcToActiveNemesis(bool silentIfNone) {
    Ped me = PLAYER::PLAYER_PED_ID();
    if (!nativeExists(0x58807E9B3CC54789ull)) return false;

    Vector3 pos = ENTITY::GET_ENTITY_COORDS(me, TRUE);
    int terr = detectTerritoryFromCoords(pos);
    int wanted = PLAYER::GET_PLAYER_WANTED_LEVEL(me);

    Ped target{};
    BOOL found = PED::GET_CLOSEST_PED(pos, 35.0f, TRUE, TRUE,
                                      reinterpret_cast<uint64_t>(&target),
                                      FALSE, TRUE, -1, 0);
    if (!found || !ENTITY::DOES_ENTITY_EXIST(target) || target == me || ENTITY::IS_ENTITY_DEAD(target)) {
        if (!silentIfNone) showNotification(tr(
            "Nemesis: nenhum NPC vivo carregado perto de voce.",
            "Nemesis: no live loaded NPC found near you.",
            "Nemesis: ningun NPC vivo cargado cerca de ti.",
            "Nemesis: aucun PNJ vivant trouve pres de vous.",
            "Nemesis: kein lebender NPC in deiner Naehe."
        ));
        return false;
    }

    clearActiveRival(false);

    uint64_t mk = getEntityModel64(target);
    bool isMiss = isMissionEntitySafe(target);
    int cat = CAT_STREET;
    int rTerr = terr;
    std::string facHint;
    classifyModel(mk, isMiss, wanted, terr, cat, rTerr, facHint);

    int idx = promoteOrCaptureWorldNpc(mk, cat, rTerr, facHint, "npc_carregado_promovido_ao_vivo", false);
    RivalProfile& r = g_rivals[idx];

    g_activeMaxHp = buffRivalPed(target, r);
    giveWeapon(target, weaponForRank(r.category, r.rank));
    if (nativeExists(0xF8453B7B0E991B7Bull)) {
        TASK::TASK_COMBAT_PED(target, me, 0, 0, 16, 0);
    }

    g_activeMarker = mapMarkerAddForEntity(target, VH_MARKER_OBJECTIVE);
    g_activePed = target;
    g_activeRivalIdx = idx;
    g_activeFleeing = false;

    char msg[220];
    std::snprintf(msg, sizeof(msg), tr(
        "NPC DO MAPA VIROU NEMESIS: %s (%s | %s)!",
        "MAP NPC BECAME NEMESIS: %s (%s | %s)!",
        "NPC DEL MAPA ES NEMESIS: %s (%s | %s)!",
        "PNJ DE CARTE DEVIENT NEMESIS: %s (%s | %s)!",
        "KARTEN-NPC WURDE NEMESIS: %s (%s | %s)!"
    ), r.name.c_str(), r.faction.c_str(), temperamentLabel(r.temperament));
    showNotification(msg);
    logLine((std::string("[NemesisMod] ") + msg).c_str());
    return true;
}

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
        float gz = raw.z;
        Vector3 normal{};
        // Checa apenas +2.5m acima do nivel da rua (nunca +18m) para evitar spawn em telhados
        if (MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(Vector3{raw.x, raw.y, raw.z + 2.5f}, reinterpret_cast<uint64_t>(&gz), reinterpret_cast<uint64_t>(&normal)) &&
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
        float dx = candidate.x - myPos.x;
        float dy = candidate.y - myPos.y;
        float d2 = dx * dx + dy * dy;
        if (snapped && d2 >= 120.0f && std::fabs(candidate.z - myPos.z) <= 2.5f) {
            outPos = candidate;
            outHeading = std::atan2(myPos.x - candidate.x, myPos.y - candidate.y) * 57.2957795f;
            return;
        }
    }
    outPos = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me, Vector3{randFloat(-5.0f, 5.0f), minDist, 0.0f});
    if (!snapToSafeGround(outPos, outPos)) {
        outPos.z = myPos.z;
    }
    outHeading = myHeading + 180.0f;
}

static void spawnRivalByCategory(int wantCategory, bool isAutomatic) {
    Ped me = PLAYER::PLAYER_PED_ID();
    Vector3 myPos = ENTITY::GET_ENTITY_COORDS(me, TRUE);
    int curTerr = detectTerritoryFromCoords(myPos);

    int idx = pickBestRivalIdx(wantCategory, curTerr);
    if (idx < 0) {
        if (!isAutomatic) showNotification(tr(
            "Nemesis: nenhum rival disponivel nessa categoria.",
            "Nemesis: no rival available in this category.",
            "Nemesis: ningun rival disponible en esta categoria.",
            "Nemesis: aucun rival disponible dans cette categorie.",
            "Nemesis: kein Rivale in dieser Kategorie verfuegbar."
        ));
        return;
    }

    RivalProfile& r = g_rivals[idx];
    Ped spawned{};
    bool reusedLoadedNpc = false;

    // Pool Organico: procura um NPC REAL ja carregado pelo jogo na area (nunca NPC de missao)
    if (nativeExists(0x8173B594DC070A03ull)) {
        struct { int count; int pad; Entity peds[24]; } nearBuf{};
        nearBuf.count = 24;
        PED::GET_PED_NEARBY_PEDS(me, reinterpret_cast<uint64_t>(&nearBuf), -1);
        int wantedNow = PLAYER::GET_PLAYER_WANTED_LEVEL(me);
        int foundN = (nearBuf.count > 0 && nearBuf.count <= 24) ? nearBuf.count : 24;
        Ped fallbackStreet{};
        for (int i = 0; i < foundN; ++i) {
            Ped cand = nearBuf.peds[i];
            if (!ENTITY::DOES_ENTITY_EXIST(cand) || cand == me || isPedDefeated(cand)) continue;
            if (isMissionEntitySafe(cand) || findAllyByPed(cand) != nullptr) continue;
            uint64_t cmk = getEntityModel64(cand);
            int ccat = CAT_STREET, cterr = curTerr;
            std::string cfac;
            classifyModel(cmk, false, wantedNow, curTerr, ccat, cterr, cfac);
            if (ccat == r.category || (r.category == CAT_POLICE && cmk == r.modelKey)) {
                spawned = cand;
                reusedLoadedNpc = true;
                break;
            }
            if (!ENTITY::DOES_ENTITY_EXIST(fallbackStreet) && ccat == CAT_STREET &&
                (r.category == CAT_GANG || r.category == CAT_STREET)) {
                fallbackStreet = cand;
            }
        }
        if (!reusedLoadedNpc && isAutomatic && ENTITY::DOES_ENTITY_EXIST(fallbackStreet)) {
            spawned = fallbackStreet;
            reusedLoadedNpc = true;
        }
    }

    // Emboscadas automaticas NUNCA criam inimigos do nada em telhados/spas: vinculam apenas NPC real carregado.
    if (isAutomatic && !reusedLoadedNpc) {
        return;
    }

    clearActiveRival(false);

    Vector3 at = ENTITY::DOES_ENTITY_EXIST(spawned) ? ENTITY::GET_ENTITY_COORDS(spawned, TRUE) : Vector3{};
    float spawnHeading = 0.0f;
    if (!reusedLoadedNpc) {
        findSmartSpawnCoord(me, isAutomatic, at, spawnHeading);
        uint64_t spawnModelKey = effectiveModelForRival(r);
        if (!spawnPed(spawnModelKey, at, spawnHeading, &spawned)) {
            findSmartSpawnCoord(me, false, at, spawnHeading);
            uint64_t fallback = (r.category == CAT_POLICE)     ? kModelCopMale
                              : (r.category == CAT_SHOP)       ? kModelAmmuCity
                              : (r.category == CAT_STREET)     ? kModelStreetCrimC
                              : (r.category == CAT_ILLEGAL_OP) ? kModelKoltL
                              : (r.category == CAT_MISSION)    ? kModelCsDirtyCop1
                                                               : territoryBaseModel(curTerr);
            if (!spawnPed(fallback, at, spawnHeading, &spawned)) {
                logLine("[NemesisMod] spawnPed recusado pelo jogo.");
                if (!isAutomatic) pushNativePopup("LEONIDA NEMESIS", "Spawn indisponivel", "Tente em uma area aberta.", leonida::kColNemesisHostile, 3500);
                return;
            }
        }
    }

    g_activeMaxHp = buffRivalPed(spawned, r);
    giveWeapon(spawned, weaponForRank(r.category, r.rank));
    if (nativeExists(0xF8453B7B0E991B7Bull)) {
        TASK::TASK_COMBAT_PED(spawned, me, 0, 0, 16, 0);
    }

    int escortCount = (!isAutomatic && r.rank >= 4) ? 1 : 0;
    uint64_t escortModel = (r.category == CAT_POLICE)     ? kModelCopBike
                         : (r.category == CAT_SHOP)       ? kModelBouncerHigh
                         : (r.category == CAT_STREET)     ? kModelStreetCrimC
                         : (r.category == CAT_ILLEGAL_OP) ? kModelKoltG
                         : (r.category == CAT_MISSION)    ? kModelCsDirtyCop2
                                                          : territoryBaseModel(r.territory);
    for (int e = 0; e < escortCount; ++e) {
        float ox = (e == 0) ? -3.0f : 3.0f;
        float oy = randFloat(-2.5f, 2.5f);
        Vector3 ePos{};
        snapToSafeGround(Vector3{at.x + ox, at.y + oy, at.z + 0.5f}, ePos);
        Ped escort{};
        if (spawnPed(escortModel, ePos, spawnHeading, &escort)) {
            giveWeapon(escort, (r.category == CAT_POLICE) ? kWeaponPistol : kWeaponSmg);
            if (nativeExists(0xF8453B7B0E991B7Bull)) {
                TASK::TASK_COMBAT_PED(escort, me, 0, 0, 16, 0);
            }
            g_escortPeds.push_back(escort);
        }
    }

    g_activeMarker = mapMarkerAddForEntity(spawned, VH_MARKER_OBJECTIVE);
    g_activePed = spawned;
    g_activeRivalIdx = idx;
    g_activeFleeing = false;
    r.encounters += 1;

    ULONGLONG now = GetTickCount64();
    g_nextAmbushJitterMs = static_cast<ULONGLONG>(nextRand64() % 25000ull);
    if (wantCategory == CAT_POLICE) g_lastPoliceAmbushMs = now;
    else if (wantCategory == CAT_GANG) g_lastGangAmbushMs = now;
    else if (wantCategory == CAT_ILLEGAL_OP || wantCategory == CAT_MISSION) g_lastOpAmbushMs = now;
    else g_lastCivilAmbushMs = now;

    corePushEvent(r.id, "rancor", "encontro_nemesis_iniciado");
    coreSaveAll();

    char msg[220];
    std::snprintf(
        msg, sizeof(msg),
        "%s NEMESIS: %s (%s | %s)%s",
        categoryLabel(r.category),
        r.name.c_str(),
        r.faction.c_str(),
        temperamentLabel(r.temperament),
        escortCount > 0 ? tr(" + ESCOLTA!", " + ESCORT!", " + ESCOLTA!", " + ESCORTE!", " + ESKORTE!") : "!"
    );
    pushNativePopup(r.category == CAT_POLICE ? "POLICIA NEMESIS" : "LEONIDA NEMESIS",
                    r.name + " (" + r.faction + ")",
                    std::string(temperamentLabel(r.temperament)) + (escortCount > 0 ? " + Escolta" : (reusedLoadedNpc ? " | NPC do mapa" : "")),
                    r.category == CAT_POLICE ? leonida::kColPolice : leonida::kColNemesisHostile, 5000);
    logLine((std::string("[NemesisMod] ") + msg).c_str());
}

static void pruneAndCoolProvokedNpcs(ULONGLONG now) {
    for (size_t i = 0; i < g_provokedNpcs.size(); ) {
        auto& s = g_provokedNpcs[i];
        if (!ENTITY::DOES_ENTITY_EXIST(s.ped) || ENTITY::IS_ENTITY_DEAD(s.ped) || (now - s.lastTouchMs > 120000)) {
            g_provokedNpcs.erase(g_provokedNpcs.begin() + i);
            continue;
        }
        // v1.0 Esfriamento natural suave (-8% a cada 5s)
        if (!s.turnedHostile && s.anger > 0 && (now - s.lastTouchMs >= 5000) && (now - s.lastDecayMs >= 5000)) {
            s.lastDecayMs = now;
            s.anger = (s.anger > 8) ? (s.anger - 8) : 0;
        }
        ++i;
    }
    for (size_t i = 0; i < g_allies.size(); ) {
        if (!ENTITY::DOES_ENTITY_EXIST(g_allies[i].ped) || ENTITY::IS_ENTITY_DEAD(g_allies[i].ped)) {
            if (g_allies[i].markerId >= 0) mapMarkerRemove(g_allies[i].markerId);
            g_allies.erase(g_allies.begin() + i);
            continue;
        }
        ++i;
    }
}

static ProvokedNpcState* findProvokedState(Ped p) {
    for (auto& s : g_provokedNpcs) {
        if (s.ped == p) return &s;
    }
    return nullptr;
}

static void applyDefuseToPed(Ped target, Ped me, ULONGLONG now) {
    if (!ENTITY::DOES_ENTITY_EXIST(target) || target == me || isPedDefeated(target)) return;
    if (isMissionEntitySafe(target)) return;
    pruneAndCoolProvokedNpcs(now);

    // Se for o rival ativo (ja hostil), tenta acalmar reduzindo o rancor ate ele baixar a guarda
    if (g_activeRivalIdx >= 0 && g_activeRivalIdx < static_cast<int>(g_rivals.size()) && target == g_activePed) {
        RivalProfile& r = g_rivals[g_activeRivalIdx];
        r.revenge = (r.revenge > 18) ? (r.revenge - 18) : 0;
        if (r.revenge <= 20) {
            if (nativeExists(0xE9500D321E10C3EDull)) {
                TASK::CLEAR_PED_TASKS(target, TRUE, FALSE);
            }
            ProvokedNpcState* st = findProvokedState(target);
            if (!st) {
                if (g_provokedNpcs.size() >= 16) g_provokedNpcs.erase(g_provokedNpcs.begin());
                g_provokedNpcs.push_back({target, 0, now, now, false, true});
            } else {
                st->anger = 0;
                st->turnedHostile = false;
                st->calmed = true;
                st->lastTouchMs = now;
            }
            char msg[200];
            std::snprintf(msg, sizeof(msg), tr(
                "AMENIZADO: %s baixou a arma e ficou de boa com voce!",
                "DEFUSED: %s stood down and is cool with you now!",
                "CALMADO: %s bajo el arma y esta tranquilo contigo!",
                "APAISE: %s a baisse son arme et s'est calme!",
                "BESCHWICHTIGT: %s senkt die Waffe und ist entspannt!"
            ), r.name.c_str());
            pushNews(std::string(tr("[ACALMADO] ", "[DEFUSED] ", "[CALMADO] ", "[APAISE] ", "[BERUHIGT] ")) + r.name + " (" + r.faction + ")");
            coreSaveAll();
            clearActiveRival(false);
            showNotification(msg);
        } else {
            char msg[190];
            std::snprintf(msg, sizeof(msg), tr(
                "Amenizando %s... (Rancor: %d — aperte Y de novo)",
                "Defusing %s... (Grudge: %d — press Y again)",
                "Calmando a %s... (Rencor: %d — pulsa Y otra vez)",
                "Apaisement de %s... (Rancune: %d — appuyez sur Y)",
                "Beruhige %s... (Groll: %d — Y erneut druecken)"
            ), r.name.c_str(), r.revenge);
            showNotification(msg);
        }
        return;
    }

    ProvokedNpcState* st = findProvokedState(target);
    uint64_t tmk = getEntityModel64(target);
    int tcat = CAT_STREET, tterr = 0;
    std::string tfac;
    classifyModel(tmk, isMissionEntitySafe(target), PLAYER::GET_PLAYER_WANTED_LEVEL(me), 0, tcat, tterr, tfac);

    if (!st || st->anger == 0) {
        if (!st) {
            if (g_provokedNpcs.size() >= 16) g_provokedNpcs.erase(g_provokedNpcs.begin());
            g_provokedNpcs.push_back({target, 0, now, now, false, true});
        } else {
            st->calmed = true;
            st->lastTouchMs = now;
        }
        // v1.0 Amizade Seletiva: somente Policia e Lojistas podem virar Aliados
        if (tcat == CAT_POLICE || tcat == CAT_SHOP) {
            AllyNpc* ally = findAllyByPed(target);
            if (!ally) {
                if (g_allies.size() >= 10) {
                    if (g_allies.front().markerId >= 0) mapMarkerRemove(g_allies.front().markerId);
                    g_allies.erase(g_allies.begin());
                }
                g_allies.push_back(AllyNpc{target, tmk, tcat, 25, -1, 0});
                ally = &g_allies.back();
            } else {
                ally->friendship = (ally->friendship + 25 > 100) ? 100 : (ally->friendship + 25);
            }
            if (ally->friendship >= 60 && ally->markerId < 0) {
                ally->markerId = mapMarkerAddForEntity(target, VH_MARKER_FRIENDLY);
                adjustHonor(+3, "Nova amizade feita");
                pushNativePopup("ALIADO", tcat == CAT_POLICE ? "Policial Amigo!" : "Lojista Amigo!",
                                "Vai te defender de agressores na rua (bolinha azul).",
                                leonida::kColNemesisAlly, 4200, true);
            } else {
                char b[96];
                std::snprintf(b, sizeof(b), "Amizade: %d%% (60%% para virar aliado)", ally->friendship);
                pushNativePopup("AMIZADE", tcat == CAT_POLICE ? "Policial simpatico" : "Lojista simpatico", b,
                                leonida::kColNemesisAlly, 2600, false);
            }
        } else {
            adjustHonor(+1, nullptr);
            pushNativePopup("INTERACAO", "NPC Amenizado", "Ficou de boa com voce.", leonida::kColHonorGood, 2400, false);
        }
        return;
    }

    // Fase 2: Cancelar chamada policial pendente se o jogador acalmar o NPC a tempo
    for (size_t i = 0; i < g_pendingPoliceCalls.size(); ) {
        if (g_pendingPoliceCalls[i].caller == target) {
            g_pendingPoliceCalls.erase(g_pendingPoliceCalls.begin() + i);
            pushNativePopup("CHAMADA IMPEDIDA", "Denuncia cancelada!", "Voce acalmou o NPC antes da policia atender.",
                            leonida::kColHonorGood, 3000, true);
        } else {
            ++i;
        }
    }

    st->lastTouchMs = now;
    st->anger = (st->anger > 25) ? (st->anger - 25) : 0;
    if (st->anger == 0) {
        st->calmed = true;
        st->turnedHostile = false;
        if (nativeExists(0xE9500D321E10C3EDull)) {
            TASK::CLEAR_PED_TASKS(target, TRUE, FALSE);
        }
        adjustHonor(+2, nullptr);
        pushNativePopup("INTERACAO", "NPC Acalmado", "A tensao baixou e ele ficou de boa.", leonida::kColHonorGood, 2600, false);
    } else {
        char msg[140];
        std::snprintf(msg, sizeof(msg), "%s (%d%%)", angerStageLabel(st->anger, st->calmed), st->anger);
        pushNativePopup("AMENIZANDO", "Acalmando NPC...", msg, leonida::kColHonorGood, 2200, false);
    }
}

static void applyProvocationToPed(Ped target, Ped me, int curTerr, int wanted, int deltaAnger, ULONGLONG now) {
    if (!g_cfgProvokeEnabled) return;
    if (!ENTITY::DOES_ENTITY_EXIST(target) || target == me || isPedDefeated(target)) return;
    // Nunca provoca NPCs de missao/golpe da historia nem dentro de interiores/lojas
    if (isMissionEntitySafe(target) || isPlayerInSafeInterior(me)) return;
    if (g_activeRivalIdx >= 0 && target == g_activePed) return;

    pruneAndCoolProvokedNpcs(now);
    ProvokedNpcState* st = findProvokedState(target);
    if (!st) {
        if (g_provokedNpcs.size() >= 16) g_provokedNpcs.erase(g_provokedNpcs.begin());
        g_provokedNpcs.push_back({target, 0, now, now, false, false});
        st = &g_provokedNpcs.back();
    }
    if (st->turnedHostile) return;

    int prevAnger = st->anger;
    st->calmed = false;
    st->anger = (st->anger + deltaAnger > 100) ? 100 : (st->anger + deltaAnger);
    st->lastTouchMs = now;
    st->lastDecayMs = now;

    // Fase nao-hostil: encara o jogador, mas NAO marca no mapa!
    if (st->anger < 100) {
        if (st->anger >= 30 && nativeExists(0xEEACAC53A52DC2BFull)) {
            TASK::TASK_TURN_PED_TO_FACE_ENTITY(target, me, 3000, 0.0f, 0.0f, 0.0f);
        }
        // Fase 3: Efeito Lenda Viva — NPCs comuns/gangues de baixo escalao fogem ao reconhecer sua infamia
        if (g_cfgLivingLegend && deltaAnger >= 8 && prevAnger < 35 && st->anger >= 20 &&
            (g_killsGangs[curTerr] >= 4 || g_killsPolice >= 4 || g_honor <= -40)) {
            uint64_t lmk = getEntityModel64(target);
            int lcat = CAT_STREET, lterr = curTerr;
            std::string lfac;
            classifyModel(lmk, isMissionEntitySafe(target), wanted, curTerr, lcat, lterr, lfac);
            if ((lcat == CAT_STREET || lcat == CAT_GANG) && (nextRand64() % 100) < 55) {
                st->calmed = true;
                st->anger = 0;
                if (nativeExists(0x9202831602BAE8A5ull)) {
                    TASK::TASK_FLEE_PED(target, me, 0, -1);
                }
                pushNativePopup("LENDA VIVA", "NPC te reconheceu e fugiu!",
                                "Sua reputacao em Leonida causou panico.",
                                leonida::kColHonorBad, 3200, true);
                return;
            }
        }
        bool crossedAnnoyed = (prevAnger < 35 && st->anger >= 35);
        bool crossedFurious = (prevAnger < 70 && st->anger >= 70);
        if (crossedAnnoyed || crossedFurious) {
            char msg[150];
            std::snprintf(msg, sizeof(msg), "%s (%d%%) | Y / LT+A: Amenizar", angerStageLabel(st->anger), st->anger);
            pushNativePopup("TENSAO", "NPC Provocado", msg, leonida::kColHonorBad, 2400, false);
        }
        return;
    }

    // Atingiu HOSTIL (100%)
    st->turnedHostile = true;
    adjustHonor(-4, nullptr);

    uint64_t mk = getEntityModel64(target);
    bool isMiss = isMissionEntitySafe(target);
    int cat = CAT_STREET;
    int rTerr = curTerr;
    std::string facHint;
    classifyModel(mk, isMiss, wanted, curTerr, cat, rTerr, facHint);

    // v1.0 Lojista hostil bloqueia compras
    if (cat == CAT_SHOP) {
        banShopModel(mk);
    }

    // Fase 2: Janela interrompivel (3.5s) para chamada policial em vez de 1 estrela instantanea
    if ((cat == CAT_STREET || cat == CAT_SHOP) && (g_killsStreet >= 2 || g_killsShop >= 1 || g_honor <= -20)) {
        if (nativeExists(0x9202831602BAE8A5ull)) {
            TASK::TASK_FLEE_PED(target, me, 0, -1);
        }
        bool alreadyCalling = false;
        for (const auto& pc : g_pendingPoliceCalls) {
            if (pc.caller == target) { alreadyCalling = true; break; }
        }
        if (!alreadyCalling) {
            if (g_pendingPoliceCalls.size() >= 6) g_pendingPoliceCalls.erase(g_pendingPoliceCalls.begin());
            g_pendingPoliceCalls.push_back(PendingPoliceCall{target, cat, facHint, now + static_cast<ULONGLONG>(g_cfgCallWindowMs)});
        }
        char callBody[140];
        std::snprintf(callBody, sizeof(callBody), "Impeca ou acalme (Y) em %.1fs para evitar 1 Estrela!",
                      static_cast<float>(g_cfgCallWindowMs) / 1000.0f);
        pushNativePopup("LIGANDO P/ POLICIA", cat == CAT_SHOP ? "Lojista chamando a policia!" : "Civil chamando a policia!",
                        callBody, leonida::kColPolice, static_cast<ULONGLONG>(g_cfgCallWindowMs), true);
        return;
    }

    clearActiveRival(false);
    int idx = promoteOrCaptureWorldNpc(mk, cat, rTerr, facHint, "provocado_ate_hostil", false);
    RivalProfile& r = g_rivals[idx];

    g_activeMaxHp = buffRivalPed(target, r);
    giveWeapon(target, weaponForRank(r.category, r.rank));
    if (nativeExists(0xF8453B7B0E991B7Bull)) {
        TASK::TASK_COMBAT_PED(target, me, 0, 0, 16, 0);
    }
    g_activeMarker = mapMarkerAddForEntity(target, VH_MARKER_OBJECTIVE);
    g_activePed = target;
    g_activeRivalIdx = idx;
    g_activeFleeing = false;
    g_activeFarSinceMs = 0;

    pushNews(std::string("[HOSTIL] ") + r.name + " (" + dynamicTitleForRival(r) + ")");
    pushNativePopup("HOSTIL", r.name + " - " + dynamicTitleForRival(r), r.faction + " | Marcado no mapa",
                    leonida::kColNemesisHostile, 4000, true);
    logLine((std::string("[NemesisMod] HOSTIL: ") + r.name).c_str());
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
    if (!hasTarget || !ENTITY::DOES_ENTITY_EXIST(aimed) || aimed == me) return Entity{};
    if (nativeExists(0xD225B15A307E896Eull) && !ENTITY::IS_ENTITY_A_PED(aimed)) return Entity{};
    if (ENTITY::IS_ENTITY_DEAD(aimed)) return Entity{};
    return aimed;
}

static Ped resolveInteractionTarget(Ped me, const Vector3& myPos, Entity aimed) {
    if (ENTITY::DOES_ENTITY_EXIST(aimed)) return aimed;
    if (nativeExists(0x58807E9B3CC54789ull)) {
        Ped nearest{};
        BOOL found = PED::GET_CLOSEST_PED(myPos, 10.0f, TRUE, TRUE,
                                          reinterpret_cast<uint64_t>(&nearest),
                                          FALSE, TRUE, -1, 0);
        if (found && ENTITY::DOES_ENTITY_EXIST(nearest) && nearest != me && !ENTITY::IS_ENTITY_DEAD(nearest)) {
            return nearest;
        }
    }
    return Ped{};
}

// Fase 2: Chamada policial interrompivel (janela de g_cfgCallWindowMs)
static void tickPendingPoliceCalls(Ped me, int wanted, ULONGLONG now) {
    if (g_pendingPoliceCalls.empty()) return;
    for (size_t i = 0; i < g_pendingPoliceCalls.size(); ) {
        const PendingPoliceCall& pc = g_pendingPoliceCalls[i];
        if (!ENTITY::DOES_ENTITY_EXIST(pc.caller) || isPedDefeated(pc.caller)) {
            pushNativePopup("CHAMADA IMPEDIDA", "Denuncia silenciada!",
                            "Voce impediu a ligacao antes da policia atender.",
                            leonida::kColHonorGood, 2800, true);
            g_pendingPoliceCalls.erase(g_pendingPoliceCalls.begin() + i);
            continue;
        }
        if (now >= pc.triggerAtMs) {
            if (wanted < 1 && nativeExists(0x88C97E5E37D82C5Full)) {
                PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(me, 1);
            }
            pushNativePopup("POLICIA ACIONADA", pc.category == CAT_SHOP ? "Lojista chamou a policia!" : "Civil chamou a policia!",
                            pc.category == CAT_SHOP ? "1 Estrela | Compras bloqueadas nesta loja." : "1 Estrela | Denuncia concluida.",
                            leonida::kColPolice, 4000, true);
            pushNews(std::string("[DENUNCIA] ") + pc.facHint + " ligou para a policia (1 estrela)");
            g_pendingPoliceCalls.erase(g_pendingPoliceCalls.begin() + i);
            continue;
        }
        ++i;
    }
}

// Fase 2: Esquecimento Gradual / Memory Decay ligado ao relogio do jogo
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
        if (diff >= g_cfgMemoryDecayHours) {
            elapsedHours = diff;
            g_lastDecayClockHours = curTotal;
            g_lastDecayRealMs = now;
        }
    }
    // Fallback por tempo real se o relogio nao avancar (1h in-game ~ 2 min reais)
    ULONGLONG fallbackMs = static_cast<ULONGLONG>(g_cfgMemoryDecayHours) * 120000ULL;
    if (elapsedHours == 0 && g_lastDecayRealMs > 0 && (now - g_lastDecayRealMs >= fallbackMs)) {
        elapsedHours = g_cfgMemoryDecayHours;
        g_lastDecayRealMs = now;
    }
    if (elapsedHours <= 0) return;

    bool changed = false;
    for (size_t i = 0; i < g_rivals.size(); ++i) {
        if (static_cast<int>(i) == g_activeRivalIdx) continue;
        if (g_rivals[i].revenge > 10) {
            g_rivals[i].revenge = (g_rivals[i].revenge - 8 < 10) ? 10 : (g_rivals[i].revenge - 8);
            changed = true;
        }
    }
    if (g_killsPolice > 0)    { --g_killsPolice; changed = true; }
    if (g_killsShop > 0)      { --g_killsShop; changed = true; }
    if (g_killsStreet > 0)    { --g_killsStreet; changed = true; }
    if (g_killsIllegalOp > 0) { --g_killsIllegalOp; changed = true; }
    if (g_killsMission > 0)   { --g_killsMission; changed = true; }
    for (int t = 0; t < 5; ++t) {
        if (g_killsGangs[t] > 0) { --g_killsGangs[t]; changed = true; }
    }
    if (!g_bannedShopModels.empty()) {
        g_bannedShopModels.erase(g_bannedShopModels.begin());
        saveHonorFile();
        changed = true;
    }
    if (changed) {
        coreSaveAll();
        logLine("[NemesisMod] Memory Decay aplicado: rancores e tensao de faccoes esfriaram.");
    }
}

// Fase 3: Tregua / Redencao (esfria faccoes, limpa bloqueios de lojas e baixa rancor)
static void performTruceAndRedemption() {
    for (auto& r : g_rivals) {
        r.revenge = (r.revenge - 30 < 10) ? 10 : (r.revenge - 30);
    }
    g_killsPolice /= 2;
    g_killsShop /= 2;
    g_killsStreet /= 2;
    g_killsIllegalOp /= 2;
    g_killsMission /= 2;
    for (int t = 0; t < 5; ++t) g_killsGangs[t] /= 2;
    g_bannedShopModels.clear();
    g_pendingPoliceCalls.clear();
    if (g_honor < 0) adjustHonor(+10, nullptr);
    saveHonorFile();
    coreSaveAll(true);
    pushNews(tr("[TREGUA] Tensao com faccoes e lojas esfriada.", "[TRUCE] Faction & shop heat cooled down.",
                "[TREGUA] Tension con bandas y tiendas calmada.", "[TREVE] Tensions apaisees.", "[WAFFENRUHE] Spannung abgebaut."));
    pushNativePopup("TREGUA / REDENCAO", "Faccoes esfriadas e lojas liberadas!",
                    "Rancor reduzido e bloqueios de lojas removidos.",
                    leonida::kColHonorGood, 3600, true);
}

static void monitorWorldAndNemesis() {
    Ped me = PLAYER::PLAYER_PED_ID();
    bool playerDead = ENTITY::IS_ENTITY_DEAD(me) != FALSE;
    int wanted = PLAYER::GET_PLAYER_WANTED_LEVEL(me);
    Vector3 myPos = ENTITY::GET_ENTITY_COORDS(me, TRUE);
    int curTerr = detectTerritoryFromCoords(myPos);
    ULONGLONG now = GetTickCount64();
    bool inInterior = isPlayerInSafeInterior(me);

    // Tick leve (60+ FPS): chamadas policiais interrompiveis, input T/Y e bloqueio de loja
    tickPendingPoliceCalls(me, wanted, now);

    // 0. Interacao com NPC: Provocar/Ameacar (T ou LT+X), Amenizar (Y ou LT+A) ou mirar continuamente (lento)
    if (!playerDead && !g_menuOpen) {
        pollGamepadInteractions(now);
        Entity aimed = getPlayerAimedPed(me);
        if (g_pendingDefuse) {
            g_pendingDefuse = false;
            g_lastAimProvokeMs = now;
            Ped target = resolveInteractionTarget(me, myPos, aimed);
            if (ENTITY::DOES_ENTITY_EXIST(target)) {
                applyDefuseToPed(target, me, now);
            }
        } else if (g_pendingProvoke) {
            g_pendingProvoke = false;
            if (g_cfgProvokeEnabled && !inInterior && (now - g_lastManualProvokeMs >= 1200)) {
                g_lastManualProvokeMs = now;
                Ped target = resolveInteractionTarget(me, myPos, aimed);
                if (ENTITY::DOES_ENTITY_EXIST(target) && !isMissionEntitySafe(target)) {
                    applyProvocationToPed(target, me, curTerr, wanted, 8, now);
                }
            }
        } else if (g_cfgProvokeEnabled && !inInterior && ENTITY::DOES_ENTITY_EXIST(aimed) &&
                   !isMissionEntitySafe(aimed) && (now - g_lastAimProvokeMs >= 6500)) {
            g_lastAimProvokeMs = now;
            applyProvocationToPed(aimed, me, curTerr, wanted, 2, now);
        }
    }

    // 0b. Lojista hostil perto (<= 4.5m): bloqueia E/F a cada frame para impedir compra
    if (!playerDead && !g_bannedShopModels.empty() && nativeExists(0x58807E9B3CC54789ull)) {
        Ped nearShop{};
        if (PED::GET_CLOSEST_PED(myPos, 4.5f, TRUE, TRUE, reinterpret_cast<uint64_t>(&nearShop), FALSE, TRUE, -1, 0) &&
            ENTITY::DOES_ENTITY_EXIST(nearShop) && !ENTITY::IS_ENTITY_DEAD(nearShop)) {
            if (isShopBannedModel(getEntityModel64(nearShop))) {
                blockGameKey(0x45); // E
                blockGameKey(0x46); // F
                blockGameInput(VH_BLOCK_PAD_NAV);
                if (now - g_lastShopBanWarnMs > 4500) {
                    g_lastShopBanWarnMs = now;
                    pushNativePopup("LOJA BLOQUEADA", "Lojista recusou atendimento!",
                                    "Voce foi hostil demais aqui. Use Y / LT+A ou Tregua (F8).",
                                    leonida::kColNemesisHostile, 3600, true);
                }
            }
        }
    }

    // Fase 1: Desacoplamento de FPS — logica pesada de mundo roda a cada g_cfgLogicTickMs (padrao 350ms)
    if (now - g_lastLogicTickMs < static_cast<ULONGLONG>(g_cfgLogicTickMs)) {
        return;
    }
    g_lastLogicTickMs = now;

    pruneAndCoolProvokedNpcs(now);
    tickMemoryDecay(now);

    // 0c. Defesa automatica de Aliados + Policia vinculada (wanted + 1)
    if (!playerDead) {

        // Policiais e Lojistas Amigos defendem o jogador de agressores na rua (<= 45m)
        if (!g_allies.empty() && (now - g_lastAllyAssistScanMs >= 1200) && nativeExists(0x8173B594DC070A03ull)) {
            g_lastAllyAssistScanMs = now;
            struct { int count; int pad; Entity peds[24]; } nb{};
            nb.count = 24;
            PED::GET_PED_NEARBY_PEDS(me, reinterpret_cast<uint64_t>(&nb), -1);
            int n = (nb.count > 0 && nb.count <= 24) ? nb.count : 24;
            Ped aggressor{};
            for (int i = 0; i < n; ++i) {
                Ped p = nb.peds[i];
                if (!ENTITY::DOES_ENTITY_EXIST(p) || p == me || ENTITY::IS_ENTITY_DEAD(p)) continue;
                if (findAllyByPed(p) != nullptr) continue;
                if (nativeExists(0x9959D871B7A60E03ull) && PED::IS_PED_IN_COMBAT(p, me)) {
                    aggressor = p;
                    break;
                }
            }
            if (ENTITY::DOES_ENTITY_EXIST(aggressor)) {
                for (auto& a : g_allies) {
                    if (a.friendship < 60 || (now - a.lastAssistMs < 6000)) continue;
                    Vector3 ap = ENTITY::GET_ENTITY_COORDS(a.ped, TRUE);
                    float dx = ap.x - myPos.x, dy = ap.y - myPos.y;
                    if (dx * dx + dy * dy <= 45.0f * 45.0f) {
                        a.lastAssistMs = now;
                        giveWeapon(a.ped, (a.category == CAT_POLICE) ? kWeaponPistol : kWeaponShotgun);
                        if (nativeExists(0xF8453B7B0E991B7Bull)) {
                            TASK::TASK_COMBAT_PED(a.ped, aggressor, 0, 0, 16, 0);
                        }
                        pushNativePopup("ALIADO EM ACAO", a.category == CAT_POLICE ? "Policial amigo te defendeu!" : "Lojista amigo te defendeu!",
                                        "Atacando o agressor proximo.", leonida::kColNemesisAlly, 3400);
                    }
                }
            }
        }

        // Escala Policial por Nivel de Procurado: 1*=2, 2*=3, 3*=4... (wanted + 1 policiais vinculados)
        if (wanted >= 1 && (now - g_lastPoliceLinkScanMs >= 2500)) {
            g_lastPoliceLinkScanMs = now;
            int maxLinked = wanted + 1;
            for (size_t i = 0; i < g_linkedChaseCops.size(); ) {
                Ped cp = g_linkedChaseCops[i];
                if (!ENTITY::DOES_ENTITY_EXIST(cp)) {
                    g_linkedChaseCops.erase(g_linkedChaseCops.begin() + i);
                    continue;
                }
                if (isPedDefeated(cp)) {
                    bool ko = isPedKnockedOut(cp);
                    g_killsPolice += 1;
                    adjustHonor(ko ? -2 : -6, nullptr);
                    g_linkedChaseCops.erase(g_linkedChaseCops.begin() + i);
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
                    if (!ENTITY::DOES_ENTITY_EXIST(p) || p == me || ENTITY::IS_ENTITY_DEAD(p)) continue;
                    bool already = false;
                    for (Ped existing : g_linkedChaseCops) { if (existing == p) { already = true; break; } }
                    if (already || findAllyByPed(p) != nullptr) continue;
                    uint64_t mk = getEntityModel64(p);
                    int ccat = CAT_STREET, cterr = curTerr;
                    std::string cfac;
                    classifyModel(mk, false, wanted, curTerr, ccat, cterr, cfac);
                    if (ccat == CAT_POLICE) {
                        g_linkedChaseCops.push_back(p);
                        if (nativeExists(0xF8453B7B0E991B7Bull)) {
                            TASK::TASK_COMBAT_PED(p, me, 0, 0, 16, 0);
                        }
                    }
                }
            }
        } else if (wanted == 0 && !g_linkedChaseCops.empty()) {
            g_linkedChaseCops.clear();
        }
    }

    // 1. Jogador morreu
    if (playerDead && !g_playerWasDead) {
        g_playerWasDead = true;
        if (g_activeRivalIdx >= 0 && g_activeRivalIdx < static_cast<int>(g_rivals.size())) {
            RivalProfile& r = g_rivals[g_activeRivalIdx];
            r.rank = (r.rank < 4) ? (r.rank + 1) : 4;
            r.killsOnPlayer += 1;
            r.revenge = (r.revenge + 25 > 100) ? 100 : (r.revenge + 25);
            r.weaponKey = weaponForRank(r.category, r.rank);
            corePushEvent(r.id, "rancor", "eliminou_jogador_e_promovido");
            pushNews(std::string(tr("[DERROTA] ", "[DEFEATED] ", "[DERROTA] ", "[DEFAITE] ", "[NIEDERLAGE] ")) + r.name + " -> " + rankLabel(r.category, r.rank));
            coreSaveAll();

            char msg[200];
            std::snprintf(msg, sizeof(msg), tr(
                "NEMESIS: %s te derrubou e subiu para %s!",
                "NEMESIS: %s took you down and became %s!",
                "NEMESIS: %s te derribo y subio a %s!",
                "NEMESIS: %s vous a abattu et devient %s!",
                "NEMESIS: %s besiegte dich und wurde %s!"
            ), r.name.c_str(), rankLabel(r.category, r.rank));
            showNotification(msg);
            clearActiveRival(false);
        } else if (nativeExists(0x147B8D736C3749B2ull)) {
            Entity killer = PED::GET_PED_SOURCE_OF_DEATH(me);
            if (ENTITY::DOES_ENTITY_EXIST(killer) && killer != me) {
                uint64_t killerModel = getEntityModel64(killer);
                bool isMiss = isMissionEntitySafe(killer);
                int cat = CAT_STREET;
                int rTerr = curTerr;
                std::string facHint;
                classifyModel(killerModel, isMiss, wanted, curTerr, cat, rTerr, facHint);
                int idx = promoteOrCaptureWorldNpc(killerModel, cat, rTerr, facHint, "npc_mundo_eliminou_jogador", true);
                const RivalProfile& nr = g_rivals[idx];
                char msg[220];
                std::snprintf(msg, sizeof(msg), tr(
                    "NOVO NEMESIS (%s): %s (%s) te derrubou e virou %s!",
                    "NEW NEMESIS (%s): %s (%s) took you down -> %s!",
                    "NUEVO NEMESIS (%s): %s (%s) te derribo -> %s!",
                    "NOUVEAU NEMESIS (%s): %s (%s) vous a abattu -> %s!",
                    "NEUER NEMESIS (%s): %s (%s) besiegte dich -> %s!"
                ), categoryLabel(nr.category), nr.name.c_str(),
                   nr.faction.c_str(), rankLabel(nr.category, nr.rank));
                showNotification(msg);
            }
        }
        return;
    }
    if (!playerDead) {
        g_playerWasDead = false;
    }

    // 2. Monitorar rival ativo + Moral em Combate (fuga de covardes)
    if (g_activeRivalIdx >= 0 && g_activeRivalIdx < static_cast<int>(g_rivals.size())) {
        RivalProfile& r = g_rivals[g_activeRivalIdx];
        if (!ENTITY::DOES_ENTITY_EXIST(g_activePed)) {
            r.revenge = (r.revenge + (g_activeFleeing ? 18 : 10));
            if (r.revenge > 100) r.revenge = 100;
            corePushEvent(r.id, "medo", g_activeFleeing ? "fugiu_em_panico" : "rival_escapou");
            pushNews(std::string(tr("[FUGA] ", "[ESCAPED] ", "[HUIDA] ", "[FUITE] ", "[FLUCHT] ")) + r.name + tr(" escapou vivo!", " escaped alive!", " escapo vivo!", " s'est echappe!", " ist entkommen!"));
            coreSaveAll();
            char msg[192];
            std::snprintf(msg, sizeof(msg), tr(
                "NEMESIS: %s escapou e guardou rancor!",
                "NEMESIS: %s escaped and holds a grudge!",
                "NEMESIS: %s escapo y guarda rencor!",
                "NEMESIS: %s a fui et garde rancune!",
                "NEMESIS: %s entkam und hegt Groll!"
            ), r.name.c_str());
            showNotification(msg);
            clearActiveRival(false);
            return;
        }
        if (isPedDefeated(g_activePed)) {
            bool knockedOut = isPedKnockedOut(g_activePed);
            r.scars += 1;
            r.revenge = (r.revenge + (knockedOut ? 15 : 12) > 100) ? 100 : (r.revenge + (knockedOut ? 15 : 12));
            bool opLeveled = false;
            if (r.category == CAT_ILLEGAL_OP && r.rank < 4) {
                r.rank += 1;
                r.weaponKey = weaponForRank(r.category, r.rank);
                opLeveled = true;
            }
            int kills = incrementFactionKillCount(r.category, r.territory);
            // Fase 3: Recompensa real ao derrotar/nocautear Nemesis (alivia pressao local + ajusta reputacao)
            if (r.category == CAT_GANG || r.category == CAT_ILLEGAL_OP) {
                adjustHonor(knockedOut ? +5 : +4, nullptr);
                if (g_killsGangs[curTerr] > 1) --g_killsGangs[curTerr];
            } else if (r.category == CAT_POLICE || r.category == CAT_SHOP) {
                adjustHonor(knockedOut ? -1 : -3, nullptr);
            }
            if (r.temperament == TEMP_LOYAL) {
                for (auto& ally : g_rivals) {
                    if (ally.id != r.id && ally.category == r.category) {
                        ally.revenge = (ally.revenge + 6 > 100) ? 100 : (ally.revenge + 6);
                    }
                }
            }
            const char* rTitle = dynamicTitleForRival(r);
            const char* newsTag = knockedOut
                ? tr("[NOCAUTE] ", "[KNOCKOUT] ", "[NOQUEADO] ", "[KO] ", "[KO] ")
                : tr("[ABATE] ", "[KILLED] ", "[BAJA] ", "[ELIMINE] ", "[BESIEGT] ");
            pushNews(std::string(newsTag) + r.name + " (" + rTitle + ") - " + territoryName(curTerr));
            if (opLeveled) {
                pushNews(std::string(tr("[OP.ILEGAL] ", "[ILLEGAL OP] ", "[OP.ILEGAL] ", "[OP.ILLEGALE] ", "[ILLEGAL OP] ")) + r.name + " -> Nv." + std::to_string(r.rank) + " (" + rankLabel(r.category, r.rank) + ")");
            }
            triggerSuccessionIfLeader(r);
            corePushEvent(r.id, "dano_grave", knockedOut ? "nocauteado_pelo_jogador" : "derrotado_pelo_jogador");
            coreSaveAll();
            char msg[240];
            if (opLeveled) {
                std::snprintf(msg, sizeof(msg), tr(
                    "%s (%s) %s -> subiu para Nivel %d!",
                    "%s (%s) %s -> leveled up to Rank %d!",
                    "%s (%s) %s -> subio a Nivel %d!",
                    "%s (%s) %s -> monte Niveau %d!",
                    "%s (%s) %s -> Rang %d!"
                ), r.name.c_str(), rTitle, knockedOut ? "nocauteado" : "derrotado", r.rank);
            } else {
                std::snprintf(msg, sizeof(msg), tr(
                    "%s (%s) %s! Pressao local reduzida (Total: %d)",
                    "%s (%s) %s! Local heat cooled (Total: %d)",
                    "%s (%s) %s! Presion reducida (Total: %d)",
                    "%s (%s) %s! Pression reduite (Total: %d)",
                    "%s (%s) %s! Druck gesenkt (Total: %d)"
                ), r.name.c_str(), rTitle, knockedOut ? "nocauteado" : "derrotado", kills);
            }
            pushNativePopup(knockedOut ? "NEMESIS NOCAUTEADO" : "NEMESIS DERROTADO",
                            r.name + " - " + rTitle, msg, leonida::kColHonorGood, 3800, true);
            clearActiveRival(false);
            g_activeFarSinceMs = 0;
            return;
        }
        // Fase 2: Despawn inteligente se o rival ficar > 155m por mais de 10s (sem deixar NPC parado no mapa)
        Vector3 rPos = ENTITY::GET_ENTITY_COORDS(g_activePed, TRUE);
        float rdx = rPos.x - myPos.x, rdy = rPos.y - myPos.y;
        if (rdx * rdx + rdy * rdy > 155.0f * 155.0f) {
            if (g_activeFarSinceMs == 0) g_activeFarSinceMs = now;
            else if (now - g_activeFarSinceMs >= 10000) {
                g_activeFarSinceMs = 0;
                clearActiveRival(false);
                return;
            }
        } else {
            g_activeFarSinceMs = 0;
        }
        // Checar moral em combate (Covardes fogem com vida < 35%)
        if (g_cfgCombatMorale && !g_activeFleeing && r.temperament == TEMP_COWARD &&
            nativeExists(0x158C3F087DC97878ull) && nativeExists(0x9202831602BAE8A5ull)) {
            int curHp = ENTITY::GET_ENTITY_HEALTH(g_activePed);
            if (curHp > 0 && curHp < (g_activeMaxHp * 35 / 100)) {
                g_activeFleeing = true;
                TASK::TASK_FLEE_PED(g_activePed, me, 0, -1);
                char msg[200];
                std::snprintf(msg, sizeof(msg), tr(
                    "MORAL QUEBRADA: %s entrou em panico e esta fugindo!",
                    "MORALE BROKEN: %s panicked and is fleeing!",
                    "MORAL ROTA: %s entro en panico y huye!",
                    "MORAL BRISE: %s panique et prend la fuite!",
                    "MORAL GEBROCHEN: %s geriet in Panik und flieht!"
                ), r.name.c_str());
                pushNews(std::string(tr("[MORAL] ", "[MORALE] ", "[MORAL] ", "[MORAL] ", "[MORAL] ")) + r.name + tr(" fugiu do combate!", " fled combat!", " huyo del combate!", " a fui le combat!", " floh aus dem Kampf!"));
                showNotification(msg);
            }
        }
        return;
    }

    // 3. Monitorar NPCs JA CARREGADOS no mapa
    if (now - g_lastWorldScanMs >= 450) {
        g_lastWorldScanMs = now;
        if (g_watchedModelKey != 0) {
            if (!ENTITY::DOES_ENTITY_EXIST(g_watchedWorldPed)) {
                int idx = promoteOrCaptureWorldNpc(g_watchedModelKey, g_watchedCategory, g_watchedTerritory,
                                                   g_watchedFactionHint, "sobreviveu_ao_jogador", false);
                const RivalProfile& nr = g_rivals[idx];
                char msg[210];
                std::snprintf(msg, sizeof(msg), tr(
                    "SOBREVIVENTE NEMESIS (%s): %s (%s) escapou ferido e vai voltar!",
                    "NEMESIS SURVIVOR (%s): %s (%s) escaped wounded and will return!",
                    "SUPERVIVIENTE NEMESIS (%s): %s (%s) escapo herido y volvera!",
                    "SURVIVANT NEMESIS (%s): %s (%s) s'est enfui et reviendra!",
                    "NEMESIS-UEBERLEBENDER (%s): %s (%s) entkam und kehrt zurueck!"
                ), categoryLabel(nr.category), nr.name.c_str(), nr.faction.c_str());
                showNotification(msg);
                g_watchedWorldPed = Ped{};
                g_watchedModelKey = 0;
                g_watchedFactionHint.clear();
            } else if (isPedDefeated(g_watchedWorldPed)) {
                bool ko = isPedKnockedOut(g_watchedWorldPed);
                g_lastCountedKoPed = g_watchedWorldPed;
                g_lastCountedKoMs = now;
                recordFactionKillEscalation(g_watchedCategory, g_watchedTerritory, g_watchedFactionHint, g_watchedModelKey);
                if (ko && g_watchedModelKey != 0) {
                    promoteOrCaptureWorldNpc(g_watchedModelKey, g_watchedCategory, g_watchedTerritory,
                                             g_watchedFactionHint, "nocauteado_pelo_jogador", false);
                    pushNativePopup("NOCAUTE", "NPC desmaiado contabilizado!",
                                    "Rancor registrado sem precisar matar.", leonida::kColHonorGood, 2800, false);
                }
                g_watchedWorldPed = Ped{};
                g_watchedModelKey = 0;
                g_watchedFactionHint.clear();
            }
        } else if (nativeExists(0x58807E9B3CC54789ull) && nativeExists(0xEEBC537984918413ull)) {
            Ped nearest{};
            BOOL found = PED::GET_CLOSEST_PED(myPos, 30.0f, TRUE, TRUE,
                                              reinterpret_cast<uint64_t>(&nearest),
                                              FALSE, TRUE, -1, 0);
            if (found && ENTITY::DOES_ENTITY_EXIST(nearest) && nearest != me &&
                !(nearest == g_lastCountedKoPed && (now - g_lastCountedKoMs < 15000)) &&
                ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(nearest, me, TRUE, TRUE)) {
                uint64_t mk = getEntityModel64(nearest);
                bool isMiss = isMissionEntitySafe(nearest);
                int cat = CAT_STREET;
                int rTerr = curTerr;
                std::string facHint;
                classifyModel(mk, isMiss, wanted, curTerr, cat, rTerr, facHint);
                if (isPedDefeated(nearest)) {
                    bool ko = isPedKnockedOut(nearest);
                    g_lastCountedKoPed = nearest;
                    g_lastCountedKoMs = now;
                    recordFactionKillEscalation(cat, rTerr, facHint, mk);
                    if (ko) {
                        if (mk != 0 && !isMiss) {
                            promoteOrCaptureWorldNpc(mk, cat, rTerr, facHint, "nocauteado_pelo_jogador", false);
                        }
                        adjustHonor((cat == CAT_POLICE || cat == CAT_SHOP || cat == CAT_STREET) ? -1 : 0, nullptr);
                        pushNativePopup("NOCAUTE", "NPC desmaiado contabilizado!",
                                        "Rancor registrado sem precisar matar.", leonida::kColHonorGood, 2800, false);
                    } else {
                        adjustHonor((cat == CAT_POLICE || cat == CAT_SHOP || cat == CAT_STREET) ? -8 : -2, nullptr);
                    }
                } else if (mk != 0 && !isMiss) {
                    applyProvocationToPed(nearest, me, curTerr, wanted, 10, now);
                    adjustHonor(-2, nullptr);
                    g_watchedWorldPed = nearest;
                    g_watchedModelKey = mk;
                    g_watchedCategory = cat;
                    g_watchedTerritory = rTerr;
                    g_watchedFactionHint = facHint;

                    // Se o jogador entrou em combate real fora de interior e nao ha Nemesis ativo, promove o alvo vivo
                    if (!inInterior && g_activeRivalIdx < 0 && nativeExists(0x158C3F087DC97878ull)) {
                        int curHp = ENTITY::GET_ENTITY_HEALTH(nearest);
                        if (curHp > 0 && curHp <= 170) {
                            int idx = promoteOrCaptureWorldNpc(mk, cat, rTerr, facHint, "combate_direto", false);
                            RivalProfile& r = g_rivals[idx];
                            g_activeMaxHp = buffRivalPed(nearest, r);
                            if (nativeExists(0xF8453B7B0E991B7Bull)) {
                                TASK::TASK_COMBAT_PED(nearest, me, 0, 0, 16, 0);
                            }
                            g_activeMarker = mapMarkerAddForEntity(nearest, VH_MARKER_OBJECTIVE);
                            g_activePed = nearest;
                            g_activeRivalIdx = idx;
                            g_activeFleeing = false;
                            g_activeFarSinceMs = 0;
                            pushNativePopup("NEMESIS ATIVO", r.name + " - " + dynamicTitleForRival(r),
                                            r.faction + " | Marcado no mapa", categoryAccentColor(r.category), 3600, true);
                        }
                    }
                }
            }
        }
    }

    // 4. Retorno automatico organico (Fase 1 Interior Safety + Fase 2 Disfarce de Veiculo + Cooldown INI)
    bool inWater = nativeExists(0x53BB98DC221A3EDAull) && (ENTITY::IS_ENTITY_IN_WATER(me) != FALSE);
    bool inVeh   = isPlayerInAnyVehicle(me);
    float speed  = nativeExists(0x5ACC207E04945AEFull) ? ENTITY::GET_ENTITY_SPEED(me) : 0.0f;
    ULONGLONG baseCooldownMs = static_cast<ULONGLONG>(g_cfgAmbushCooldownS) * 1000ULL;
    ULONGLONG vehPenaltyMs   = inVeh ? 60000ULL : 0ULL; // Dentro de carro dificulta reconhecimento
    float maxAmbushSpeed     = inVeh ? 8.0f : 15.0f;

    if (g_cfgAutoAmbushes && !playerDead && !inWater && !inInterior && speed < maxAmbushSpeed) {
        if (g_cfgPoliceNemesis && wanted >= 2 && (g_lastPoliceAmbushMs == 0 || now - g_lastPoliceAmbushMs >= (90000ULL + g_nextAmbushJitterMs))) {
            spawnRivalByCategory(CAT_POLICE, true);
        } else if (g_cfgOpsAndMissions && wanted == 0 && (g_killsIllegalOp >= 1 || g_killsMission >= 2) &&
                   (g_lastOpAmbushMs == 0 || now - g_lastOpAmbushMs >= (baseCooldownMs + vehPenaltyMs + g_nextAmbushJitterMs))) {
            spawnRivalByCategory((g_killsIllegalOp >= g_killsMission) ? CAT_ILLEGAL_OP : CAT_MISSION, true);
        } else if (wanted == 0 && (now - g_lastGangAmbushMs >= (baseCooldownMs + vehPenaltyMs + g_nextAmbushJitterMs))) {
            int topGang = pickBestRivalIdx(CAT_GANG, curTerr);
            if (topGang >= 0 && (g_rivals[topGang].revenge >= 35 || g_killsGangs[curTerr] >= 2)) {
                spawnRivalByCategory(CAT_GANG, true);
            }
        } else if (g_cfgShopsAndStreet && wanted == 0 && (g_killsShop >= 2 || g_killsStreet >= 3) &&
                   (g_lastCivilAmbushMs == 0 || now - g_lastCivilAmbushMs >= (baseCooldownMs + 45000ULL + vehPenaltyMs + g_nextAmbushJitterMs))) {
            spawnRivalByCategory((g_killsShop >= 2) ? CAT_SHOP : CAT_STREET, true);
        }
    }
}

static void promoteTopRivalManual() {
    Ped me = PLAYER::PLAYER_PED_ID();
    int curTerr = detectTerritoryFromCoords(ENTITY::GET_ENTITY_COORDS(me, TRUE));
    int idx = (g_activeRivalIdx >= 0) ? g_activeRivalIdx : pickBestRivalIdx(CAT_ILLEGAL_OP, curTerr);
    if (idx < 0) idx = 0;
    if (idx >= static_cast<int>(g_rivals.size())) return;

    RivalProfile& r = g_rivals[idx];
    r.rank = (r.rank < 4) ? (r.rank + 1) : 4;
    r.scars += 1;
    r.revenge = (r.revenge + 15 > 100) ? 100 : (r.revenge + 15);
    r.weaponKey = weaponForRank(r.category, r.rank);

    corePushEvent(r.id, "dano_grave", "promovido_manual");
    pushNews(std::string(tr("[EVOLUCAO] ", "[RANK UP] ", "[EVOLUCION] ", "[EVOLUTION] ", "[AUFSTIEG] ")) + r.name + " -> " + rankLabel(r.category, r.rank));
    coreSaveAll();

    char msg[192];
    std::snprintf(msg, sizeof(msg), tr(
        "Nemesis: %s agora e %s (Rancor %d, Cicatrizes %d)",
        "Nemesis: %s is now %s (Grudge %d, Scars %d)",
        "Nemesis: %s ahora es %s (Rencor %d, Cicatrices %d)",
        "Nemesis: %s est maintenant %s (Rancune %d, Cicatrices %d)",
        "Nemesis: %s ist jetzt %s (Groll %d, Narben %d)"
    ), r.name.c_str(), rankLabel(r.category, r.rank), r.revenge, r.scars);
    showNotification(msg);
}

static void drawNameCardOnTarget(Ped me, int curTerr) {
    if (!g_cfgNameCard || g_menuOpen) return;
    Entity aimed{};
    BOOL hasTarget = FALSE;
    if (nativeExists(0xF47CF152597E83EEull)) {
        hasTarget = PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(0, reinterpret_cast<uint64_t>(&aimed));
    }
    if (!hasTarget && nativeExists(0x6637598F5199C222ull)) {
        hasTarget = PLAYER::GET_PLAYER_TARGET_ENTITY(0, reinterpret_cast<uint64_t>(&aimed));
    }
    if (!hasTarget || !ENTITY::DOES_ENTITY_EXIST(aimed) || aimed == me) return;
    if (nativeExists(0xD225B15A307E896Eull) && !ENTITY::IS_ENTITY_A_PED(aimed)) return;
    if (isPedDefeated(aimed)) return;
    // Nunca desenha Name Card nem inventa nome em personagens de missao/historia (ex: Dook, Marv, etc.)
    if (isMissionEntitySafe(aimed)) return;

    int hp = nativeExists(0x158C3F087DC97878ull) ? ENTITY::GET_ENTITY_HEALTH(aimed) : 100;
    uint64_t mk = getEntityModel64(aimed);

    // Checa se e o rival ativo ou um Nemesis conhecido do dossie
    const RivalProfile* known = nullptr;
    if (g_activeRivalIdx >= 0 && aimed == g_activePed) {
        known = &g_rivals[g_activeRivalIdx];
    } else if (mk != 0) {
        for (const auto& r : g_rivals) {
            if (r.modelKey == mk) { known = &r; break; }
        }
    }

    const ProvokedNpcState* prov = findProvokedState(aimed);
    // Nao inventa nomes aleatorios em civis comuns: so mostra cartao para Nemesis reais ou NPCs com tensao ativa
    if (!known && (!prov || (prov->anger <= 0 && !prov->calmed))) return;

    int cat = CAT_STREET;
    int rTerr = curTerr;
    std::string facName;
    std::string displayName;
    std::string subInfo;

    char angerBuf[56] = {};
    if (prov && prov->anger > 0 && !prov->turnedHostile) {
        std::snprintf(angerBuf, sizeof(angerBuf), " | %s %d%%", angerStageLabel(prov->anger, prov->calmed), prov->anger);
    } else if (prov && prov->calmed && prov->anger <= 0) {
        std::snprintf(angerBuf, sizeof(angerBuf), " | %s", angerStageLabel(0, true));
    }

    if (known) {
        cat = known->category;
        displayName = known->name + " - " + dynamicTitleForRival(*known);
        char buf[192];
        std::snprintf(buf, sizeof(buf), "%s | %s | HP:%d | %s:%d%s%s",
                      known->faction.c_str(), temperamentLabel(known->temperament),
                      hp, tr("Rancor", "Grudge", "Rencor", "Rancune", "Groll"), known->revenge,
                      (aimed == g_activePed && g_activeFleeing) ? tr(" | FUGINDO!", " | FLEEING!", " | HUYENDO!", " | FUIT!", " | FLIEHT!") : "",
                      angerBuf);
        subInfo = buf;
    } else {
        int wanted = PLAYER::GET_PLAYER_WANTED_LEVEL(me);
        classifyModel(mk, false, wanted, curTerr, cat, rTerr, facName);
        displayName = facName + " [" + categoryLabel(cat) + "]";
        char buf[192];
        std::snprintf(buf, sizeof(buf), "HP:%d%s | %s",
                      hp, angerBuf,
                      tr("Y / LT+A: Acalmar", "Y / LT+A: Defuse", "Y / LT+A: Calmar", "Y / LT+A: Apaiser", "Y / LT+A: Beruhigen"));
        subInfo = buf;
    }

    // Posicionado no topo central para NUNCA tampar o HUD de dialogo do GTA VI (canto inferior direito)
    const float cx = 0.35f;
    const float cy = 0.025f;
    const float cw = 0.30f;
    const float ch = 0.062f;
    drawRect(cx, cy, cw, ch, 0x0E131CE2);
    drawRect(cx, cy, 0.0045f, ch, categoryAccentColor(cat));
    drawText(displayName.c_str(), cx + 0.011f, cy + 0.007f, 0.017f, categoryTitleColor(cat), 0);
    drawText(subInfo.c_str(), cx + 0.011f, cy + 0.034f, 0.014f, 0xE5E7EBFF, 0);
}

static void drawHudAndMenu() {
    // Popups nativos estilo GTA VI (canto superior esquerdo)
    g_popups.draw();

    Ped me = PLAYER::PLAYER_PED_ID();
    int curTerr = detectTerritoryFromCoords(ENTITY::GET_ENTITY_COORDS(me, TRUE));

    // Cartao ao Mirar (Name Card on Target)
    drawNameCardOnTarget(me, curTerr);

    // Banner no topo direito quando ha rival ativo
    if (g_activeRivalIdx >= 0 && g_activeRivalIdx < static_cast<int>(g_rivals.size())) {
        const RivalProfile& r = g_rivals[g_activeRivalIdx];
        uint32_t accent = categoryAccentColor(r.category);
        uint32_t titleColor = categoryTitleColor(r.category);
        drawRect(0.62f, 0.03f, 0.35f, 0.072f, 0x0E131CE4);
        drawRect(0.62f, 0.03f, 0.005f, 0.072f, accent);
        char line1[140];
        char line2[160];
        std::snprintf(line1, sizeof(line1), "%s: %s (%s)%s",
                      categoryLabel(r.category), r.name.c_str(), dynamicTitleForRival(r),
                      g_activeFleeing ? tr(" [FUGINDO!]", " [FLEEING!]", " [HUYENDO!]", " [FUIT!]", " [FLIEHT!]") : "");
        std::snprintf(line2, sizeof(line2), "%s | %s | %s | R:%d",
                      r.faction.c_str(), rankLabel(r.category, r.rank),
                      temperamentLabel(r.temperament), r.revenge);
        drawText(line1, 0.632f, 0.036f, 0.0185f, titleColor, 0);
        drawText(line2, 0.632f, 0.065f, 0.0155f, 0xE5E7EBFF, 0);
    }

    if (!g_menuOpen) return;

    blockGameKey(VK_UP);
    blockGameKey(VK_DOWN);
    blockGameKey(VK_RETURN);
    blockGameKey(VK_BACK);

    const float x = 0.04f;
    const float y = 0.08f;
    const float w = 0.40f;
    const float headerH = 0.072f;

    if (g_menuView == VIEW_ROSTER) {
        int showCount = static_cast<int>(g_rivals.size());
        if (showCount > 13) showCount = 13;
        const float rowH = 0.030f;
        const float totalH = headerH + showCount * rowH + 0.055f;
        drawRect(x, y, w, totalH, 0x0F131CEC);
        drawRect(x, y, w, headerH, 0x1E293BFF);
        char rTitle[110];
        std::snprintf(rTitle, sizeof(rTitle), "%s (v1.0) | %s",
                      tr("RIVAIS & ABATES", "RIVALS & KILLS", "RIVALES Y BAJAS", "RIVAUX & KILLS", "RIVALEN & KILLS"),
                      kAuthorTag);
        drawText(rTitle, x + 0.012f, y + 0.010f, 0.019f, 0xFFFFFFFF, 0);
        char sub[160];
        std::snprintf(sub, sizeof(sub), "Pol:%d Gang:%d Op:%d Miss:%d %s:%d %s:%d",
                      g_killsPolice, g_killsGangs[curTerr], g_killsIllegalOp, g_killsMission,
                      tr("Loja", "Shop", "Tda", "Mag", "Lad"), g_killsShop,
                      tr("Rua", "Str", "Cal", "Rue", "Str"), g_killsStreet);
        drawText(sub, x + 0.012f, y + 0.042f, 0.0145f, 0x93C5FDFF, 0);

        for (int i = 0; i < showCount; ++i) {
            const auto& r = g_rivals[i];
            float ry = y + headerH + 0.006f + i * rowH;
            char row[180];
            std::snprintf(row, sizeof(row), "[%s] %s - %s (Nv.%d | R:%d)",
                          categoryLabel(r.category), r.name.c_str(), dynamicTitleForRival(r), r.rank, r.revenge);
            drawText(row, x + 0.012f, ry, 0.0145f, categoryTitleColor(r.category), 0);
        }
        drawText(tr("Backspace: Voltar ao menu", "Backspace: Back to menu", "Backspace: Volver al menu", "Backspace: Retour au menu", "Backspace: Zurueck zum Menue"),
                 x + 0.012f, y + totalH - 0.030f, 0.015f, 0x94A3B8FF, 0);
        return;
    }

    if (g_menuView == VIEW_FEED) {
        int showCount = static_cast<int>(g_newsFeed.size());
        if (showCount > 12) showCount = 12;
        const float rowH = 0.031f;
        const float totalH = headerH + (showCount > 0 ? showCount : 1) * rowH + 0.055f;
        drawRect(x, y, w + 0.04f, totalH, 0x0F131CEC);
        drawRect(x, y, w + 0.04f, headerH, 0x1E3A8AFF);
        drawText(tr("FEED DE LEONIDA / DOSSIE (v1.0)", "LEONIDA FEED / DOSSIER (v1.0)", "FEED DE LEONIDA / DOSSIER (v1.0)", "FIL DE LEONIDA / DOSSIER (v1.0)", "LEONIDA-FEED / DOSSIER (v1.0)"),
                 x + 0.012f, y + 0.010f, 0.0195f, 0xFFFFFFFF, 0);
        drawText(tr("Ultimos eventos, promocoes, fugas e sucessoes", "Latest events, promotions, escapes & successions", "Ultimos eventos, ascensos, huidas y sucesiones", "Derniers evenements, promotions et successions", "Neueste Ereignisse, Aufstiege & Nachfolgen"),
                 x + 0.012f, y + 0.042f, 0.0145f, 0xBFDBFEFF, 0);

        for (int i = 0; i < showCount; ++i) {
            float ry = y + headerH + 0.006f + i * rowH;
            drawText(g_newsFeed[i].c_str(), x + 0.012f, ry, 0.014f, 0xE5E7EBFF, 0);
        }
        drawText(tr("Backspace: Voltar ao menu", "Backspace: Back to menu", "Backspace: Volver al menu", "Backspace: Retour au menu", "Backspace: Zurueck zum Menue"),
                 x + 0.012f, y + totalH - 0.030f, 0.015f, 0x94A3B8FF, 0);
        return;
    }

    if (g_menuView == VIEW_SETTINGS) {
        static const int kCfgCount = 9;
        const char* onTxt  = tr("ON", "ON", "ON", "ON", "AN");
        const char* offTxt = tr("OFF", "OFF", "OFF", "OFF", "AUS");
        std::string cfgItems[kCfgCount];
        cfgItems[0] = std::string(tr("Idioma / Language: ", "Language / Idioma: ", "Idioma / Language: ", "Langue / Language: ", "Sprache / Language: ")) + languageName(g_cfgLanguage);
        cfgItems[1] = std::string(tr("Preset Rapido: ", "Quick Preset: ", "Preset Rapido: ", "Preset Rapide: ", "Schnell-Preset: ")) + (g_cfgPresetFull ? tr("COMPLETO", "FULL", "COMPLETO", "COMPLET", "VOLL") : tr("LEVE", "LIGHT", "LIGERO", "LEGER", "LEICHT"));
        cfgItems[2] = std::string(tr("Cartao ao Mirar (Name Card): ", "Name Card on Target: ", "Tarjeta al Apuntar: ", "Carte d'Identite (Visee): ", "Ziel-Infokarte (Name Card): ")) + (g_cfgNameCard ? onTxt : offTxt);
        cfgItems[3] = std::string(tr("Emboscadas Automaticas: ", "Auto Ambushes: ", "Emboscadas Automaticas: ", "Embuscades Automatiques: ", "Auto-Hinterhalte: ")) + (g_cfgAutoAmbushes ? onTxt : offTxt);
        cfgItems[4] = std::string(tr("Policia Nemesis (2+ Estrelas): ", "Police Nemesis (2+ Stars): ", "Policia Nemesis (2+ Estrellas): ", "Police Nemesis (2+ Etoiles): ", "Polizei-Nemesis (2+ Sterne): ")) + (g_cfgPoliceNemesis ? onTxt : offTxt);
        cfgItems[5] = std::string(tr("Operacoes Ilegais (3 NPCs) & Missoes: ", "Illegal Ops (3 NPCs) & Missions: ", "Op. Ilegales (3 NPCs) y Misiones: ", "Ops Illegales (3 PNJ) & Missions: ", "Illegale Ops (3 NPCs) & Missionen: ")) + (g_cfgOpsAndMissions ? onTxt : offTxt);
        cfgItems[6] = std::string(tr("Lojas & Civis de Rua: ", "Shops & Street Civilians: ", "Tiendas y Civiles de Calle: ", "Magasins & Civils: ", "Laeden & Strassenzivilisten: ")) + (g_cfgShopsAndStreet ? onTxt : offTxt);
        cfgItems[7] = std::string(tr("Moral / Fuga em Combate: ", "Combat Morale / Flee: ", "Moral / Huida en Combate: ", "Moral / Fuite en Combat: ", "Kampfmoral / Flucht: ")) + (g_cfgCombatMorale ? onTxt : offTxt);
        cfgItems[8] = tr("Recarregar nemesis_config.ini", "Reload nemesis_config.ini", "Recargar nemesis_config.ini", "Recharger nemesis_config.ini", "nemesis_config.ini neu laden");

        const float rowH = 0.035f;
        const float totalH = headerH + kCfgCount * rowH + 0.050f;
        drawRect(x, y, w, totalH, 0x0F131CEC);
        drawRect(x, y, w, headerH, 0x0F766EFF);
        drawText(tr("CONFIGURACOES & IDIOMA (v1.0)", "SETTINGS & LANGUAGE (v1.0)", "AJUSTES E IDIOMA (v1.0)", "PARAMETRES & LANGUE (v1.0)", "EINSTELLUNGEN & SPRACHE (v1.0)"),
                 x + 0.012f, y + 0.010f, 0.0195f, 0xFFFFFFFF, 0);
        drawText(tr("Alteracoes salvas automaticamente em background", "Changes auto-saved asynchronously in background", "Cambios guardados automaticamente en segundo plano", "Modifications sauvegardees automatiquement", "Aenderungen automatisch im Hintergrund gespeichert"),
                 x + 0.012f, y + 0.042f, 0.0145f, 0xCCFBF1FF, 0);

        for (int i = 0; i < kCfgCount; ++i) {
            float ry = y + headerH + 0.006f + i * rowH;
            if (i == g_settingsSel) {
                drawRect(x + 0.006f, ry - 0.003f, w - 0.012f, rowH - 0.002f, 0x0D9488FF);
            }
            drawText(cfgItems[i].c_str(), x + 0.014f, ry + 0.003f, 0.0158f, 0xFFFFFFFF, 0);
        }
        drawText(tr("Enter: Alternar | Backspace: Voltar", "Enter: Toggle | Backspace: Back", "Enter: Cambiar | Backspace: Volver", "Enter: Basculer | Backspace: Retour", "Enter: Umschalten | Backspace: Zurueck"),
                 x + 0.012f, y + totalH - 0.028f, 0.0145f, 0x94A3B8FF, 0);
        return;
    }

    static const int kItemCount = 13;
    std::string items[kItemCount];
    items[0]  = std::string(tr("Emboscada de Gangue (", "Gang Ambush (", "Emboscada de Banda (", "Embuscade de Gang (", "Gang-Hinterhalt (")) + territoryGangName(curTerr) + ")";
    items[1]  = tr("Emboscada de Operacao Ilegal (Kolt/Guardia/PTT...)", "Illegal Op Ambush (Kolt/Guardia/PTT...)", "Emboscada de Op. Ilegal (Kolt/Guardia/PTT...)", "Embuscade Op. Illegale (Kolt/Guardia/PTT...)", "Illegal-Op-Hinterhalt (Kolt/Guardia/PTT...)");
    items[2]  = tr("Vinganca de NPC de Missao / Historia", "Mission / Story NPC Revenge", "Venganza de NPC de Mision / Historia", "Vengeance PNJ Mission / Histoire", "Missions- / Story-NPC Rache");
    items[3]  = tr("Cacada Policial Nemesis (VCPD / SWAT)", "Police Nemesis Hunt (VCPD / SWAT)", "Caza Policial Nemesis (VCPD / SWAT)", "Chasse Policiere Nemesis (VCPD / SWAT)", "Polizei-Nemesis Jagd (VCPD / SWAT)");
    items[4]  = tr("Vinganca de Lojas / Civis de Rua", "Shops / Street Civilians Revenge", "Venganza de Tiendas / Civiles", "Vengeance Magasins / Civils", "Laeden / Strassenzivilisten Rache");
    items[5]  = tr("Ativar Nemesis em NPC do Mapa (Proximo)", "Promote Nearest Map NPC to Nemesis", "Activar Nemesis en NPC del Mapa", "Promouvoir PNJ Proche en Nemesis", "Naechsten Karten-NPC zu Nemesis machen");
    items[6]  = tr("Lista de Rivais & Contagem de Abates", "Rivals Roster & Kill Counters", "Lista de Rivales y Bajas", "Liste des Rivaux & Eliminations", "Rivalenliste & Kill-Zaehler");
    items[7]  = tr("Feed de Leonida (Noticias & Dossie)", "Leonida Feed (News & Dossier)", "Feed de Leonida (Noticias y Dossier)", "Fil de Leonida (Actus & Dossier)", "Leonida-Feed (News & Dossier)");
    items[8]  = tr("Configuracoes, Presets & Idioma", "Settings, Presets & Language", "Ajustes, Presets e Idioma", "Parametres, Presets & Langue", "Einstellungen, Presets & Sprache");
    items[9]  = tr("Promover Rival / Simular Evolucao", "Promote Rival / Simulate Evolution", "Promover Rival / Simular Evolucion", "Promouvoir Rival / Simuler Evolution", "Rivalen Befoerdern / Entwicklung");
    items[10] = tr("Tregua / Redencao (Esfriar Faccoes & Lojas)", "Truce / Redemption (Cool Factions & Shops)", "Tregua / Redencion (Calmar Bandas y Tiendas)", "Treve / Redemption (Apaiser Factions & Boutiques)", "Waffenruhe / Erloesung (Fraktionen & Laeden)");
    items[11] = tr("Limpar Rival Ativo + Salvar", "Clear Active Rival + Save", "Limpiar Rival Activo + Guardar", "Effacer Rival Actif + Sauvegarder", "Aktiven Rivalen Loeschen + Speichern");
    items[12] = g_confirmReset
        ? tr("CONFIRMAR RESET? (Aperte Enter de novo)", "CONFIRM RESET? (Press Enter again)", "CONFIRMAR RESET? (Pulsa Enter otra vez)", "CONFIRMER RESET? (Appuyez sur Enter)", "RESET BESTAETIGEN? (Enter druecken)")
        : tr("Resetar Ranking e Memoria", "Reset Ranking & Memory", "Reiniciar Ranking y Memoria", "Reinitialiser Classement & Memoire", "Rangliste & Speicher Zuruecksetzen");

    const float rowH = 0.032f;
    const float totalH = headerH + kItemCount * rowH + 0.050f;

    drawRect(x, y, w, totalH, 0x0F131CE8);
    drawRect(x, y, w, headerH, 0x7F1D1DFF);
    drawText(kAuthorFull, x + 0.012f, y + 0.009f, 0.0195f, 0xFFFFFFFF, 0);
    char terrLine[150];
    std::snprintf(terrLine, sizeof(terrLine), "%s: %s | Pol:%d Op:%d Miss:%d",
                  tr("Zona", "Zone", "Zona", "Zone", "Zone"),
                  territoryName(curTerr), g_killsPolice, g_killsIllegalOp, g_killsMission);
    drawText(terrLine, x + 0.012f, y + 0.042f, 0.015f, 0xFCA5A5FF, 0);

    for (int i = 0; i < kItemCount; ++i) {
        float ry = y + headerH + 0.006f + i * rowH;
        if (i == g_selected) {
            drawRect(x + 0.006f, ry - 0.003f, w - 0.012f, rowH - 0.002f,
                     (i == 12 && g_confirmReset) ? 0xB91C1CFF : 0xDC2626FF);
        }
        drawText(items[i].c_str(), x + 0.014f, ry + 0.003f, 0.0158f,
                 (i == g_selected) ? 0xFFFFFFFF : 0xE5E7EBFF, 0);
    }

    drawText(tr("F8: Fechar | Setas: Navegar | Enter: Selecionar", "F8: Close | Arrows: Navigate | Enter: Select", "F8: Cerrar | Flechas: Navegar | Enter: Elegir", "F8: Fermer | Fleches: Naviguer | Enter: Choisir", "F8: Schliessen | Pfeile: Navigieren | Enter: Wahl"),
             x + 0.012f, y + totalH - 0.028f, 0.014f, 0x94A3B8FF, 0);
}

static void onKey(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL, BOOL isUpNow) {
    if (isUpNow || !g_signatureValid) return;
    if (key == VK_F8) {
        g_menuOpen = !g_menuOpen;
        g_menuView = VIEW_MAIN;
        g_confirmReset = false;
        return;
    }
    if (!g_menuOpen) {
        if (key == 0x54) { // Tecla T: Provocar NPC mirado ou proximo
            g_pendingProvoke = true;
        } else if (key == 0x59) { // Tecla Y: Amenizar / acalmar NPC ate ficar de boa
            g_pendingDefuse = true;
        }
        return;
    }

    if (g_menuView == VIEW_ROSTER || g_menuView == VIEW_FEED) {
        if (key == VK_BACK || key == VK_ESCAPE || key == VK_RETURN) {
            g_menuView = VIEW_MAIN;
        }
        return;
    }

    if (g_menuView == VIEW_SETTINGS) {
        if (key == VK_UP) g_settingsSel = (g_settingsSel + 8) % 9;
        else if (key == VK_DOWN) g_settingsSel = (g_settingsSel + 1) % 9;
        else if (key == VK_BACK || key == VK_ESCAPE) g_menuView = VIEW_MAIN;
        else if (key == VK_RETURN) g_pendingAction = 100 + g_settingsSel;
        return;
    }

    if (key == VK_UP) {
        g_selected = (g_selected + 12) % 13;
        g_confirmReset = false;
    } else if (key == VK_DOWN) {
        g_selected = (g_selected + 1) % 13;
        g_confirmReset = false;
    } else if (key == VK_BACK || key == VK_ESCAPE) {
        g_menuOpen = false;
        g_confirmReset = false;
    } else if (key == VK_RETURN) {
        g_pendingAction = g_selected;
    }
}

static void onUnload() {
    clearActiveRival(false);
    clearAllAllies();
    saveHonorFile();
    coreSaveAll(true);
    if (g_core.engine && g_core.shutdown) {
        g_core.shutdown(g_core.engine);
        g_core.engine = nullptr;
    }
    if (g_core.dll) {
        FreeLibrary(g_core.dll);
        g_core.dll = nullptr;
    }
    if (g_xinputDll) {
        FreeLibrary(g_xinputDll);
        g_xinputDll = nullptr;
        g_xinputGetState = nullptr;
    }
    logLine("[NemesisMod] Descarregado com seguranca.");
}

static void scriptMain() {
    g_signatureValid = verifyAuthorIntegrity();
    if (!g_signatureValid) {
        logLine("[NemesisMod] ERRO CRITICO: assinatura de autoria adulterada!");
        showNotification("Nemesis: binario adulterado! Use a versao oficial de LucVoid.");
        for (;;) { WAIT(1000); }
    }
    logLine("[NemesisMod] Nemesis System v1.0 - by LucVoid (All Rights Reserved).");
    bool coreOk = loadNemesisCore();
    if (!g_statePath.empty()) {
        size_t slash = g_statePath.find_last_of("\\/");
        std::string baseDir = (slash != std::string::npos ? g_statePath.substr(0, slash + 1) : std::string());
        g_honorPath = baseDir + "nemesis_honor.dat";
        g_iniPath   = baseDir + "nemesis_config.ini";
        loadHonorFile();
        loadNemesisIni(true);
    }
    ULONGLONG bootNow = GetTickCount64();
    g_lastGangAmbushMs  = bootNow;
    g_lastOpAmbushMs    = bootNow;
    g_lastCivilAmbushMs = bootNow;
    g_lastDecayRealMs   = bootNow;
    if (!coreOk) {
        pushNativePopup("LEONIDA NEMESIS", "Erro ao carregar nemesis_core.dll",
                        "Verifique se nemesis_core.dll esta na pasta mods.",
                        leonida::kColNemesisHostile, 3800, true);
    }

    for (;;) {
        if (g_pendingAction >= 0) {
            int act = g_pendingAction;
            g_pendingAction = -1;
            if (act >= 100) {
                switch (act - 100) {
                    case 0: cycleLanguage(); break;
                    case 1: applyPreset(!g_cfgPresetFull); break;
                    case 2: g_cfgNameCard = !g_cfgNameCard; coreSaveAll(); break;
                    case 3: g_cfgAutoAmbushes = !g_cfgAutoAmbushes; coreSaveAll(); break;
                    case 4: g_cfgPoliceNemesis = !g_cfgPoliceNemesis; coreSaveAll(); break;
                    case 5: g_cfgOpsAndMissions = !g_cfgOpsAndMissions; coreSaveAll(); break;
                    case 6: g_cfgShopsAndStreet = !g_cfgShopsAndStreet; coreSaveAll(); break;
                    case 7: g_cfgCombatMorale = !g_cfgCombatMorale; coreSaveAll(); break;
                    case 8: loadNemesisIni(false); break;
                    default: break;
                }
            } else {
                switch (act) {
                    case 0: spawnRivalByCategory(CAT_GANG, false); break;
                    case 1: spawnRivalByCategory(CAT_ILLEGAL_OP, false); break;
                    case 2: spawnRivalByCategory(CAT_MISSION, false); break;
                    case 3: spawnRivalByCategory(CAT_POLICE, false); break;
                    case 4: spawnRivalByCategory((g_killsShop >= g_killsStreet) ? CAT_SHOP : CAT_STREET, false); break;
                    case 5: promoteLoadedMapNpcToActiveNemesis(false); break;
                    case 6: g_menuView = VIEW_ROSTER; break;
                    case 7: g_menuView = VIEW_FEED; break;
                    case 8: g_menuView = VIEW_SETTINGS; g_settingsSel = 0; break;
                    case 9: promoteTopRivalManual(); break;
                    case 10: performTruceAndRedemption(); break;
                    case 11:
                        clearActiveRival(true);
                        coreSaveAll(true);
                        break;
                    case 12:
                        if (!g_confirmReset) {
                            g_confirmReset = true;
                            showNotification(tr(
                                "Nemesis: Aperte Enter novamente para CONFIRMAR reset!",
                                "Nemesis: Press Enter again to CONFIRM reset!",
                                "Nemesis: Pulsa Enter otra vez para CONFIRMAR reset!",
                                "Nemesis: Appuyez encore sur Enter pour CONFIRMER!",
                                "Nemesis: Enter erneut druecken zum BESTAETIGEN!"
                            ));
                        } else {
                            resetRankingAndMemory();
                        }
                        break;
                    default: break;
                }
            }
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
        unloadHandlerRegister(mod, onUnload);
    } else if (reason == DLL_PROCESS_DETACH) {
        keyboardHandlerUnregister(onKey);
        scriptUnregister(mod);
    }
    return TRUE;
}
