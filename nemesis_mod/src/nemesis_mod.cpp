// Nemesis Mod v0.4 for GTA VI (ViceHook .asi + nemesis_core.dll C-ABI)
// - Policia (VCPD/SWAT), 5 Gangues Territoriais de Leonida, Lojas/Seguranca, Civis de Rua,
//   Operacoes Ilegais (Kingfishers, Kolt e Associados, M7, San4San, PTT Youngin$, Irmaos Guardia, Outros)
//   e NPCs de Missoes (deteccao automatica via IS_ENTITY_A_MISSION_ENTITY + modelos de historia)
// - Captura e promocao de NPCs JA CARREGADOS no mapa + contagem crescente de abates por faccao
// - Opcao de Resetar Ranking e Memoria no menu F8 (com confirmacao em 2 cliques)
#include "natives.h"
#include "nemesis_api.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace {

static const char kAuthorTag[]  = "by LucVoid";
static const char kAuthorFull[] = "Nemesis System v0.4 - by LucVoid";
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
           fnv1a64Runtime(kAuthorFull) == 0x15FD97D20C1DF6E6ull;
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
        return dll && engine && push_event_json && next_encounter_json && save && load && free_string && shutdown;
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
    TERR_DOWNTOWN      = 1, // Kingfishers     (Centro: -1500 <= x < 1000, -2200 <= y <= 2400)
    TERR_KEYS          = 2, // San4San         (Sul / Leonida Keys: y < -2200)
    TERR_GRASSRIVERS   = 3, // Polilla Negra   (Norte / Grassrivers: y > 2400 && x >= -3000)
    TERR_PORT_GELLHORN = 4  // M7 Mara         (Oeste / VCIA / Port Gellhorn: x < -1500)
};

struct RivalProfile {
    uint64_t id = 0;
    int category = CAT_GANG;       // RivalCategory
    int territory = TERR_DOWNTOWN; // GangTerritory
    std::string name;
    std::string faction;
    uint64_t modelKey = 0;
    uint32_t weaponKey = 0x63701876u;
    int rank = 1;           // 1..4
    int revenge = 25;       // 0..100
    int encounters = 0;
    int scars = 0;
    int killsOnPlayer = 0;
};

// Armas reais do GTA VI (deps/vicehook/menu/weaponlist.h)
static constexpr uint32_t kWeaponPistol  = 0x63701876u; // Duke 1922 Pistol
static constexpr uint32_t kWeaponSmg     = 0x5EA6E528u; // BZI Vatra SMG
static constexpr uint32_t kWeaponShotgun = 0x62315124u; // Kozlov KVGA-12 Shotgun
static constexpr uint32_t kWeaponRifle   = 0x298D4E30u; // Duke 556 Assault Rifle

// Policia & SWAT
static constexpr uint64_t kModelCopMale       = 0x905A787467808668ull; // s_m_x_vc_policedispatch_00
static constexpr uint64_t kModelCopFemale     = 0xD7514B926F90F07Dull; // s_f_x_vc_policedispatch_00
static constexpr uint64_t kModelCopBike       = 0xB16CFC6294DBBBDCull; // s_m_x_vc_policebike_00
static constexpr uint64_t kModelDirtyCop0     = 0x38F72C4759165F35ull; // s_m_m_dirtycops_00
static constexpr uint64_t kModelDirtyCop1     = 0xA818DEF90575E389ull; // s_m_m_dirtycops_01
static constexpr uint64_t kModelSwatLight     = 0xF3DE794C9BFD8990ull; // s_m_x_aa_lightarmoredswat_00
static constexpr uint64_t kModelSwatHeavy     = 0xE30935864A8FDB5Aull; // s_m_x_aa_armoredswat_00

// Gangues Territoriais & Operacoes Ilegais
static constexpr uint64_t kModelMafia0        = 0x60EF4825CE79BDFEull; // g_m_m_italian_mafia_00
static constexpr uint64_t kModelMafia1        = 0xB8728E14ED8561C8ull; // g_m_m_italian_mafia_01
static constexpr uint64_t kModelMafia2        = 0x89EA2441B3E2733Eull; // g_m_m_italian_mafia_02
static constexpr uint64_t kModelKingfishersL  = 0x259B29E87849AFEEull; // g_m_m_kingfishers_ldr_00
static constexpr uint64_t kModelKingfishers0  = 0xC6781EFA67D2DAE7ull; // g_m_m_kingfishers_00
static constexpr uint64_t kModelKingfishersG  = 0x9BF5447492AEEFE2ull; // g_m_m_kingfishers_grd_00
static constexpr uint64_t kModelM7MaraL       = 0x3A9068264B217056ull; // g_m_m_m7mara_ldr_00
static constexpr uint64_t kModelM7Mara0       = 0x738D7DEA1347CCC9ull; // g_m_m_m7mara_00
static constexpr uint64_t kModelM7Mara1       = 0x704825B738D59AD6ull; // g_m_m_m7mara_01
static constexpr uint64_t kModelM7MaraG       = 0x6EE1534010E24B98ull; // g_m_m_m7mara_grd_00
static constexpr uint64_t kModelPolillaL      = 0x7905F33CCFC2E4E3ull; // g_m_m_polillanegra_ldr_00
static constexpr uint64_t kModelPolilla0      = 0xB71CA950F8EADFE5ull; // g_m_m_polillanegra_00
static constexpr uint64_t kModelPolilla1      = 0x99AAB817C549B47Eull; // g_m_m_polillanegra_01
static constexpr uint64_t kModelPolilla2      = 0xA7612A347C55134Dull; // g_m_m_polillanegra_02
static constexpr uint64_t kModelPolillaG      = 0xE3A74C7B8720055Eull; // g_m_m_polillanegra_grd_00
static constexpr uint64_t kModelSan4SanL      = 0xAC15C475079DB8C2ull; // g_m_m_san4san_ldr_00
static constexpr uint64_t kModelSan4San0      = 0xBC50B64D025B33B9ull; // g_m_m_san4san_00
static constexpr uint64_t kModelSan4SanCooks  = 0x9F0F8592F1316C90ull; // g_m_m_san4san_cooks_00
static constexpr uint64_t kModelSan4SanG      = 0xB878414F80DF5B42ull; // g_m_m_san4san_grd_00
static constexpr uint64_t kModelSan4SanF      = 0x339426C6C267F239ull; // g_f_m_san4san_00

// Operacoes Ilegais especificas (Kolt e Associados, Irmaos Guardia, PTT Youngin$, Outros Criminosos)
static constexpr uint64_t kModelKolt0         = 0xBC9FF63ECE77DB3Cull; // g_m_m_koltandassoc_00
static constexpr uint64_t kModelKoltG         = 0x575AB5E9B00466E4ull; // g_m_m_koltandassoc_grd_00
static constexpr uint64_t kModelKoltL         = 0x28A737E2064ED4DCull; // g_m_m_koltandassoc_ldr_00
static constexpr uint64_t kModelGuardia0      = 0x3A978560BD62CDE3ull; // g_m_m_guardia_00
static constexpr uint64_t kModelGuardiaG      = 0x47A40FB31D871395ull; // g_m_m_guardia_grd_00
static constexpr uint64_t kModelGuardiaL      = 0xAD1E45F84BBCB6C0ull; // g_m_m_guardia_ldr_00
static constexpr uint64_t kModelCashCity      = 0x724ABB11BF7F968Full; // g_m_m_cashcity_00 (PTT Youngin$ / rua)
static constexpr uint64_t kModelFap0          = 0xDB2B16EA614DF668ull; // g_m_m_fap_00
static constexpr uint64_t kModelFap1          = 0x206AF37D527CB3E0ull; // g_m_m_fap_01
static constexpr uint64_t kModelFap2          = 0x344FA2B9A6AEA164ull; // g_m_m_fap_02
static constexpr uint64_t kModelFinalChap0    = 0xF409F72CEE49EDE6ull; // g_m_m_finalchapter_00
static constexpr uint64_t kModelFinalChapG    = 0x760B47539CCB62EFull; // g_m_m_finalchapter_grd_00
static constexpr uint64_t kModelFinalChapL    = 0x82CE64EDB982F29Bull; // g_m_m_finalchapter_ldr_00
static constexpr uint64_t kModelCartel        = 0x052C28DD4E645BE0ull; // g_m_m_coa_cartel_00
static constexpr uint64_t kModelCmpCcart0     = 0xE530E201D561E896ull; // g_m_m_cmp_ccart_00
static constexpr uint64_t kModelCmpCcartG     = 0x708B2157705DF8BCull; // g_m_m_cmp_ccart_grd_00
static constexpr uint64_t kModelCmpChop0      = 0x24EBDE8C8D81E063ull; // g_m_m_cmp_chop_00
static constexpr uint64_t kModelCmpChopG      = 0x0E84B9588F32D6CFull; // g_m_m_cmp_chop_grd_00
static constexpr uint64_t kModelCmpCmush0     = 0x932B9BE7DE2F92F8ull; // g_m_m_cmp_cmush_00
static constexpr uint64_t kModelCmpCmushG     = 0xE3A6DDD7804AD39Dull; // g_m_m_cmp_cmush_grd_00
static constexpr uint64_t kModelCmpDrgkpG     = 0xBEBFDB72998D5E23ull; // g_m_m_cmp_drgkp_grd_00
static constexpr uint64_t kModelCmpEctsy0     = 0xAC60C214EDB55AB7ull; // g_m_m_cmp_ectsy_00
static constexpr uint64_t kModelCmpGrlab0     = 0x604BDCAD272422B4ull; // g_m_m_cmp_grlab_00
static constexpr uint64_t kModelCmpIndwg0     = 0x8B26CEBE69D22564ull; // g_m_m_cmp_indwg_00
static constexpr uint64_t kModelCmpIndwgG     = 0x0C97856545CC05F1ull; // g_m_m_cmp_indwg_grd_00
static constexpr uint64_t kModelCmpNarbr0     = 0x7A0C70B1A3894E98ull; // g_m_m_cmp_narbr_00
static constexpr uint64_t kModelCmpWpnex0     = 0x68DB25F75050B20Cull; // g_m_m_cmp_wpnex_00
static constexpr uint64_t kModelCmpWpnexG     = 0x78887FE89F963AE0ull; // g_m_m_cmp_wpnex_grd_00
static constexpr uint64_t kModelFroBarbw      = 0xE018217AD4C1AF4Full; // g_m_m_fro_barbw_00
static constexpr uint64_t kModelFroCigar      = 0x412877577E3D366Full; // g_m_m_fro_cigar_00
static constexpr uint64_t kModelFroExotc      = 0xFB846FF0C0C37648ull; // g_m_m_fro_exotc_00
static constexpr uint64_t kModelFroGasme      = 0x21976FDE3AD55F1Dull; // g_m_m_fro_gasme_00

// NPCs de Missoes / Historia (kM225 em spawnlist.h)
static constexpr uint64_t kModelCsDirtyCop1   = 0xDFD6736EAE43BE37ull; // cs_dirtycop_01
static constexpr uint64_t kModelCsDirtyCop2   = 0x1BEA588ACACF75ADull; // cs_dirtycop_02
static constexpr uint64_t kModelCsRacer1      = 0xBA9458B2C1AD3E81ull; // cs_lc_racer_01
static constexpr uint64_t kModelCsRacer2      = 0x6811406FFB4ED77Eull; // cs_lc_racer_02
static constexpr uint64_t kModelCsS4sArt1     = 0x9745BC8892786254ull; // cs_s4s_artist_01
static constexpr uint64_t kModelCsTomasC0     = 0x372F027E73771625ull; // cs_tomas_cousin_00
static constexpr uint64_t kModelMissionAble   = 0x65DEA5D335DBF7C4ull; // u_m_m_tower_able_00

// Lojas, Comercio & Seguranca Privada
static constexpr uint64_t kModelAmmuCity      = 0x4FA07D230E619966ull; // s_m_x_aa_ammunationcity_00
static constexpr uint64_t kModelAmmuRural     = 0x76B312E007E2F9A3ull; // s_m_x_aa_ammunationrural_00
static constexpr uint64_t kModelGasStation    = 0x8E717F7A58C010DDull; // s_m_x_aa_gasstation_00
static constexpr uint64_t kModelPawnShop      = 0xA6FCB79C76D2293Dull; // s_m_x_aa_pawnshopstafflow_00
static constexpr uint64_t kModelClothingShop  = 0xCF4C4762DD48829Dull; // s_m_x_aa_clothingshoplow_00
static constexpr uint64_t kModelJewelryShop   = 0xE634C959A2AA58D7ull; // s_m_x_aa_jewelrystorelow_00
static constexpr uint64_t kModelBurgerShot    = 0xA88970ABD6230A33ull; // s_m_x_aa_burgershotstaff_00
static constexpr uint64_t kModelBankTeller    = 0xD8FDA990E6DBF97Aull; // s_m_x_aa_banktellerhigh_00
static constexpr uint64_t kModelBouncerHigh   = 0xF63449A8E51DB6A3ull; // s_m_m_aa_bouncerhigh_00
static constexpr uint64_t kModelPrivSecHigh   = 0x416BE529F9324D33ull; // s_m_x_aa_privatesecurityhigh_00
static constexpr uint64_t kModelPentSec       = 0x0CF7D6E42B585A9Full; // g_m_m_penthouse_security_00

// Civis / Rua Aleatorios
static constexpr uint64_t kModelStreetCrimC   = 0xF469F100A0C99134ull; // a_m_x_aa_criminalcity_casual_mixed_mid_00
static constexpr uint64_t kModelStreetCrimR   = 0xCFEB96B30B150631ull; // a_m_x_aa_criminalrural_casual_mixed_mid_00
static constexpr uint64_t kModelCorporate     = 0x37E46824DE0001A9ull; // a_m_m_aa_corporate_formal_mixed_high_00
static constexpr uint64_t kModelTourist       = 0x96826311FB061B98ull; // a_m_o_aa_tourist_mixed_mixed_high_00
static constexpr uint64_t kModelDaywear       = 0x1DAA0FB76A94FC2Cull; // a_m_x_aa_daywear_casual_mixed_mid_00
static constexpr uint64_t kModelMechanic      = 0x203B84A16BA6BC77ull; // s_m_x_aa_genmechanic_00
static constexpr uint64_t kModelBarStaff      = 0x87E77BD9C80374F1ull; // s_m_x_aa_barstaff_00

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
static uint64_t g_nextRivalId = 100;

// Contadores crescentes de abates por faccao / categoria
static int g_killsPolice = 0;
static int g_killsGangs[5] = {0, 0, 0, 0, 0};
static int g_killsShop = 0;
static int g_killsStreet = 0;
static int g_killsIllegalOp = 0;
static int g_killsMission = 0;

static HMODULE g_selfModule = nullptr;
static CoreApi g_core{};
static std::string g_statePath;
static std::string g_rosterPath;

// UI state (F8)
static bool g_menuOpen = false;
static bool g_rosterView = false;
static bool g_confirmReset = false;
static int  g_selected = 0;
static int  g_pendingAction = -1;
static bool g_autoAmbushes = true;

// Active rival + escorts
static int              g_activeRivalIdx = -1;
static Ped              g_activePed{};
static int              g_activeMarker = -1;
static std::vector<Ped> g_escortPeds;

// World NPC tracking (NPCs ja carregados no mapa, operacoes ilegais e missoes)
static bool      g_playerWasDead = false;
static Ped       g_watchedWorldPed{};
static uint64_t  g_watchedModelKey = 0;
static int       g_watchedCategory = CAT_STREET;
static int       g_watchedTerritory = TERR_DOWNTOWN;
static std::string g_watchedFactionHint;
static ULONGLONG g_lastWorldScanMs = 0;
static ULONGLONG g_lastPoliceAmbushMs = 0;
static ULONGLONG g_lastGangAmbushMs = 0;
static ULONGLONG g_lastOpAmbushMs = 0;
static ULONGLONG g_lastCivilAmbushMs = 0;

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
        case CAT_POLICE:     return "POLICIA";
        case CAT_GANG:       return "GANGUE";
        case CAT_SHOP:       return "LOJAS/SEG";
        case CAT_STREET:     return "RUA/CIVIL";
        case CAT_ILLEGAL_OP: return "OP.ILEGAL";
        case CAT_MISSION:    return "MISSAO";
        default:             return "RIVAL";
    }
}

static const char* rankLabel(int cat, int rank) {
    if (cat == CAT_POLICE) {
        switch (rank) {
            case 1: return "Oficial VCPD";
            case 2: return "Sargento VCPD";
            case 3: return "Tenente SWAT";
            default: return "Capitao Tatico";
        }
    }
    if (cat == CAT_SHOP) {
        switch (rank) {
            case 1: return "Atendente Armado";
            case 2: return "Gerente de Loja";
            case 3: return "Seguranca Privada";
            default: return "Chefe da Seguranca";
        }
    }
    if (cat == CAT_STREET) {
        switch (rank) {
            case 1: return "Civil Furioso";
            case 2: return "Justiceiro de Rua";
            case 3: return "Cacador de Recompensa";
            default: return "Vingador da Cidade";
        }
    }
    if (cat == CAT_ILLEGAL_OP) {
        switch (rank) {
            case 1: return "Vigia de Operacao";
            case 2: return "Operador Ilegal";
            case 3: return "Chefe de Operacao";
            default: return "Barao do Crime";
        }
    }
    if (cat == CAT_MISSION) {
        switch (rank) {
            case 1: return "Alvo de Missao";
            case 2: return "Sobrevivente de Missao";
            case 3: return "Rival de Historia";
            default: return "Arquivilao";
        }
    }
    switch (rank) {
        case 1: return "Capanga";
        case 2: return "Tenente";
        case 3: return "Capitao";
        default: return "Chefao Nemesis";
    }
}

static uint32_t weaponForRank(int cat, int rank) {
    if (cat == CAT_POLICE || cat == CAT_ILLEGAL_OP || cat == CAT_MISSION) {
        if (rank >= 4) return kWeaponRifle;
        if (rank == 3) return kWeaponShotgun;
        if (rank == 2) return kWeaponSmg;
        return kWeaponPistol;
    }
    if (cat == CAT_SHOP) {
        if (rank >= 4) return kWeaponRifle;
        if (rank == 3) return kWeaponShotgun;
        if (rank == 2) return kWeaponSmg;
        return kWeaponPistol;
    }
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
        case CAT_POLICE:     return 0x3B82F6FF; // Azul VCPD
        case CAT_GANG:       return 0xEF4444FF; // Vermelho Gangue
        case CAT_SHOP:       return 0xF59E0BFF; // Ambar Lojas
        case CAT_STREET:     return 0x10B981FF; // Verde Rua
        case CAT_ILLEGAL_OP: return 0xEAB308FF; // Dourado Operacoes Ilegais
        case CAT_MISSION:    return 0xA855F7FF; // Roxo Missoes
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

static bool isMissionEntitySafe(Entity e) {
    if (!nativeExists(0xB24B442EEC7E6F09ull)) return false;
    return ENTITY::IS_ENTITY_A_MISSION_ENTITY(e) != FALSE;
}

static void classifyModel(uint64_t modelKey, bool isMissionEnt, int wantedLevel, int currentTerr,
                          int& outCategory, int& outTerritory, std::string& outFaction) {
    outTerritory = currentTerr;
    outFaction.clear();

    // 1. Operacoes Ilegais especificas (Kolt e Associados, Irmaos Guardia, PTT Youngin$, Outros Criminosos)
    if (modelKey == kModelKolt0 || modelKey == kModelKoltG || modelKey == kModelKoltL) {
        outCategory = CAT_ILLEGAL_OP;
        outFaction = "Kolt e Associados";
        return;
    }
    if (modelKey == kModelGuardia0 || modelKey == kModelGuardiaG || modelKey == kModelGuardiaL) {
        outCategory = CAT_ILLEGAL_OP;
        outFaction = "Irmaos Guardia";
        return;
    }
    if (modelKey == kModelCashCity || modelKey == kModelFap0 || modelKey == kModelFap1 || modelKey == kModelFap2) {
        outCategory = CAT_ILLEGAL_OP;
        outFaction = "PTT Youngin$";
        return;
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
        outCategory = CAT_ILLEGAL_OP;
        outFaction = "Outros Criminosos";
        return;
    }

    // 2. NPCs de Historia / Missao conhecidos
    if (modelKey == kModelCsDirtyCop1 || modelKey == kModelCsDirtyCop2 ||
        modelKey == kModelCsRacer1    || modelKey == kModelCsRacer2    ||
        modelKey == kModelCsS4sArt1   || modelKey == kModelCsTomasC0   ||
        modelKey == kModelMissionAble) {
        outCategory = CAT_MISSION;
        outFaction = "Missao de Historia";
        return;
    }

    // 3. Policia conhecida
    if (modelKey == kModelCopMale || modelKey == kModelCopFemale || modelKey == kModelCopBike ||
        modelKey == kModelDirtyCop0 || modelKey == kModelDirtyCop1 ||
        modelKey == kModelSwatLight || modelKey == kModelSwatHeavy) {
        outCategory = CAT_POLICE;
        outFaction = "VCPD";
        return;
    }

    // 4. Gangues conhecidas (tambem presentes em Operacoes Ilegais!)
    if (modelKey == kModelMafia0 || modelKey == kModelMafia1 || modelKey == kModelMafia2) {
        outCategory = CAT_GANG;
        outTerritory = TERR_VICE_BEACH;
        outFaction = "Italian Mafia";
        return;
    }
    if (modelKey == kModelKingfishersL || modelKey == kModelKingfishers0 || modelKey == kModelKingfishersG) {
        outCategory = isMissionEnt ? CAT_ILLEGAL_OP : CAT_GANG;
        outTerritory = TERR_DOWNTOWN;
        outFaction = "Kingfishers";
        return;
    }
    if (modelKey == kModelM7MaraL || modelKey == kModelM7Mara0 || modelKey == kModelM7Mara1 || modelKey == kModelM7MaraG) {
        outCategory = isMissionEnt ? CAT_ILLEGAL_OP : CAT_GANG;
        outTerritory = TERR_PORT_GELLHORN;
        outFaction = "M7 Mara";
        return;
    }
    if (modelKey == kModelPolillaL || modelKey == kModelPolilla0 || modelKey == kModelPolilla1 ||
        modelKey == kModelPolilla2 || modelKey == kModelPolillaG) {
        outCategory = CAT_GANG;
        outTerritory = TERR_GRASSRIVERS;
        outFaction = "Polilla Negra";
        return;
    }
    if (modelKey == kModelSan4SanL || modelKey == kModelSan4San0 || modelKey == kModelSan4SanCooks ||
        modelKey == kModelSan4SanG || modelKey == kModelSan4SanF) {
        outCategory = isMissionEnt ? CAT_ILLEGAL_OP : CAT_GANG;
        outTerritory = TERR_KEYS;
        outFaction = "San4San";
        return;
    }

    // 5. Lojas / Comercio / Seguranca Privada
    if (modelKey == kModelAmmuCity || modelKey == kModelAmmuRural || modelKey == kModelGasStation ||
        modelKey == kModelPawnShop || modelKey == kModelClothingShop || modelKey == kModelJewelryShop ||
        modelKey == kModelBurgerShot || modelKey == kModelBankTeller || modelKey == kModelBouncerHigh ||
        modelKey == kModelPrivSecHigh || modelKey == kModelPentSec) {
        outCategory = CAT_SHOP;
        outFaction = "Lojas & Seguranca";
        return;
    }

    // 6. Qualquer outro NPC marcado pelo jogo como entidade de missao!
    if (isMissionEnt) {
        outCategory = CAT_MISSION;
        outFaction = std::string("Missao (") + territoryName(currentTerr) + ")";
        return;
    }

    // 7. Civis / Rua
    if (wantedLevel >= 1) {
        outCategory = CAT_POLICE;
        outFaction = "VCPD";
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
    g_nextRivalId = 100;
    g_killsPolice = 0;
    for (int i = 0; i < 5; ++i) g_killsGangs[i] = 0;
    g_killsShop = 0;
    g_killsStreet = 0;
    g_killsIllegalOp = 0;
    g_killsMission = 0;

    // 5 Gangues Territoriais de Leonida
    g_rivals.push_back({1, CAT_GANG, TERR_VICE_BEACH,    "Salvadore Cruz", "Italian Mafia", kModelMafia0,       kWeaponSmg,     2, 35, 0, 0, 0});
    g_rivals.push_back({2, CAT_GANG, TERR_DOWNTOWN,      "Victor Navarro", "Kingfishers",   kModelKingfishersL, kWeaponShotgun, 2, 30, 0, 0, 0});
    g_rivals.push_back({3, CAT_GANG, TERR_PORT_GELLHORN, "Diego Mendoza",  "M7 Mara",       kModelM7MaraL,      kWeaponRifle,   3, 40, 0, 0, 0});
    g_rivals.push_back({4, CAT_GANG, TERR_GRASSRIVERS,   "Rafael Soto",    "Polilla Negra", kModelPolillaL,     kWeaponSmg,     2, 25, 0, 0, 0});
    g_rivals.push_back({5, CAT_GANG, TERR_KEYS,          "Hector Duarte",  "San4San",       kModelSan4SanL,     kWeaponShotgun, 2, 25, 0, 0, 0});

    // Operacoes Ilegais (exatamente como no menu de Operacoes Ilegais do GTA VI)
    g_rivals.push_back({40, CAT_ILLEGAL_OP, TERR_DOWNTOWN,      "Kolt Jr.",       "Kolt e Associados", kModelKoltL,     kWeaponRifle,   2, 35, 0, 0, 0});
    g_rivals.push_back({41, CAT_ILLEGAL_OP, TERR_KEYS,          "Irmao Guardia",  "Irmaos Guardia",    kModelGuardiaL,  kWeaponShotgun, 2, 35, 0, 0, 0});
    g_rivals.push_back({42, CAT_ILLEGAL_OP, TERR_VICE_BEACH,    "Lil Yung PTT",   "PTT Youngin$",      kModelCashCity,  kWeaponSmg,     2, 30, 0, 0, 0});
    g_rivals.push_back({43, CAT_ILLEGAL_OP, TERR_GRASSRIVERS,   "Capataz do Lab", "Outros Criminosos", kModelCmpWpnexG, kWeaponRifle,   2, 30, 0, 0, 0});

    // NPCs de Missoes / Historia
    g_rivals.push_back({50, CAT_MISSION, TERR_DOWNTOWN,   "Tira Corrupto",  "Missao de Historia", kModelCsDirtyCop1, kWeaponShotgun, 2, 30, 0, 0, 0});
    g_rivals.push_back({51, CAT_MISSION, TERR_VICE_BEACH, "Mercenario Able","Missao de Historia", kModelMissionAble, kWeaponRifle,   2, 30, 0, 0, 0});

    // Policia (VCPD / SWAT)
    g_rivals.push_back({10, CAT_POLICE, TERR_DOWNTOWN,   "Oficial Ramirez", "VCPD",         kModelCopMale,      kWeaponPistol,  1, 30, 0, 0, 0});
    g_rivals.push_back({11, CAT_POLICE, TERR_VICE_BEACH, "Sargento Vance",  "VCPD Tatica",  kModelCopFemale,    kWeaponShotgun, 2, 40, 0, 0, 0});

    // Lojas / Comercio & Seguranca Privada
    g_rivals.push_back({20, CAT_SHOP, TERR_DOWNTOWN,     "Dono da Ammu-Nation", "Comercio VC",  kModelAmmuCity,    kWeaponShotgun, 1, 20, 0, 0, 0});
    g_rivals.push_back({21, CAT_SHOP, TERR_VICE_BEACH,   "Seguranca Cole",      "Seg. Privada", kModelBouncerHigh, kWeaponSmg,     2, 25, 0, 0, 0});

    // Civis & Aleatorios da Rua
    g_rivals.push_back({30, CAT_STREET, TERR_DOWNTOWN,   "Tommy da Rua",  "Civis de Leonida", kModelStreetCrimC, kWeaponPistol, 1, 20, 0, 0, 0});
    g_rivals.push_back({31, CAT_STREET, TERR_KEYS,       "Vini Mecanico", "Oficinas & Rua",   kModelMechanic,    kWeaponPistol, 1, 15, 0, 0, 0});
}

static void saveRosterFile() {
    if (g_rosterPath.empty()) return;
    std::ofstream out(g_rosterPath, std::ios::trunc);
    if (!out) return;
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
            << r.encounters << "|" << r.scars << "|" << r.killsOnPlayer << "\n";
    }
}

static void loadRosterFile() {
    if (g_rosterPath.empty()) return;
    std::ifstream in(g_rosterPath);
    if (!in) return;
    std::vector<RivalProfile> loaded;
    std::string line;
    uint64_t maxId = 99;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::vector<std::string> p;
        std::stringstream ss(line);
        std::string item;
        while (std::getline(ss, item, '|')) p.push_back(item);
        if (p.empty()) continue;
        try {
            if (p[0] == "COUNTERS" && p.size() >= 9) {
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
                if (r.id > maxId) maxId = r.id;
                loaded.push_back(r);
            }
        } catch (...) {
        }
    }
    if (!loaded.empty()) {
        // Garante que rivais de Operacoes Ilegais e Missoes existam mesmo migrando de v0.3
        bool hasOp = false, hasMission = false;
        for (const auto& r : loaded) {
            if (r.category == CAT_ILLEGAL_OP) hasOp = true;
            if (r.category == CAT_MISSION) hasMission = true;
        }
        g_rivals = std::move(loaded);
        if (!hasOp) {
            g_rivals.push_back({40, CAT_ILLEGAL_OP, TERR_DOWNTOWN,    "Kolt Jr.",       "Kolt e Associados", kModelKoltL,     kWeaponRifle,   2, 35, 0, 0, 0});
            g_rivals.push_back({41, CAT_ILLEGAL_OP, TERR_KEYS,        "Irmao Guardia",  "Irmaos Guardia",    kModelGuardiaL,  kWeaponShotgun, 2, 35, 0, 0, 0});
            g_rivals.push_back({42, CAT_ILLEGAL_OP, TERR_VICE_BEACH,  "Lil Yung PTT",   "PTT Youngin$",      kModelCashCity,  kWeaponSmg,     2, 30, 0, 0, 0});
            g_rivals.push_back({43, CAT_ILLEGAL_OP, TERR_GRASSRIVERS, "Capataz do Lab", "Outros Criminosos", kModelCmpWpnexG, kWeaponRifle,   2, 30, 0, 0, 0});
        }
        if (!hasMission) {
            g_rivals.push_back({50, CAT_MISSION, TERR_DOWNTOWN,   "Tira Corrupto",   "Missao de Historia", kModelCsDirtyCop1, kWeaponShotgun, 2, 30, 0, 0, 0});
            g_rivals.push_back({51, CAT_MISSION, TERR_VICE_BEACH, "Mercenario Able", "Missao de Historia", kModelMissionAble, kWeaponRifle,   2, 30, 0, 0, 0});
        }
        g_nextRivalId = maxId + 1;
    }
}

static bool loadNemesisCore() {
    std::string dir = getModuleDir(g_selfModule);
    std::string dllPath = dir + "\\nemesis_core.dll";
    g_statePath = dir + "\\nemesis_state.json";
    g_rosterPath = dir + "\\nemesis_roster.txt";

    g_core.dll = LoadLibraryA(dllPath.c_str());
    if (!g_core.dll) {
        logLine("[NemesisMod] ERRO: nao foi possivel carregar nemesis_core.dll");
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
        !g_core.save || !g_core.load || !g_core.free_string || !g_core.shutdown) {
        logLine("[NemesisMod] ERRO: exports C-ABI ausentes em nemesis_core.dll");
        return false;
    }

    g_core.engine = g_core.init(20261216ull);
    if (!g_core.engine) {
        logLine("[NemesisMod] ERRO: nemesis_init retornou null");
        return false;
    }

    if (GetFileAttributesA(g_statePath.c_str()) != INVALID_FILE_ATTRIBUTES) {
        char* res = g_core.load(g_core.engine, g_statePath.c_str());
        if (res) {
            logLine(("[NemesisMod] load: " + std::string(res)).c_str());
            g_core.free_string(res);
        }
    }

    initDefaultRoster();
    loadRosterFile();
    logLine("[NemesisMod] v0.4 conectado ao nemesis_core.dll com sucesso.");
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

static void coreSaveAll() {
    saveRosterFile();
    if (!g_core.ready()) return;
    char* resp = g_core.save(g_core.engine, g_statePath.c_str());
    if (resp) g_core.free_string(resp);
}

static uint64_t getEntityModel64(Entity e) {
    if (!ENTITY::DOES_ENTITY_EXIST(e)) return 0;
    return vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, e);
}

static void clearActiveRival(bool notify) {
    if (g_activeMarker >= 0) {
        mapMarkerRemove(g_activeMarker);
        g_activeMarker = -1;
    }
    g_activePed = Ped{};
    g_escortPeds.clear();
    g_activeRivalIdx = -1;
    if (notify) showNotification("Nemesis: rival ativo liberado.");
}

static void resetRankingAndMemory() {
    clearActiveRival(false);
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

    coreSaveAll();
    g_confirmReset = false;
    showNotification("Nemesis: Ranking, abates e memoria RESETADOS!");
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

static void recordFactionKillEscalation(int cat, int terr, const std::string& factionHint) {
    int count = incrementFactionKillCount(cat, terr);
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
        coreSaveAll();

        const char* facLabel = factionHint.empty() ? r.faction.c_str() : factionHint.c_str();
        char msg[220];
        if (promoted) {
            std::snprintf(msg, sizeof(msg),
                          "ABATES [%s]: %d! %s enfureceu e subiu para %s!",
                          facLabel, count, r.name.c_str(), rankLabel(r.category, r.rank));
        } else {
            std::snprintf(msg, sizeof(msg),
                          "Abates [%s]: %d (Rancor de %s: %d)",
                          facLabel, count, r.name.c_str(), r.revenge);
        }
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

    if (g_rivals.size() >= 24) {
        int worst = 0;
        for (int i = 1; i < static_cast<int>(g_rivals.size()); ++i) {
            if (g_rivals[i].revenge < g_rivals[worst].revenge) worst = i;
        }
        g_rivals.erase(g_rivals.begin() + worst);
    }

    RivalProfile nr{};
    nr.id = g_nextRivalId++;
    nr.category = category;
    nr.territory = territory;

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
    coreSaveAll();
    return newIdx;
}

static void buffRivalPed(Ped ped, int rank) {
    int maxHp = 200 + (rank - 1) * 90; // 200 -> 290 -> 380 -> 470
    if (nativeExists(0x7A68274AE9918309ull)) {
        ENTITY::SET_ENTITY_MAX_HEALTH(ped, maxHp);
    }
    ENTITY::SET_ENTITY_HEALTH(ped, maxHp, Entity{}, FALSE, FALSE);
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
        if (!silentIfNone) showNotification("Nemesis: nenhum NPC vivo carregado perto de voce.");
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

    buffRivalPed(target, r.rank);
    giveWeapon(target, weaponForRank(r.category, r.rank));
    if (nativeExists(0xF8453B7B0E991B7Bull)) {
        TASK::TASK_COMBAT_PED(target, me, 0, 0, 16, 0);
    }

    g_activeMarker = mapMarkerAddForEntity(target, VH_MARKER_OBJECTIVE);
    g_activePed = target;
    g_activeRivalIdx = idx;

    char msg[220];
    std::snprintf(msg, sizeof(msg),
                  "NPC DO MAPA VIROU NEMESIS: %s (%s | %s)!",
                  r.name.c_str(), r.faction.c_str(), rankLabel(r.category, r.rank));
    showNotification(msg);
    logLine((std::string("[NemesisMod] ") + msg).c_str());
    return true;
}

static void spawnRivalByCategory(int wantCategory, bool isAutomatic) {
    clearActiveRival(false);

    Ped me = PLAYER::PLAYER_PED_ID();
    Vector3 myPos = ENTITY::GET_ENTITY_COORDS(me, TRUE);
    int curTerr = detectTerritoryFromCoords(myPos);

    int idx = pickBestRivalIdx(wantCategory, curTerr);
    if (idx < 0) {
        if (!isAutomatic) showNotification("Nemesis: nenhum rival disponivel nessa categoria.");
        return;
    }

    RivalProfile& r = g_rivals[idx];
    float dist = isAutomatic ? 24.0f : 18.0f;
    Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me, Vector3{0.0f, dist, 0.0f});
    float heading = ENTITY::GET_ENTITY_HEADING(me);

    uint64_t spawnModelKey = effectiveModelForRival(r);
    Ped spawned{};
    if (!spawnPed(spawnModelKey, at, heading + 180.0f, &spawned)) {
        uint64_t fallback = (r.category == CAT_POLICE)     ? kModelCopMale
                          : (r.category == CAT_SHOP)       ? kModelAmmuCity
                          : (r.category == CAT_STREET)     ? kModelStreetCrimC
                          : (r.category == CAT_ILLEGAL_OP) ? kModelKoltL
                          : (r.category == CAT_MISSION)    ? kModelCsDirtyCop1
                                                           : territoryBaseModel(curTerr);
        if (!spawnPed(fallback, at, heading + 180.0f, &spawned)) {
            logLine("[NemesisMod] spawnPed recusado pelo jogo.");
            if (!isAutomatic) showNotification("Nemesis: jogo recusou spawn aqui (tente area aberta)");
            return;
        }
    }

    buffRivalPed(spawned, r.rank);
    giveWeapon(spawned, weaponForRank(r.category, r.rank));
    if (nativeExists(0xF8453B7B0E991B7Bull)) {
        TASK::TASK_COMBAT_PED(spawned, me, 0, 0, 16, 0);
    }

    int escortCount = (r.rank >= 4) ? 2 : ((r.rank >= 3) ? 1 : 0);
    uint64_t escortModel = (r.category == CAT_POLICE)     ? kModelCopBike
                         : (r.category == CAT_SHOP)       ? kModelBouncerHigh
                         : (r.category == CAT_STREET)     ? kModelStreetCrimC
                         : (r.category == CAT_ILLEGAL_OP) ? kModelKoltG
                         : (r.category == CAT_MISSION)    ? kModelCsDirtyCop2
                                                          : territoryBaseModel(r.territory);
    for (int e = 0; e < escortCount; ++e) {
        float side = (e == 0) ? -3.0f : 3.0f;
        Vector3 ePos = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me, Vector3{side, dist + 2.0f, 0.0f});
        Ped escort{};
        if (spawnPed(escortModel, ePos, heading + 180.0f, &escort)) {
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
    r.encounters += 1;

    ULONGLONG now = GetTickCount64();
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
        rankLabel(r.category, r.rank),
        escortCount > 0 ? " + ESCOLTA!" : "!"
    );
    showNotification(msg);
    logLine((std::string("[NemesisMod] ") + msg).c_str());
}

static void monitorWorldAndNemesis() {
    Ped me = PLAYER::PLAYER_PED_ID();
    bool playerDead = ENTITY::IS_ENTITY_DEAD(me) != FALSE;
    int wanted = PLAYER::GET_PLAYER_WANTED_LEVEL(me);
    Vector3 myPos = ENTITY::GET_ENTITY_COORDS(me, TRUE);
    int curTerr = detectTerritoryFromCoords(myPos);
    ULONGLONG now = GetTickCount64();

    // 1. Jogador morreu: promove rival ativo ou captura o NPC real (mundo, operacao ilegal ou missao!)
    if (playerDead && !g_playerWasDead) {
        g_playerWasDead = true;
        if (g_activeRivalIdx >= 0 && g_activeRivalIdx < static_cast<int>(g_rivals.size())) {
            RivalProfile& r = g_rivals[g_activeRivalIdx];
            r.rank = (r.rank < 4) ? (r.rank + 1) : 4;
            r.killsOnPlayer += 1;
            r.revenge = (r.revenge + 25 > 100) ? 100 : (r.revenge + 25);
            r.weaponKey = weaponForRank(r.category, r.rank);
            corePushEvent(r.id, "rancor", "eliminou_jogador_e_promovido");
            coreSaveAll();

            char msg[200];
            std::snprintf(msg, sizeof(msg), "NEMESIS: %s te derrubou e subiu para %s!",
                          r.name.c_str(), rankLabel(r.category, r.rank));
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
                std::snprintf(msg, sizeof(msg),
                              "NOVO NEMESIS (%s): %s (%s) te derrubou e virou %s!",
                              categoryLabel(nr.category),
                              nr.name.c_str(),
                              nr.faction.c_str(),
                              rankLabel(nr.category, nr.rank));
                showNotification(msg);
                logLine((std::string("[NemesisMod] ") + msg).c_str());
            }
        }
        return;
    }
    if (!playerDead) {
        g_playerWasDead = false;
    }

    // 2. Monitorar rival ativo (spawnado ou promovido do mapa)
    if (g_activeRivalIdx >= 0 && g_activeRivalIdx < static_cast<int>(g_rivals.size())) {
        RivalProfile& r = g_rivals[g_activeRivalIdx];
        if (!ENTITY::DOES_ENTITY_EXIST(g_activePed)) {
            r.revenge = (r.revenge + 10 > 100) ? 100 : (r.revenge + 10);
            corePushEvent(r.id, "medo", "rival_escapou");
            coreSaveAll();
            char msg[192];
            std::snprintf(msg, sizeof(msg), "NEMESIS: %s escapou e guardou rancor!", r.name.c_str());
            showNotification(msg);
            clearActiveRival(false);
            return;
        }
        if (ENTITY::IS_ENTITY_DEAD(g_activePed)) {
            r.scars += 1;
            r.revenge = (r.revenge + 12 > 100) ? 100 : (r.revenge + 12);
            int kills = incrementFactionKillCount(r.category, r.territory);
            corePushEvent(r.id, "dano_grave", "derrotado_pelo_jogador");
            coreSaveAll();
            char msg[220];
            std::snprintf(msg, sizeof(msg),
                          "NEMESIS: %s derrotado! (Cicatrizes: %d | Abates %s: %d)",
                          r.name.c_str(), r.scars, r.faction.c_str(), kills);
            showNotification(msg);
            clearActiveRival(false);
            return;
        }
        return;
    }

    // 3. Monitorar NPCs JA CARREGADOS no mapa, Operacoes Ilegais e Missoes
    if (now - g_lastWorldScanMs >= 450) {
        g_lastWorldScanMs = now;
        if (g_watchedModelKey != 0) {
            if (!ENTITY::DOES_ENTITY_EXIST(g_watchedWorldPed)) {
                int idx = promoteOrCaptureWorldNpc(g_watchedModelKey, g_watchedCategory, g_watchedTerritory,
                                                   g_watchedFactionHint, "sobreviveu_ao_jogador", false);
                const RivalProfile& nr = g_rivals[idx];
                char msg[210];
                std::snprintf(msg, sizeof(msg),
                              "SOBREVIVENTE NEMESIS (%s): %s (%s) escapou ferido e vai voltar!",
                              categoryLabel(nr.category), nr.name.c_str(), nr.faction.c_str());
                showNotification(msg);
                g_watchedWorldPed = Ped{};
                g_watchedModelKey = 0;
                g_watchedFactionHint.clear();
            } else if (ENTITY::IS_ENTITY_DEAD(g_watchedWorldPed)) {
                recordFactionKillEscalation(g_watchedCategory, g_watchedTerritory, g_watchedFactionHint);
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
                ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(nearest, me, TRUE, TRUE)) {
                uint64_t mk = getEntityModel64(nearest);
                bool isMiss = isMissionEntitySafe(nearest);
                int cat = CAT_STREET;
                int rTerr = curTerr;
                std::string facHint;
                classifyModel(mk, isMiss, wanted, curTerr, cat, rTerr, facHint);
                if (ENTITY::IS_ENTITY_DEAD(nearest)) {
                    recordFactionKillEscalation(cat, rTerr, facHint);
                } else if (mk != 0) {
                    g_watchedWorldPed = nearest;
                    g_watchedModelKey = mk;
                    g_watchedCategory = cat;
                    g_watchedTerritory = rTerr;
                    g_watchedFactionHint = facHint;
                }
            }
        }
    }

    // 4. Retorno automatico organico (Policia 2+ estrelas / Gangues / Operacoes Ilegais & Missoes / Lojas & Rua)
    if (g_autoAmbushes && !playerDead) {
        if (wanted >= 2 && (g_lastPoliceAmbushMs == 0 || now - g_lastPoliceAmbushMs >= 90000)) {
            spawnRivalByCategory(CAT_POLICE, true);
        } else if (wanted == 0 && (g_killsIllegalOp >= 2 || g_killsMission >= 2) &&
                   (g_lastOpAmbushMs == 0 || now - g_lastOpAmbushMs >= 150000)) {
            spawnRivalByCategory((g_killsIllegalOp >= g_killsMission) ? CAT_ILLEGAL_OP : CAT_MISSION, true);
        } else if (wanted == 0 && (now - g_lastGangAmbushMs >= 165000)) {
            int topGang = pickBestRivalIdx(CAT_GANG, curTerr);
            if (topGang >= 0 && (g_rivals[topGang].revenge >= 35 || g_killsGangs[curTerr] >= 2)) {
                spawnRivalByCategory(CAT_GANG, true);
            }
        } else if (wanted == 0 && (g_killsShop >= 2 || g_killsStreet >= 3) &&
                   (g_lastCivilAmbushMs == 0 || now - g_lastCivilAmbushMs >= 210000)) {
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
    coreSaveAll();

    char msg[192];
    std::snprintf(msg, sizeof(msg),
                  "Nemesis: %s agora e %s (Rancor %d, Cicatrizes %d)",
                  r.name.c_str(), rankLabel(r.category, r.rank), r.revenge, r.scars);
    showNotification(msg);
}

static void drawHudAndMenu() {
    Ped me = PLAYER::PLAYER_PED_ID();
    int curTerr = detectTerritoryFromCoords(ENTITY::GET_ENTITY_COORDS(me, TRUE));

    // Banner no topo direito quando ha rival ativo
    if (g_activeRivalIdx >= 0 && g_activeRivalIdx < static_cast<int>(g_rivals.size())) {
        const RivalProfile& r = g_rivals[g_activeRivalIdx];
        uint32_t accent = categoryAccentColor(r.category);
        uint32_t titleColor = categoryTitleColor(r.category);
        drawRect(0.62f, 0.03f, 0.35f, 0.072f, 0x0E131CE4);
        drawRect(0.62f, 0.03f, 0.005f, 0.072f, accent);
        char line1[128];
        char line2[140];
        std::snprintf(line1, sizeof(line1), "%s NEMESIS: %s",
                      categoryLabel(r.category), r.name.c_str());
        std::snprintf(line2, sizeof(line2), "%s | %s | R:%d | Abates:%d",
                      r.faction.c_str(), rankLabel(r.category, r.rank),
                      r.revenge, getFactionKillCount(r.category, r.territory));
        drawText(line1, 0.632f, 0.036f, 0.019f, titleColor, 0);
        drawText(line2, 0.632f, 0.065f, 0.016f, 0xE5E7EBFF, 0);
    }

    if (!g_menuOpen) return;

    blockGameKey(VK_UP);
    blockGameKey(VK_DOWN);
    blockGameKey(VK_RETURN);
    blockGameKey(VK_BACK);

    const float x = 0.04f;
    const float y = 0.09f;
    const float w = 0.38f;
    const float headerH = 0.072f;

    if (g_rosterView) {
        int showCount = static_cast<int>(g_rivals.size());
        if (showCount > 13) showCount = 13;
        const float rowH = 0.030f;
        const float totalH = headerH + showCount * rowH + 0.055f;
        drawRect(x, y, w, totalH, 0x0F131CEC);
        drawRect(x, y, w, headerH, 0x1E293BFF);
        char rTitle[96];
        std::snprintf(rTitle, sizeof(rTitle), "RIVAIS & ABATES (v0.4) | %s", kAuthorTag);
        drawText(rTitle, x + 0.012f, y + 0.010f, 0.019f, 0xFFFFFFFF, 0);
        char sub[160];
        std::snprintf(sub, sizeof(sub), "Pol:%d Gang:%d OpIl:%d Miss:%d Loja:%d Rua:%d",
                      g_killsPolice, g_killsGangs[curTerr], g_killsIllegalOp,
                      g_killsMission, g_killsShop, g_killsStreet);
        drawText(sub, x + 0.012f, y + 0.042f, 0.0145f, 0x93C5FDFF, 0);

        for (int i = 0; i < showCount; ++i) {
            const auto& r = g_rivals[i];
            float ry = y + headerH + 0.006f + i * rowH;
            uint32_t color = categoryTitleColor(r.category);
            char row[170];
            std::snprintf(row, sizeof(row), "[%s] %s - %s (R:%d C:%d K:%d)",
                          categoryLabel(r.category), r.name.c_str(),
                          rankLabel(r.category, r.rank), r.revenge, r.scars, r.killsOnPlayer);
            drawText(row, x + 0.012f, ry, 0.0145f, color, 0);
        }
        drawText("Backspace: Voltar ao menu", x + 0.012f, y + totalH - 0.030f, 0.015f, 0x94A3B8FF, 0);
        return;
    }

    static const int kItemCount = 11;
    std::string items[kItemCount];
    items[0]  = std::string("Emboscada de Gangue (") + territoryGangName(curTerr) + ")";
    items[1]  = "Emboscada de Operacao Ilegal (Kolt/Guardia/PTT...)";
    items[2]  = "Vinganca de NPC de Missao / Historia";
    items[3]  = "Cacada Policial Nemesis (VCPD / SWAT)";
    items[4]  = "Vinganca de Lojas / Civis de Rua";
    items[5]  = "Ativar Nemesis em NPC do Mapa (Proximo)";
    items[6]  = std::string("Emboscadas Automaticas: ") + (g_autoAmbushes ? "ATIVADO" : "DESATIVADO");
    items[7]  = "Lista de Rivais & Contagem de Abates";
    items[8]  = "Promover Rival / Simular Evolucao";
    items[9]  = "Limpar Rival Ativo + Salvar";
    items[10] = g_confirmReset ? "CONFIRMAR RESET? (Aperte Enter de novo)" : "Resetar Ranking e Memoria";

    const float rowH = 0.034f;
    const float totalH = headerH + kItemCount * rowH + 0.050f;

    drawRect(x, y, w, totalH, 0x0F131CE8);
    drawRect(x, y, w, headerH, 0x7F1D1DFF);
    drawText(kAuthorFull, x + 0.012f, y + 0.009f, 0.0195f, 0xFFFFFFFF, 0);
    char terrLine[140];
    std::snprintf(terrLine, sizeof(terrLine), "Zona: %s | Pol:%d OpIl:%d Miss:%d",
                  territoryName(curTerr), g_killsPolice, g_killsIllegalOp, g_killsMission);
    drawText(terrLine, x + 0.012f, y + 0.042f, 0.015f, 0xFCA5A5FF, 0);

    for (int i = 0; i < kItemCount; ++i) {
        float ry = y + headerH + 0.006f + i * rowH;
        if (i == g_selected) {
            drawRect(x + 0.006f, ry - 0.003f, w - 0.012f, rowH - 0.002f,
                     (i == 10 && g_confirmReset) ? 0xB91C1CFF : 0xDC2626FF);
        }
        drawText(items[i].c_str(), x + 0.014f, ry + 0.003f, 0.016f,
                 (i == g_selected) ? 0xFFFFFFFF : 0xE5E7EBFF, 0);
    }

    drawText("F8: Fechar | Setas: Navegar | Enter: Selecionar",
             x + 0.012f, y + totalH - 0.028f, 0.014f, 0x94A3B8FF, 0);
}

static void onKey(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL, BOOL isUpNow) {
    if (isUpNow || !g_signatureValid) return;
    if (key == VK_F8) {
        g_menuOpen = !g_menuOpen;
        g_rosterView = false;
        g_confirmReset = false;
        return;
    }
    if (!g_menuOpen) return;

    if (g_rosterView) {
        if (key == VK_BACK || key == VK_ESCAPE || key == VK_RETURN) {
            g_rosterView = false;
        }
        return;
    }

    if (key == VK_UP) {
        g_selected = (g_selected + 10) % 11;
        g_confirmReset = false;
    } else if (key == VK_DOWN) {
        g_selected = (g_selected + 1) % 11;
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
    coreSaveAll();
    if (g_core.engine && g_core.shutdown) {
        g_core.shutdown(g_core.engine);
        g_core.engine = nullptr;
    }
    if (g_core.dll) {
        FreeLibrary(g_core.dll);
        g_core.dll = nullptr;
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
    logLine("[NemesisMod] Nemesis System v0.4 - by LucVoid (All Rights Reserved).");
    bool coreOk = loadNemesisCore();
    showNotification(coreOk
        ? "Nemesis v0.4 by LucVoid (Op. Ilegais + Missoes) pronto! Aperte F8"
        : "Nemesis v0.4 by LucVoid: ERRO ao carregar nemesis_core.dll");

    for (;;) {
        if (g_pendingAction >= 0) {
            int act = g_pendingAction;
            g_pendingAction = -1;
            switch (act) {
                case 0: spawnRivalByCategory(CAT_GANG, false); break;
                case 1: spawnRivalByCategory(CAT_ILLEGAL_OP, false); break;
                case 2: spawnRivalByCategory(CAT_MISSION, false); break;
                case 3: spawnRivalByCategory(CAT_POLICE, false); break;
                case 4: spawnRivalByCategory((g_killsShop >= g_killsStreet) ? CAT_SHOP : CAT_STREET, false); break;
                case 5: promoteLoadedMapNpcToActiveNemesis(false); break;
                case 6:
                    g_autoAmbushes = !g_autoAmbushes;
                    showNotification(g_autoAmbushes
                        ? "Nemesis: Emboscadas automaticas ATIVADAS"
                        : "Nemesis: Emboscadas automaticas DESATIVADAS");
                    break;
                case 7: g_rosterView = true; break;
                case 8: promoteTopRivalManual(); break;
                case 9:
                    clearActiveRival(true);
                    coreSaveAll();
                    break;
                case 10:
                    if (!g_confirmReset) {
                        g_confirmReset = true;
                        showNotification("Nemesis: Aperte Enter novamente para CONFIRMAR reset!");
                    } else {
                        resetRankingAndMemory();
                    }
                    break;
                default: break;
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
