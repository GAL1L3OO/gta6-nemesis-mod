// Leonida Nemesis v1.1 — HUD Contextual 3D, Cartao ao Mirar & Dossie Interativo Estilo GTA VI (by LucVoid)
#pragma once
#include "leonida_ui.h"
#include "nemesis_config.h"
#include "nemesis_core_bridge.h"
#include "nemesis_models.h"
#include "nemesis_tactics.h"
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace nemesis {

struct ProvokedNpcState {
    Ped       ped{};
    int       anger = 0;
    ULONGLONG lastTouchMs = 0;
    ULONGLONG lastDecayMs = 0;
    bool      turnedHostile = false;
    bool      calmed = false;
};

struct PendingPoliceCall {
    Ped         caller{};
    int         category = CAT_STREET;
    std::string facHint;
    ULONGLONG   startedAtMs = 0;
    ULONGLONG   triggerAtMs = 0;
};

struct AllyNpc {
    Ped       ped{};
    uint64_t  modelKey = 0;
    int       category = CAT_POLICE;
    int       friendship = 0;
    int       markerId = -1;
    ULONGLONG lastAssistMs = 0;
};

struct KnockoutChoiceState {
    bool      active = false;
    int       rivalIdx = -1;
    Ped       ped{};
    ULONGLONG expiresAtMs = 0;
};

struct ActiveOverheadBark {
    Ped         ped{};
    std::string line;
    uint32_t    accent = leonida::kColNemesisHostile;
    ULONGLONG   expiresAtMs = 0;
};

inline const char* categoryLabelLang(int lang, int cat) {
    switch (cat) {
        case CAT_POLICE:     return trLang(lang, "POLICIA",   "POLICE",     "POLICIA",   "POLICE",      "POLIZEI");
        case CAT_GANG:       return trLang(lang, "GANGUE",    "GANG",       "BANDA",     "GANG",        "GANG");
        case CAT_SHOP:       return trLang(lang, "LOJAS/SEG", "SHOPS/SEC",  "TIENDAS",   "MAGASINS",    "LADEN/SEC");
        case CAT_STREET:     return trLang(lang, "RUA/CIVIL", "STREET",     "CALLE",     "RUE",         "STRASSE");
        case CAT_ILLEGAL_OP: return trLang(lang, "OP.ILEGAL", "ILLEGAL OP", "OP.ILEGAL", "OP.ILLEGALE", "ILLEGAL OP");
        case CAT_MISSION:    return trLang(lang, "MISSAO",    "MISSION",    "MISION",    "MISSION",     "MISSION");
        default:             return trLang(lang, "RIVAL",     "RIVAL",      "RIVAL",     "RIVAL",       "RIVALE");
    }
}

inline const char* temperamentLabelLang(int lang, int t) {
    switch (t) {
        case TEMP_AGGRESSIVE: return trLang(lang, "Agressivo", "Aggressive", "Agresivo", "Agressif", "Aggressiv");
        case TEMP_COLD:       return trLang(lang, "Frio",      "Cold",       "Frio",     "Froid",    "Kalt");
        case TEMP_COWARD:     return trLang(lang, "Covarde",   "Cowardly",   "Cobarde",  "Lache",    "Feige");
        case TEMP_LOYAL:      return trLang(lang, "Leal",      "Loyal",      "Leal",     "Loyal",    "Loyal");
        default:              return trLang(lang, "Agressivo", "Aggressive", "Agresivo", "Agressif", "Aggressiv");
    }
}

inline const char* rankLabelLang(int lang, int cat, int rank) {
    if (cat == CAT_POLICE) {
        switch (rank) {
            case 1: return trLang(lang, "Oficial VCPD",   "VCPD Officer",     "Oficial VCPD",   "Officier VCPD",      "VCPD-Beamter");
            case 2: return trLang(lang, "Sargento VCPD",  "VCPD Sergeant",    "Sargento VCPD",  "Sergent VCPD",       "VCPD-Sergeant");
            case 3: return trLang(lang, "Tenente SWAT",   "SWAT Lieutenant",  "Teniente SWAT",  "Lieutenant SWAT",    "SWAT-Leutnant");
            default: return trLang(lang, "Capitao Tatico", "Tactical Captain", "Capitan Tactico", "Capitaine Tactique", "Taktik-Kapitaen");
        }
    }
    if (cat == CAT_SHOP) {
        switch (rank) {
            case 1: return trLang(lang, "Atendente Armado",   "Armed Clerk",      "Dependiente Armado", "Vendeur Arme",      "Bewaffneter Verkaeufer");
            case 2: return trLang(lang, "Gerente de Loja",    "Store Manager",    "Gerente de Tienda",  "Gerant de Magasin", "Filialleiter");
            case 3: return trLang(lang, "Seguranca Privada",  "Private Security", "Seguridad Privada",  "Securite Privee",   "Privatsicherheit");
            default: return trLang(lang, "Chefe da Seguranca", "Security Chief",   "Jefe de Seguridad",  "Chef de Securite",  "Sicherheitschef");
        }
    }
    if (cat == CAT_STREET) {
        switch (rank) {
            case 1: return trLang(lang, "Civil Furioso",         "Furious Civilian", "Civil Furioso",       "Civil Furieux",      "Wuetender Zivilist");
            case 2: return trLang(lang, "Justiceiro de Rua",     "Street Vigilante", "Justiciero Callejero","Justicier de Rue",   "Strassenraecher");
            case 3: return trLang(lang, "Cacador de Recompensa", "Bounty Hunter",    "Cazarrecompensas",    "Chasseur de Primes", "Kopfgeldjaeger");
            default: return trLang(lang, "Vingador da Cidade",   "City Avenger",     "Vengador Urbano",     "Vengeur Urbain",     "Stadtraecher");
        }
    }
    if (cat == CAT_ILLEGAL_OP) {
        switch (rank) {
            case 1: return trLang(lang, "Vigia de Operacao", "Op Lookout",       "Vigia de Operacion", "Guetteur d'Op",     "Op-Aufpasser");
            case 2: return trLang(lang, "Operador Ilegal",   "Illegal Operator", "Operador Ilegal",    "Operateur Illegal", "Illegaler Operator");
            case 3: return trLang(lang, "Chefe de Operacao", "Op Boss",          "Jefe de Operacion",  "Chef d'Operation",  "Op-Boss");
            default: return trLang(lang, "Barao do Crime",   "Crime Baron",      "Baron del Crimen",   "Baron du Crime",    "Verbrecherbaron");
        }
    }
    if (cat == CAT_MISSION) {
        switch (rank) {
            case 1: return trLang(lang, "Alvo de Missao",         "Mission Target",   "Objetivo de Mision",      "Cible de Mission",     "Missionsziel");
            case 2: return trLang(lang, "Sobrevivente de Missao", "Mission Survivor", "Superviviente de Mision", "Survivant de Mission", "Missionsueberlebender");
            case 3: return trLang(lang, "Rival de Historia",      "Story Rival",      "Rival de Historia",       "Rival d'Histoire",     "Story-Rivale");
            default: return trLang(lang, "Arquivilao",            "Archvillain",      "Archivillano",            "Super-Vilain",         "Erzschurke");
        }
    }
    switch (rank) {
        case 1: return trLang(lang, "Capanga",        "Enforcer",     "Maton",        "Homme de Main", "Schlaeger");
        case 2: return trLang(lang, "Tenente",        "Lieutenant",   "Teniente",     "Lieutenant",    "Leutnant");
        case 3: return trLang(lang, "Capitao",        "Captain",      "Capitan",      "Capitaine",     "Kapitaen");
        default: return trLang(lang, "Chefao Nemesis", "Nemesis Boss", "Jefe Nemesis", "Boss Nemesis",  "Nemesis-Boss");
    }
}

inline const char* honorTierLabel(int lang, int honor) {
    if (honor <= -50) return trLang(lang, "Terror de Leonida", "Terror of Leonida", "Terror de Leonida", "Terreur de Leonida", "Schrecken von Leonida");
    if (honor <= -20) return trLang(lang, "Fora-da-Lei",       "Outlaw",            "Forajido",          "Hors-la-Loi",        "Gesetzloser");
    if (honor >= 50)  return trLang(lang, "Protetor Honrado",  "Honored Protector", "Protector Honrado", "Protecteur Honore",  "Ehrenhafter Beschuetzer");
    if (honor >= 20)  return trLang(lang, "Respeitado",        "Respected",         "Respetado",         "Respecte",           "Respektiert");
    return                   trLang(lang, "Neutro",            "Neutral",           "Neutral",           "Neutre",             "Neutral");
}

inline const char* angerStageLabelLang(int lang, int anger, bool calmed = false) {
    if (calmed && anger <= 0) return trLang(lang, "De Boa",   "Chill",   "Tranquilo", "Detendu", "Entspannt");
    if (anger >= 100)         return trLang(lang, "HOSTIL",   "HOSTILE", "HOSTIL",    "HOSTILE", "FEINDLICH");
    if (anger >= 65)          return trLang(lang, "Furioso",  "Furious", "Furioso",   "Furieux", "Wuetend");
    if (anger >= 25)          return trLang(lang, "Irritado", "Annoyed", "Molesto",   "Agace",   "Genervt");
    return                           trLang(lang, "Calmo",    "Calm",    "Calmado",   "Calme",   "Ruhig");
}

// Desenha barra compacta de Honra (-100..+100)
inline void drawHonorMeterBar(float x, float y, float w, int honor, int lang) {
    drawRect(x, y, w, 0.0065f, 0x1E293BE0);
    float mid = x + w * 0.5f;
    drawRect(mid - 0.0008f, y - 0.0015f, 0.0016f, 0.0095f, 0x94A3B8FF);
    float norm = static_cast<float>(clampInt(honor, -100, 100)) / 100.0f;
    if (norm > 0.01f) {
        drawRect(mid, y, (w * 0.5f) * norm, 0.0065f, leonida::kColHonorGood);
    } else if (norm < -0.01f) {
        float bw = (w * 0.5f) * (-norm);
        drawRect(mid - bw, y, bw, 0.0065f, leonida::kColHonorBad);
    }
    char hTxt[96];
    std::snprintf(hTxt, sizeof(hTxt), "%s: %+d (%s)",
                  trLang(lang, "Honra", "Honor", "Honor", "Honneur", "Ehre"),
                  honor, honorTierLabel(lang, honor));
    leonida::drawClippedText(hTxt, x, y + 0.0095f, 0.0114f, w,
                             honor >= 0 ? leonida::kColHonorGood : leonida::kColHonorBad, 0, 0);
}

// Desenha tags 3D no mundo: chamadas policiais (3.5s), falas contextuais de combate e escolha moral no nocaute
inline void drawWorld3dIndicators(
    const NemesisConfig& cfg,
    ULONGLONG now,
    const std::vector<PendingPoliceCall>& calls,
    const std::vector<ProvokedNpcState>& provoked,
    const KnockoutChoiceState& koChoice,
    const std::vector<RivalProfile>& rivals,
    const ActiveOverheadBark& bark
) {
    const int lang = cfg.language;

    // 1. Prompt de Escolha Moral no Nocaute (sempre visivel quando ativo!)
    if (koChoice.active && koChoice.rivalIdx >= 0 && koChoice.rivalIdx < static_cast<int>(rivals.size()) &&
        ENTITY::DOES_ENTITY_EXIST(koChoice.ped)) {
        const auto& r = rivals[koChoice.rivalIdx];
        float remS = (koChoice.expiresAtMs > now) ? static_cast<float>(koChoice.expiresAtMs - now) / 1000.0f : 0.0f;
        char title[140];
        char hint[180];
        std::snprintf(title, sizeof(title), "%s — %s (%.1fs)",
                      r.name.c_str(),
                      trLang(lang, "NOCAUTEADO! Decida o destino:", "KNOCKED OUT! Choose fate:",
                             "NOQUEADO! Elige su destino:", "KO! Choisissez son sort:", "KO! Waehle sein Schicksal:"),
                      remS);
        std::snprintf(hint, sizeof(hint), "[%s / LT+A] %s   |   [%s / LT+X] %s   |   %s",
                      vkKeyLabel(cfg.defuseKeyVk),
                      trLang(lang, "Poupar (+Honra)", "Spare (+Honor)", "Perdonar (+Honor)", "Epargner (+Honneur)", "Verschonen (+Ehre)"),
                      vkKeyLabel(cfg.provokeKeyVk),
                      trLang(lang, "Humilhar (Bounty 2x)", "Humiliate (2x Bounty)", "Humillar (Botin 2x)", "Humilier (Prime 2x)", "Demuetigen (2x$)"),
                      trLang(lang, "Atire p/ Executar", "Shoot to Execute", "Dispara p/ Ejecutar", "Tirez p/ Executer", "Schiessen = Exekution"));
        leonida::drawSubtlePrompt(title, hint, leonida::kColUsedCars);

        if (cfg.worldPrompts3d) {
            Vector3 pPos = ENTITY::GET_ENTITY_COORDS(koChoice.ped, TRUE);
            pPos.z += 0.95f;
            leonida::drawWorldFloatingTag(
                pPos,
                r.name + " [" + trLang(lang, "NOCAUTEADO", "DOWNED", "CAIDO", "A TERRE", "AM BODEN") + "]",
                std::string("[") + vkKeyLabel(cfg.defuseKeyVk) + "] " +
                    trLang(lang, "Poupar", "Spare", "Perdonar", "Epargner", "Verschonen") + "  |  [" +
                    vkKeyLabel(cfg.provokeKeyVk) + "] " +
                    trLang(lang, "Humilhar", "Humiliate", "Humillar", "Humilier", "Demuetigen"),
                remS / 6.5f,
                leonida::kColUsedCars
            );
        }
    }

    if (!cfg.worldPrompts3d) return;

    // 2. Barra 3D decrescente sobre NPCs ligando para a VCPD
    for (const auto& pc : calls) {
        if (!ENTITY::DOES_ENTITY_EXIST(pc.caller) || isPedDefeated(pc.caller)) continue;
        if (now >= pc.triggerAtMs) continue;
        Vector3 cPos = ENTITY::GET_ENTITY_COORDS(pc.caller, TRUE);
        cPos.z += 1.08f;
        ULONGLONG total = (pc.triggerAtMs > pc.startedAtMs) ? (pc.triggerAtMs - pc.startedAtMs) : 3500;
        ULONGLONG rem   = pc.triggerAtMs - now;
        float ratio     = static_cast<float>(rem) / static_cast<float>(total);
        char l1[80];
        char l2[96];
        std::snprintf(l1, sizeof(l1), "%s (%.1fs)",
                      trLang(lang, "LIGANDO VCPD!", "CALLING VCPD!", "LLAMANDO VCPD!", "APPEL VCPD!", "RUFT VCPD!"),
                      static_cast<float>(rem) / 1000.0f);
        std::snprintf(l2, sizeof(l2), "[%s / LT+A] %s",
                      vkKeyLabel(cfg.defuseKeyVk),
                      trLang(lang, "Acalmar / Impedir", "Defuse / Stop", "Calmar / Impedir", "Apaiser / Stopper", "Beruhigen / Stopp"));
        leonida::drawWorldFloatingTag(cPos, l1, l2, ratio, leonida::kColPolice);
    }

    // 3. Fala contextual (Taunt) sobre o Nemesis ativo
    if (bark.expiresAtMs > now && bark.ped.valid() && ENTITY::DOES_ENTITY_EXIST(bark.ped) && !ENTITY::IS_ENTITY_DEAD(bark.ped)) {
        Vector3 bPos = ENTITY::GET_ENTITY_COORDS(bark.ped, TRUE);
        bPos.z += 1.12f;
        leonida::drawWorldFloatingTag(bPos, bark.line, "", -1.0f, bark.accent);
    }

    // 4. Micro-barra de tensao sobre NPC recem-provocado (nos primeiros 3.5s apos interacao)
    for (const auto& st : provoked) {
        if (st.turnedHostile || st.anger <= 0 || (now - st.lastTouchMs > 3500)) continue;
        if (!ENTITY::DOES_ENTITY_EXIST(st.ped) || ENTITY::IS_ENTITY_DEAD(st.ped)) continue;
        Vector3 sPos = ENTITY::GET_ENTITY_COORDS(st.ped, TRUE);
        sPos.z += 1.05f;
        char l1[72];
        std::snprintf(l1, sizeof(l1), "%s: %d%%", angerStageLabelLang(lang, st.anger, st.calmed), st.anger);
        std::string l2 = std::string("[") + vkKeyLabel(cfg.provokeKeyVk) + "] +  |  [" + vkKeyLabel(cfg.defuseKeyVk) + "] -";
        leonida::drawWorldFloatingTag(sPos, l1, l2, static_cast<float>(st.anger) / 100.0f, leonida::kColHonorBad);
    }
}

} // namespace nemesis
