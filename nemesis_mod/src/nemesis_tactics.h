// Leonida Nemesis v1.1 — Taticas Reais de Combate GTA VI, Causa da Derrota, Cicatrizes, Bounty & Perseguicao (by LucVoid)
#pragma once
#include "natives.h"
#include "vh_compat.h"
#include "nemesis_models.h"
#include <cmath>

namespace nemesis {

// Hashes JOAAT padrao do motor RAGE para Damage Packs (cicatrizes/sangue visuais)
static constexpr Hash kDmgPackBigHitFront = 0x26E9DC9Cu; // "BigHitByVehicle" / hematomas fortes
static constexpr Hash kDmgPackHOSPITAL0   = 0x70E5C45Fu; // "HOSPITAL_0" cicatrizes faciais/corpo
static constexpr Hash kDmgPackSCR_Torture = 0x33F989B7u; // "SCR_Torture" escoriacoes de briga

inline bool isMissionEntitySafe(Entity e) {
    if (!e.valid() || !nativeExists(0xB24B442EEC7E6F09ull)) return false;
    return ENTITY::IS_ENTITY_A_MISSION_ENTITY(e) != FALSE;
}

inline bool isPlayerInAnyVehicleSafe(Ped me) {
    if (nativeExists(0xE2DA35F466854298ull)) {
        return PED::IS_PED_IN_ANY_VEHICLE(me, FALSE, FALSE, FALSE) != FALSE;
    }
    return false;
}

inline Vehicle getPedVehicleSafe(Ped p) {
    if (!p.valid() || !nativeExists(0xE5D157829F6B52FEull)) return Vehicle{};
    return PED::GET_VEHICLE_PED_IS_USING(p, FALSE);
}

// Detecta nocaute/desmaio nao-letal (briga corpo a corpo, taser, queda incapacitante)
inline bool isPedKnockedOut(Ped p) {
    if (!p.valid() || !ENTITY::DOES_ENTITY_EXIST(p)) return false;
    if (ENTITY::IS_ENTITY_DEAD(p) != FALSE) return false;
    if (nativeExists(0x7736AFC7CCE82124ull) &&
        (PED::IS_PED_DEAD_OR_DYING(p, TRUE) != FALSE || PED::IS_PED_DEAD_OR_DYING(p, FALSE) != FALSE)) return true;
    if (nativeExists(0xA912A57F27C6BAF8ull) && PED::IS_PED_FATALLY_INJURED(p) != FALSE) return true;
    if (nativeExists(0x4BEC7117B045331Cull) && PED::IS_PED_BEING_STUNNED(p, 0) != FALSE) return true;
    int hp = nativeExists(0x158C3F087DC97878ull) ? ENTITY::GET_ENTITY_HEALTH(p) : 200;
    if (hp <= 100) return true;
    if (nativeExists(0xA7E3A4AAB81B1688ull) && PED::IS_PED_RAGDOLL(p) != FALSE) {
        if (hp <= 155) return true;
    }
    return false;
}

inline bool isPedDefeated(Ped p) {
    if (!p.valid() || !ENTITY::DOES_ENTITY_EXIST(p)) return false;
    if (ENTITY::IS_ENTITY_DEAD(p) != FALSE) return true;
    return isPedKnockedOut(p);
}

// Verifica se o ped esta DE PE, consciente e apto a ser promovido como Chefe/Rival vivo (nunca escolhe desmaiados no chao!)
inline bool isPedAliveAndFightReady(Ped p) {
    if (!p.valid() || !ENTITY::DOES_ENTITY_EXIST(p)) return false;
    if (isPedDefeated(p)) return false;
    if (nativeExists(0xA7E3A4AAB81B1688ull) && PED::IS_PED_RAGDOLL(p) != FALSE) return false;
    if (nativeExists(0x79213F09C1A6D2FBull) && PED::IS_PED_FALLING_OVER(p) != FALSE) return false;
    if (nativeExists(0x158C3F087DC97878ull) && ENTITY::GET_ENTITY_HEALTH(p) <= 115) return false;
    return true;
}

// Classifica COMO o jogador derrotou o rival para gerar memoria, cicatriz e contra-tatica
inline int detectDefeatCause(Ped target, Ped me, bool wasKnockedOut) {
    if (isPlayerInAnyVehicleSafe(me)) {
        Vector3 myPos = ENTITY::GET_ENTITY_COORDS(me, TRUE);
        Vector3 tPos  = ENTITY::GET_ENTITY_COORDS(target, TRUE);
        float dx = myPos.x - tPos.x, dy = myPos.y - tPos.y;
        if (dx * dx + dy * dy <= 14.0f * 14.0f) {
            return CAUSE_VEHICLE;
        }
    }
    if (wasKnockedOut) {
        return CAUSE_MELEE_KO;
    }
    if (nativeExists(0x4D2D23A6E9001BD5ull)) {
        Hash cod = PED::GET_PED_CAUSE_OF_DEATH(target);
        // Hashes classicos RAGE de atropelamento / colisao veicular
        if (cod == 0xA36D413Eu || cod == 0x07FC7D7Au || cod == 0x53944790u) {
            return CAUSE_VEHICLE;
        }
        // Unarmed / Melee
        if (cod == 0xA2719263u || cod == 0x99B507EAu) {
            return CAUSE_MELEE_KO;
        }
    }
    return CAUSE_GUNSHOT;
}

inline void registerDefeatAdaptation(RivalProfile& r, int cause) {
    r.lastCause = cause;
    if (cause == CAUSE_MELEE_KO) {
        r.traitFlags |= TRAIT_ANTI_MELEE;
    } else if (cause == CAUSE_VEHICLE) {
        r.traitFlags |= TRAIT_ROAD_HUNTER;
    } else if (cause == CAUSE_GUNSHOT) {
        r.traitFlags |= TRAIT_COVER_VET;
    } else if (cause == CAUSE_HUMILIATED) {
        r.traitFlags |= TRAIT_HUMILIATED;
    } else if (cause == CAUSE_SPARED) {
        r.traitFlags |= TRAIT_HONOR_BOUND;
    } else if (cause == CAUSE_KILLED_PLAYER) {
        r.traitFlags |= TRAIT_UNSTOPPABLE;
    }
    r.weaponKey = weaponForRival(r);
}

inline void triggerSubtleCamImpact(float intensity = 0.22f) {
    if (nativeExists(0xAFADFAD6264CE4B9ull)) {
        CAM::SHAKE_GAMEPLAY_CAM(0, intensity);
    }
}

// Configura HP, IA de combate diferenciada, cicatrizes visuais, bounty em dinheiro real e perseguicao veicular
inline int applyRivalTacticsAndBuffs(Ped ped, Ped me, const RivalProfile& r, bool startCombatImmediately = true) {
    int maxHp = 210 + (r.rank - 1) * 95
              + ((r.temperament == TEMP_AGGRESSIVE || (r.traitFlags & TRAIT_UNSTOPPABLE)) ? 50 : 0)
              + ((r.traitFlags & TRAIT_HUMILIATED) ? 35 : 0);

    if (nativeExists(0x7A68274AE9918309ull)) {
        ENTITY::SET_ENTITY_MAX_HEALTH(ped, maxHp);
    }
    ENTITY::SET_ENTITY_HEALTH(ped, maxHp, Entity{}, FALSE, FALSE);

    // 1. Bounty real no corpo: quando o jogador derrota o Nemesis, ele derruba dinheiro real no chao!
    if (nativeExists(0x797B3E4A563769F1ull)) {
        PED::SET_PED_MONEY(ped, r.bountyDollars());
    }

    // 2. Precisao e Habilidade Tatica escalonadas por Rank + Tracos aprendidos
    int accuracy = 34 + (r.rank - 1) * 14
                 + ((r.temperament == TEMP_COLD) ? 10 : 0)
                 + ((r.traitFlags & TRAIT_COVER_VET) ? 14 : 0);
    if (accuracy > 88) accuracy = 88;
    if (nativeExists(0xE2B62149851047A3ull)) {
        PED::SET_PED_ACCURACY(ped, accuracy);
    }

    // Combat Ability: 0=Fraco, 1=Medio, 2=Profissional
    int ability = (r.rank >= 3 || (r.traitFlags & TRAIT_COVER_VET)) ? 2 : ((r.rank == 2) ? 1 : 0);
    if (nativeExists(0xC94D0257389DD3F2ull)) {
        PED::SET_PED_COMBAT_ABILITY(ped, ability);
    }

    // Combat Movement: 1=Defensivo/Cobertura, 2=Ofensivo, 3=Suicida/Implacavel
    int movement = 2;
    if (r.temperament == TEMP_COLD || (r.traitFlags & TRAIT_COVER_VET)) movement = 1;
    if (r.temperament == TEMP_AGGRESSIVE || (r.traitFlags & (TRAIT_UNSTOPPABLE | TRAIT_HUMILIATED))) movement = 2;
    if (nativeExists(0x65042FA8B2635EFFull)) {
        PED::SET_PED_COMBAT_MOVEMENT(ped, movement);
    }

    // Combat Range: 0=Perto, 1=Medio, 2=Longe (Anti-Melee evita encostar pra nao levar nocaute!)
    int range = 1;
    if (r.traitFlags & TRAIT_ANTI_MELEE) range = 1;
    else if (r.traitFlags & TRAIT_COVER_VET) range = 2;
    else if (r.temperament == TEMP_AGGRESSIVE) range = 0;
    if (nativeExists(0x4DC1B684C39F98B8ull)) {
        PED::SET_PED_COMBAT_RANGE(ped, range);
    }

    // Impede que rivais agressivos/humilhados fujam por tiros aleatorios
    if ((r.temperament == TEMP_AGGRESSIVE || (r.traitFlags & (TRAIT_UNSTOPPABLE | TRAIT_HUMILIATED))) &&
        nativeExists(0x837128368F5D2EECull)) {
        PED::SET_PED_FLEE_ATTRIBUTES(ped, 0, FALSE);
    }

    // 3. Cicatrizes visuais em veteranos que ja sobreviveram a confrontos anteriores
    if (r.scars >= 1 && nativeExists(0x7734F6C0B9206E78ull)) {
        Hash pack = (r.lastCause == CAUSE_MELEE_KO) ? kDmgPackSCR_Torture
                  : (r.lastCause == CAUSE_VEHICLE)  ? kDmgPackBigHitFront
                                                    : kDmgPackHOSPITAL0;
        PED::APPLY_PED_DAMAGE_PACK(ped, pack, 0.65f, 1.0f);
    }

    // 4. Arma adaptada (ex: escopeta se apanhou no soco antes)
    vhGiveWeapon(ped, weaponForRival(r));

    // 5. Se o rival ja estiver dirigindo um veiculo e o jogador estiver de carro -> Perseguicao Veicular!
    if (startCombatImmediately) {
        Vehicle rivalVeh = getPedVehicleSafe(ped);
        if (rivalVeh.valid() && isPlayerInAnyVehicleSafe(me) &&
            (r.rank >= 3 || (r.traitFlags & TRAIT_ROAD_HUNTER)) &&
            nativeExists(0xFC9C4CACC3F7571Cull)) {
            TASK::TASK_VEHICLE_CHASE(ped, me, 0);
            if (nativeExists(0x5341B1229C649BD0ull)) {
                TASK::SET_TASK_VEHICLE_CHASE_IDEAL_PURSUIT_DISTANCE(ped, 12.0f);
            }
        } else if (nativeExists(0xF8453B7B0E991B7Bull)) {
            TASK::TASK_COMBAT_PED(ped, me, 0, 0, 16, 0);
        }
    }

    return maxHp;
}

} // namespace nemesis
