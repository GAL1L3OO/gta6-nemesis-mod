// Leonida Nemesis v1.1 — Modelos Reais GTA VI, Perfis Taticos, Titulos, Falas & Localizacao (by LucVoid)
#pragma once
#include "types.h"
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace nemesis {

enum LangId : int {
    LANG_PT = 0,
    LANG_EN = 1,
    LANG_ES = 2,
    LANG_FR = 3,
    LANG_DE = 4,
    LANG_COUNT = 5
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
    TEMP_AGGRESSIVE = 0, // Nunca foge, +HP extra, avanca sem medo
    TEMP_COLD       = 1, // Calculista, alta precisao e cobertura
    TEMP_COWARD     = 2, // Foge com vida < 35% e guarda rancor
    TEMP_LOYAL      = 3  // Se cair, enfurece aliados da mesma faccao
};

enum DefeatCause : int {
    CAUSE_NONE          = 0,
    CAUSE_MELEE_KO      = 1, // Nocaute / briga de rua
    CAUSE_GUNSHOT       = 2, // Tiroteio
    CAUSE_VEHICLE       = 3, // Atropelamento / impacto veicular
    CAUSE_HUMILIATED    = 4, // Nocauteado e humilhado pelo jogador
    CAUSE_SPARED        = 5, // Nocauteado e poupado pelo jogador
    CAUSE_KILLED_PLAYER = 6, // Derrubou o jogador
    CAUSE_EXECUTED      = 7  // Finalizado permanentemente
};

enum RivalTraitFlags : uint32_t {
    TRAIT_NONE          = 0u,
    TRAIT_ANTI_MELEE    = 1u << 0, // Aprendeu contra soco: puxa escopeta e mantem distancia
    TRAIT_COVER_VET     = 1u << 1, // Sobreviveu a tiros: +precisao e cobertura defensiva
    TRAIT_ROAD_HUNTER   = 1u << 2, // Atropelado antes: persegue de carro / drive-by
    TRAIT_UNSTOPPABLE   = 1u << 3, // Ja matou o jogador: agressivo, +HP, nao recua
    TRAIT_HONOR_BOUND   = 1u << 4, // Poupado: respeita/teme o jogador, menos hostil
    TRAIT_HUMILIATED    = 1u << 5  // Humilhado: rancor 100 e recompensa (bounty) em dobro
};

enum RivalStatus : int {
    STATUS_ACTIVE = 0,
    STATUS_HUNTED = 1, // Marcado pelo jogador no Dossie F8 para caca prioritaria
    STATUS_DEAD   = 2  // Executado permanentemente
};

enum MenuView : int {
    VIEW_MAIN         = 0,
    VIEW_ROSTER       = 1,
    VIEW_RIVAL_DETAIL = 2,
    VIEW_REPUTATION   = 3,
    VIEW_FEED         = 4,
    VIEW_SETTINGS     = 5,
    VIEW_SANDBOX      = 6
};

struct RivalProfile {
    uint64_t    id = 0;
    int         category = CAT_GANG;
    int         territory = TERR_DOWNTOWN;
    int         temperament = TEMP_AGGRESSIVE;
    std::string name;
    std::string faction;
    uint64_t    modelKey = 0;
    uint32_t    weaponKey = 0x63701876u;
    int         rank = 1;
    int         revenge = 25;
    int         encounters = 0;
    int         scars = 0;
    int         killsOnPlayer = 0;
    int         lastCause = CAUSE_NONE;
    uint32_t    traitFlags = TRAIT_NONE;
    int         status = STATUS_ACTIVE;
    Ped         boundPed{}; // Handle em runtime do NPC especifico no mundo (evita clones!)

    int bountyDollars() const {
        int base = 250 * rank + 350 * killsOnPlayer + 150 * scars;
        if (traitFlags & TRAIT_HUMILIATED) base *= 2;
        return base;
    }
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

// Gangues Territoriais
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

// Operacoes Ilegais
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

// Civis / Rua
static constexpr uint64_t kModelStreetCrimC   = 0xF469F100A0C99134ull;
static constexpr uint64_t kModelStreetCrimR   = 0xCFEB96B30B150631ull;
static constexpr uint64_t kModelCorporate     = 0x37E46824DE0001A9ull;
static constexpr uint64_t kModelTourist       = 0x96826311FB061B98ull;
static constexpr uint64_t kModelDaywear       = 0x1DAA0FB76A94FC2Cull;
static constexpr uint64_t kModelMechanic      = 0x203B84A16BA6BC77ull;
static constexpr uint64_t kModelBarStaff      = 0x87E77BD9C80374F1ull;

// Pools expandidos (12 nomes unicos por categoria) para evitar repeticao no dossie
static const char* const kCopNames[] = {
    "Oficial Ramirez", "Sargento Vance", "Detetive Morales", "Tenente Kovacs",
    "Capitao Briggs", "Agente Cortez", "Oficial Delgado", "Inspetor Mercer",
    "Sargento Holloway", "Tenente Rojas", "Oficial Callahan", "Detetive Santana"
};
static const char* const kGangNames[] = {
    "Salvadore Cruz", "Victor Navarro", "Diego Mendoza", "Rafael Soto",
    "Hector Duarte", "Bruno Castelo", "Enzo Bellini", "Mateo Valdes",
    "Dario Montero", "Cesar Gaviria", "Marco DeLuca", "Leandro Reyes"
};
static const char* const kShopNames[] = {
    "Gerente Marcus", "Dono Ray", "Seguranca Cole", "Chefe Gus",
    "Atendente Ortiz", "Guarda Steele", "Vendedor Harlan", "Seguranca Knox",
    "Gerente Sal", "Vigia Booker", "Caixa Mendez", "Chefe Donovan"
};
static const char* const kStreetNames[] = {
    "Tommy da Rua", "Lukas Justiceiro", "Ricky Motoboy", "Dante da Praia",
    "Vini Mecanico", "Mateo Vingador", "Leo da Marina", "Niko Taxista",
    "Beto Pescador", "Jota Boxer", "Rafa Skatista", "Guga do Pier"
};
static const char* const kIllegalOpNames[] = {
    "Kolt Jr.", "Irmao Guardia", "Lil Yung PTT", "Capataz do Lab",
    "Chefe do Desmanche", "Contrabandista Rico", "El Flaco", "Big Tre",
    "Socio do Porto", "Quimico Lazaro", "Armeiro Vlad", "Corretor Sombra"
};
static const char* const kMissionNames[] = {
    "Tira Corrupto Vance", "Mercenario Able", "Corredor Fantasma",
    "Ex-Agente Cross", "Sicario de Aluguel", "Cacador Profissional"
};

inline const char* trLang(int lang, const char* pt, const char* en, const char* es, const char* fr, const char* de) {
    switch (lang) {
        case LANG_EN: return en;
        case LANG_ES: return es;
        case LANG_FR: return fr;
        case LANG_DE: return de;
        default:      return pt;
    }
}

inline const char* languageName(int lang) {
    switch (lang) {
        case LANG_EN: return "English (US)";
        case LANG_ES: return "Espanol";
        case LANG_FR: return "Francais";
        case LANG_DE: return "Deutsch";
        default:      return "Portugues (BR)";
    }
}

inline const char* vkKeyLabel(int vk) {
    switch (vk) {
        case 0x70: return "F1";  case 0x71: return "F2";  case 0x72: return "F3";
        case 0x73: return "F4";  case 0x74: return "F5";  case 0x75: return "F6";
        case 0x76: return "F7";  case 0x77: return "F8";  case 0x78: return "F9";
        case 0x79: return "F10"; case 0x7A: return "F11"; case 0x7B: return "F12";
        case 0x54: return "T";   case 0x59: return "Y";   case 0x47: return "G";
        case 0x48: return "H";   case 0x4A: return "J";   case 0x4B: return "K";
        case 0x55: return "U";   case 0x4F: return "O";   case 0x50: return "P";
        default: {
            static char buf[16];
            if (vk >= 'A' && vk <= 'Z') {
                buf[0] = static_cast<char>(vk);
                buf[1] = '\0';
            } else {
                std::snprintf(buf, sizeof(buf), "VK_%d", vk);
            }
            return buf;
        }
    }
}

inline const char* territoryName(int terr) {
    switch (terr) {
        case TERR_VICE_BEACH:    return "Vice Beach";
        case TERR_DOWNTOWN:      return "Downtown VC";
        case TERR_KEYS:          return "Leonida Keys";
        case TERR_GRASSRIVERS:   return "Grassrivers";
        case TERR_PORT_GELLHORN: return "Port Gellhorn";
        default:                 return "Leonida";
    }
}

inline const char* territoryGangName(int terr) {
    switch (terr) {
        case TERR_VICE_BEACH:    return "Italian Mafia";
        case TERR_DOWNTOWN:      return "Kingfishers";
        case TERR_KEYS:          return "San4San";
        case TERR_GRASSRIVERS:   return "Polilla Negra";
        case TERR_PORT_GELLHORN: return "M7 Mara";
        default:                 return "Gangue Local";
    }
}

inline uint64_t territoryBaseModel(int terr) {
    switch (terr) {
        case TERR_VICE_BEACH:    return kModelMafia0;
        case TERR_DOWNTOWN:      return kModelKingfishersL;
        case TERR_KEYS:          return kModelSan4SanL;
        case TERR_GRASSRIVERS:   return kModelPolillaL;
        case TERR_PORT_GELLHORN: return kModelM7MaraL;
        default:                 return kModelGuardiaL;
    }
}

inline int detectTerritoryFromCoords(const Vector3& pos) {
    if (pos.y < -2200.0f) return TERR_KEYS;
    if (pos.x >= 1000.0f) return TERR_VICE_BEACH;
    if (pos.y > 2400.0f && pos.x >= -3000.0f) return TERR_GRASSRIVERS;
    if (pos.x < -1500.0f) return TERR_PORT_GELLHORN;
    return TERR_DOWNTOWN;
}

inline uint32_t categoryAccentColor(int cat) {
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

inline uint32_t categoryTitleColor(int cat) {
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

inline uint32_t weaponForRival(const RivalProfile& r) {
    // Adaptacao tatica: quem apanhou no soco volta de escopeta!
    if (r.traitFlags & TRAIT_ANTI_MELEE) {
        return (r.rank >= 4) ? kWeaponRifle : kWeaponShotgun;
    }
    if (r.category == CAT_STREET) {
        if (r.rank >= 4) return kWeaponShotgun;
        if (r.rank >= 2) return kWeaponSmg;
        return kWeaponPistol;
    }
    if (r.rank >= 4) return kWeaponRifle;
    if (r.rank == 3) return kWeaponShotgun;
    if (r.rank == 2) return kWeaponSmg;
    return kWeaponPistol;
}

inline uint64_t effectiveModelForRival(const RivalProfile& r) {
    if (r.category == CAT_POLICE) {
        if (r.rank >= 4) return kModelSwatHeavy;
        if (r.rank == 3) return kModelSwatLight;
    } else if (r.category == CAT_SHOP) {
        if (r.rank >= 4) return kModelPrivSecHigh;
        if (r.rank == 3) return kModelBouncerHigh;
    }
    return r.modelKey ? r.modelKey : kModelKoltL;
}

inline const char* dynamicTitleForRival(int lang, const RivalProfile& r) {
    if (r.status == STATUS_DEAD) {
        return trLang(lang, "Eliminado", "Eliminated", "Eliminado", "Elimine", "Eliminiert");
    }
    if (r.traitFlags & TRAIT_HUMILIATED) {
        return trLang(lang, "O Humilhado", "The Humiliated", "El Humillado", "L'Humilie", "Der Gedemuetigte");
    }
    if (r.killsOnPlayer >= 2) {
        return trLang(lang, "O Implacavel", "The Relentless", "El Implacable", "L'Implacable", "Der Gnadenlose");
    }
    if (r.killsOnPlayer == 1) {
        return trLang(lang, "Carrasco", "Executioner", "Verdugo", "Bourreau", "Henker");
    }
    if (r.traitFlags & TRAIT_ROAD_HUNTER) {
        return trLang(lang, "Furia do Asfalto", "Asphalt Fury", "Furia del Asfalto", "Furie du Bitume", "Asphalt-Furie");
    }
    if (r.traitFlags & TRAIT_ANTI_MELEE) {
        return trLang(lang, "Quebra-Ossos", "Bonebreaker", "Rompehuesos", "Briseur d'Os", "Knochenbrecher");
    }
    if (r.scars >= 3) {
        return trLang(lang, "Cicatriz de Ferro", "Iron-Scarred", "Cicatriz de Hierro", "Balafre de Fer", "Eisennarbe");
    }
    if (r.scars >= 1 && r.rank >= 3) {
        return trLang(lang, "Sobrevivente", "The Survivor", "El Superviviente", "Le Survivant", "Der Ueberlebende");
    }
    if (r.traitFlags & TRAIT_HONOR_BOUND) {
        return trLang(lang, "Poupado", "The Spared", "El Perdonado", "L'Epargne", "Der Verschonte");
    }
    if (r.revenge >= 85) {
        return trLang(lang, "Sede de Vinganca", "Bloodsworn", "Sed de Venganza", "Assoiffe de Vengeance", "Blutgeschworen");
    }
    if (r.category == CAT_POLICE && r.rank >= 3) {
        return trLang(lang, "Cacador da VCPD", "VCPD Hunter", "Cazador VCPD", "Chasseur VCPD", "VCPD-Jaeger");
    }
    if (r.category == CAT_ILLEGAL_OP) {
        return trLang(lang, "Chefe do Submundo", "Underworld Boss", "Jefe del Submundo", "Chef du Milieu", "Unterweltboss");
    }
    if (r.temperament == TEMP_COWARD) {
        return trLang(lang, "Oportunista", "Opportunist", "Oportunista", "Opportuniste", "Opportunist");
    }
    return trLang(lang, "Rival de Leonida", "Leonida Rival", "Rival de Leonida", "Rival de Leonida", "Leonida-Rivale");
}

inline const char* tacticSummaryForRival(int lang, const RivalProfile& r) {
    if (r.traitFlags & TRAIT_HUMILIATED) {
        return trLang(lang, "Vendetta Total (Bounty 2x)", "Blood Vendetta (2x Bounty)", "Vendetta Total (2x Botin)", "Vendetta Totale (Prime 2x)", "Blutrache (2x Kopfgeld)");
    }
    if (r.traitFlags & TRAIT_ANTI_MELEE) {
        return trLang(lang, "Anti-Briga (Escopeta & Distancia)", "Anti-Melee (Shotgun & Range)", "Anti-Pelea (Escopeta)", "Anti-Melee (Fusil a Pompe)", "Anti-Nahkampf (Schrotflinte)");
    }
    if (r.traitFlags & TRAIT_ROAD_HUNTER) {
        return trLang(lang, "Cacador Motorizado (Perseguicao)", "Road Hunter (Vehicle Chase)", "Cazador Motorizado", "Chasseur Motorise", "Strassenjaeger");
    }
    if (r.traitFlags & TRAIT_COVER_VET) {
        return trLang(lang, "Veterano Tatico (+Precisao/Cobertura)", "Cover Veteran (+Accuracy)", "Veterano Tactico (+Precision)", "Veteran Tactique (+Precision)", "Deckungs-Veteran (+Praezision)");
    }
    if (r.traitFlags & TRAIT_HONOR_BOUND) {
        return trLang(lang, "Divida de Honra (Cauteloso)", "Debt of Honor (Cautious)", "Deuda de Honor (Cauteloso)", "Dette d'Honneur (Prudent)", "Ehrenschuld (Vorsichtig)");
    }
    return trLang(lang, "Combate Padrao da Faccao", "Standard Faction Combat", "Combate Estandar", "Combat Standard", "Standard-Kampfstil");
}

inline const char* memoryLineForRival(int lang, const RivalProfile& r) {
    switch (r.lastCause) {
        case CAUSE_MELEE_KO:
            return trLang(lang, "Lembra de ter sido nocauteado por voce — trouxe escopeta",
                                "Remembers your knockout — brought heavy buckshot",
                                "Recuerda tu nocaut — trajo una escopeta",
                                "Se souvient de votre KO — a pris un fusil a pompe",
                                "Erinnert sich an deinen KO — kam mit Schrotflinte");
        case CAUSE_VEHICLE:
            return trLang(lang, "Sobreviveu ao atropelamento e jurou revanche nas ruas",
                                "Survived being run over and swore street payback",
                                "Sobrevivio al atropello y juro revancha",
                                "A survecu a votre vehicule et veut sa revanche",
                                "Ueberlebte deinen Wagen und schwor Rache");
        case CAUSE_GUNSHOT:
            return trLang(lang, "Sobreviveu aos seus tiros com cicatrizes e mais tatico",
                                "Survived your bullets scarred and sharper in cover",
                                "Sobrevivio a tus disparos con cicatrices",
                                "A survecu a vos balles, plus prudent a couvert",
                                "Ueberlebte deine Kugeln — jetzt taktischer");
        case CAUSE_HUMILIATED:
            return trLang(lang, "Humilhado na rua! Voltou com odio maximo e recompensa 2x",
                                "Humiliated! Returned with max hatred & 2x bounty",
                                "Humillado! Volvio con odio maximo y recompensa 2x",
                                "Humilie! De retour avec une haine totale (Prime 2x)",
                                "Gedemuetigt! Zurueck mit maximalem Hass (2x Kopfgeld)");
        case CAUSE_SPARED:
            return trLang(lang, "Voce poupou a vida dele no ultimo confronto",
                                "You spared their life in your last clash",
                                "Le perdonaste la vida en el ultimo duelo",
                                "Vous avez epargne sa vie au dernier combat",
                                "Du hast sein Leben zuletzt verschont");
        case CAUSE_KILLED_PLAYER:
            return trLang(lang, "Ja te derrubou antes e domina a zona sem medo",
                                "Took you down before and hunts without fear",
                                "Ya te derribo antes y domina sin miedo",
                                "Vous a deja abattu et chasse sans crainte",
                                "Hat dich bereits besiegt und jagt furchtlos");
        default:
            return trLang(lang, "Conflito aberto nas ruas de Leonida",
                                "Open feud on the streets of Leonida",
                                "Conflicto abierto en las calles de Leonida",
                                "Conflit ouvert dans les rues de Leonida",
                                "Offene Fehde in den Strassen von Leonida");
    }
}

inline const char* contextualTauntForRival(int lang, const RivalProfile& r) {
    if (r.traitFlags & TRAIT_HUMILIATED) {
        return trLang(lang, "\"Nunca mais voce me humilha na rua!\"",
                            "\"You'll never humiliate me again!\"",
                            "\"Nunca mas me humillas en la calle!\"",
                            "\"Plus jamais tu ne m'humilieras!\"",
                            "\"Nie wieder demuetigst du mich!\"");
    }
    if (r.lastCause == CAUSE_MELEE_KO) {
        return trLang(lang, "\"Tenta vir no soco contra essa 12 agora!\"",
                            "\"Try throwing punches at buckshot now!\"",
                            "\"Intenta pelear a punos contra mi escopeta!\"",
                            "\"Essaie tes poings contre mon calibre 12!\"",
                            "\"Versuch deine Faeuste gegen Schrot!\"");
    }
    if (r.lastCause == CAUSE_VEHICLE) {
        return trLang(lang, "\"Achou que teu carro tinha me matado?!\"",
                            "\"Thought your bumper finished me off?!\"",
                            "\"Creiste que tu auto me habia matado?!\"",
                            "\"Tu croyais m'avoir ecrase pour de bon?!\"",
                            "\"Dachtest du, dein Auto erledigt mich?!\"");
    }
    if (r.killsOnPlayer >= 1) {
        return trLang(lang, "\"Voltou pra apanhar de novo?!\"",
                            "\"Back to get put down a second time?!\"",
                            "\"Volviste para caer otra vez?!\"",
                            "\"De retour pour tomber encore?!\"",
                            "\"Zurueck fuer eine zweite Niederlage?!\"");
    }
    if (r.category == CAT_POLICE) {
        return trLang(lang, "\"Fim da linha! A VCPD lembra da tua cara!\"",
                            "\"End of the line! VCPD remembers your face!\"",
                            "\"Fin del camino! La VCPD te recuerda!\"",
                            "\"Fin de parcours! Le VCPD se souvient de toi!\"",
                            "\"Endstation! Das VCPD kennt dein Gesicht!\"");
    }
    return trLang(lang, "\"Hora de acertar nossas contas em Leonida!\"",
                        "\"Time to settle our score in Leonida!\"",
                        "\"Hora de ajustar cuentas en Leonida!\"",
                        "\"L'heure de regler nos comptes a Leonida!\"",
                        "\"Zeit, unsere Rechnung in Leonida zu begleichen!\"");
}

inline std::string pickUniqueRivalName(int category, uint64_t seedId, const std::vector<RivalProfile>& existing) {
    const char* const* pool = kGangNames;
    size_t poolLen = sizeof(kGangNames) / sizeof(kGangNames[0]);
    if (category == CAT_POLICE)          { pool = kCopNames;       poolLen = sizeof(kCopNames) / sizeof(kCopNames[0]); }
    else if (category == CAT_SHOP)       { pool = kShopNames;      poolLen = sizeof(kShopNames) / sizeof(kShopNames[0]); }
    else if (category == CAT_STREET)     { pool = kStreetNames;    poolLen = sizeof(kStreetNames) / sizeof(kStreetNames[0]); }
    else if (category == CAT_ILLEGAL_OP) { pool = kIllegalOpNames; poolLen = sizeof(kIllegalOpNames) / sizeof(kIllegalOpNames[0]); }
    else if (category == CAT_MISSION)    { pool = kMissionNames;   poolLen = sizeof(kMissionNames) / sizeof(kMissionNames[0]); }

    for (size_t offset = 0; offset < poolLen; ++offset) {
        const char* cand = pool[(seedId + offset) % poolLen];
        bool taken = false;
        for (const auto& r : existing) {
            if (r.status != STATUS_DEAD && r.name == cand) { taken = true; break; }
        }
        if (!taken) return cand;
    }
    return std::string(pool[seedId % poolLen]) + " II";
}

} // namespace nemesis
