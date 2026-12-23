// Leonida Nemesis v1.1 — Configuracao Completa (nemesis_config.ini) (by LucVoid)
#pragma once
#include "nemesis_models.h"
#include <cstdlib>
#include <fstream>
#include <string>

namespace nemesis {

struct NemesisConfig {
    // Teclas configuraveis via INI
    int  menuKeyVk          = 119;  // VK_F8 (119)
    int  provokeKeyVk       = 84;   // 'T' (84)
    int  defuseKeyVk        = 89;   // 'Y' (89)

    // Modo 100% organico (dossie comeca vazio na primeira sessao, fiel ao README)
    bool organicEmptyStart  = true;

    // Parametros de simulacao e performance
    int  logicTickMs        = 350;
    int  ambushCooldownS    = 180;
    int  memoryDecayHours   = 6;
    int  maxActiveNemeses   = 5;
    int  notifyLevel        = 1;    // 0=Silencioso, 1=Eventos & Interacoes, 2=Completo
    bool livingLegend       = true;
    bool interiorSafety     = true;
    bool missionProtection  = true; // Pausa emboscadas em missoes da historia (getFlowState + MissionEntity)
    bool provokeEnabled     = true;
    int  provokeStep        = 25;   // +25% por aperto de T / LT+X (4 apertos = 100% Hostil)
    int  defuseStep         = 35;   // -35% por aperto de Y / LT+A
    int  callWindowMs       = 3500; // Janela de 3.5s para impedir denuncia policial
    bool nameCard           = true;
    bool worldPrompts3d     = true; // Tags 3D flutuantes sobre NPC ligando p/ policia, falas e nocaute

    // Modulos ajustaveis em tempo real no menu F8
    int  language           = LANG_PT;
    bool presetFull         = true;
    bool autoAmbushes       = true;
    bool policeNemesis      = true;
    bool opsAndMissions     = true;
    bool shopsAndStreet     = true;
    bool combatMorale       = true;
};

inline std::string trimIniStr(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

inline int clampInt(int v, int lo, int hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

inline void writeNemesisIni(const std::string& path, const NemesisConfig& cfg) {
    if (path.empty()) return;
    std::ofstream f(path, std::ios::trunc);
    if (!f) return;
    f << "# Leonida Nemesis v1.1 - Configuracao (by LucVoid)\n";
    f << "# Edite e recarregue ao vivo no jogo em: F8 -> Configuracoes -> Recarregar INI\n\n";
    f << "[Nemesis]\n";
    f << "# Tecla para abrir/fechar o Dossie (119=F8, 118=F7, 120=F9, 121=F10)\n";
    f << "menu_key_vk=" << cfg.menuKeyVk << "\n\n";
    f << "# Teclas de interacao a pe: Provocar (84=T) e Acalmar/Poupar (89=Y)\n";
    f << "provoke_key_vk=" << cfg.provokeKeyVk << "\n";
    f << "defuse_key_vk=" << cfg.defuseKeyVk << "\n\n";
    f << "# 1 = Dossie comeca limpo e 100% organico | 0 = Inicia com elenco demonstrativo\n";
    f << "organic_empty_start=" << (cfg.organicEmptyStart ? 1 : 0) << "\n\n";
    f << "# Intervalo do tick de logica de mundo em ms (padrao 350)\n";
    f << "logic_tick_ms=" << cfg.logicTickMs << "\n\n";
    f << "# Cooldown minimo (segundos) entre emboscadas organicas\n";
    f << "ambush_cooldown_sec=" << cfg.ambushCooldownS << "\n\n";
    f << "# Horas no relogio do jogo para o rancor e calor de faccoes esfriarem naturalmente\n";
    f << "memory_decay_hours=" << cfg.memoryDecayHours << "\n\n";
    f << "# Maximo de Nemesis ativos no dossie (padrao 5, max 24)\n";
    f << "max_active_nemeses=" << cfg.maxActiveNemeses << "\n\n";
    f << "# Nivel de notificacoes sutis (0=Silencioso, 1=Eventos e Interacoes, 2=Completo)\n";
    f << "notify_level=" << cfg.notifyLevel << "\n\n";
    f << "# Efeito Lenda Viva: NPCs comuns podem fugir ao reconhecer sua infamia (1=ON, 0=OFF)\n";
    f << "living_legend=" << (cfg.livingLegend ? 1 : 0) << "\n\n";
    f << "# Seguranca de Interiores e Protecao de Missoes/Golpes da Historia (1=ON, 0=OFF)\n";
    f << "interior_safety=" << (cfg.interiorSafety ? 1 : 0) << "\n";
    f << "mission_protection=" << (cfg.missionProtection ? 1 : 0) << "\n\n";
    f << "# Provocacao (T / LT+X) e passos de tensao/amenizacao em %\n";
    f << "provoke_enabled=" << (cfg.provokeEnabled ? 1 : 0) << "\n";
    f << "provoke_step=" << cfg.provokeStep << "\n";
    f << "defuse_step=" << cfg.defuseStep << "\n\n";
    f << "# Janela em ms para impedir um civil/lojista de ligar para a VCPD (padrao 3500)\n";
    f << "call_window_ms=" << cfg.callWindowMs << "\n\n";
    f << "# HUD contextual: Cartao ao Mirar e Indicadores 3D flutuantes no mundo\n";
    f << "name_card=" << (cfg.nameCard ? 1 : 0) << "\n";
    f << "world_prompts_3d=" << (cfg.worldPrompts3d ? 1 : 0) << "\n";
}

inline bool loadNemesisIniFile(const std::string& path, NemesisConfig& cfg) {
    if (path.empty()) return false;
    std::ifstream f(path);
    if (!f) {
        writeNemesisIni(path, cfg);
        return false;
    }
    bool sawNewKeys = false;
    std::string line;
    while (std::getline(f, line)) {
        std::string t = trimIniStr(line);
        if (t.empty() || t[0] == '#' || t[0] == ';' || t[0] == '[') continue;
        size_t eq = t.find('=');
        if (eq == std::string::npos) continue;
        std::string k = trimIniStr(t.substr(0, eq));
        std::string v = trimIniStr(t.substr(eq + 1));
        int iv = std::atoi(v.c_str());

        if (k == "menu_key_vk")              { cfg.menuKeyVk = clampInt(iv, 8, 254); sawNewKeys = true; }
        else if (k == "provoke_key_vk")      { cfg.provokeKeyVk = clampInt(iv, 8, 254); }
        else if (k == "defuse_key_vk")       { cfg.defuseKeyVk = clampInt(iv, 8, 254); }
        else if (k == "organic_empty_start") { cfg.organicEmptyStart = (iv != 0); }
        else if (k == "logic_tick_ms")       { cfg.logicTickMs = clampInt(iv, 100, 1500); }
        else if (k == "ambush_cooldown_sec" || k == "return_cooldown_sec")
                                             { cfg.ambushCooldownS = clampInt(iv, 45, 600); }
        else if (k == "memory_decay_hours")  { cfg.memoryDecayHours = clampInt(iv, 1, 72); }
        else if (k == "max_active_nemeses" || k == "max_nemeses")
                                             { cfg.maxActiveNemeses = clampInt(iv, 3, 24); }
        else if (k == "notify_level")        { cfg.notifyLevel = clampInt(iv, 0, 2); }
        else if (k == "living_legend")       { cfg.livingLegend = (iv != 0); }
        else if (k == "interior_safety")     { cfg.interiorSafety = (iv != 0); }
        else if (k == "mission_protection")  { cfg.missionProtection = (iv != 0); }
        else if (k == "provoke_enabled")     { cfg.provokeEnabled = (iv != 0); }
        else if (k == "provoke_step")        { cfg.provokeStep = clampInt(iv, 10, 50); }
        else if (k == "defuse_step")         { cfg.defuseStep = clampInt(iv, 15, 60); }
        else if (k == "call_window_ms")      { cfg.callWindowMs = clampInt(iv, 1500, 8000); }
        else if (k == "name_card")           { cfg.nameCard = (iv != 0); }
        else if (k == "world_prompts_3d")    { cfg.worldPrompts3d = (iv != 0); }
    }
    // Se era um INI antigo sem menu_key_vk, atualiza o arquivo mantendo os valores carregados
    if (!sawNewKeys) {
        writeNemesisIni(path, cfg);
    }
    return true;
}

} // namespace nemesis
