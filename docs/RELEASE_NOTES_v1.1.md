# Leonida Nemesis v1.1 — Tactical & Interactive Dossier Edition (by LucVoid)

**All Rights Reserved — Copyright (C) 2026 LucVoid.**

A versão **v1.1** eleva o **Leonida Nemesis** com integração completa entre o plugin C++17 (`nemesis_mod.asi`) e o motor Rust (`nemesis_core.dll`), novo Dossiê interativo em vidro fosco estilo GTA VI, suporte total a controles Xbox e PlayStation DualSense, HUD 3D contextual e adaptação tática real dos rivais.

---

## O que mudou na v1.1

### 1. Gameplay Memorável & Adaptação Tática
- **Memória da Causa da Derrota:** rivais lembram se caíram por nocaute/briga (`Anti-Briga`: voltam de escopeta `Kozlov KVGA-12` mantendo distância), tiroteio (`Veterano Tático`: +precisão, cobertura e cicatrizes visuais via `APPLY_PED_DAMAGE_PACK`) ou veículo (`Caçador Motorizado`: perseguição veicular via `TASK_VEHICLE_CHASE`).
- **Escolha Moral no Nocaute (`6.5s`):** ao derrubar um Nemesis sem matá-lo, escolha entre **Poupar (`Y` / `LT+A`)** (+Honra e Dívida de Honra), **Humilhar (`T` / `LT+X`)** (Rancor 100%, título *O Humilhado* e recompensa dobrada) ou **Executar** (eliminação definitiva, bônus em dinheiro e Sucessão de Facção).
- **Recompensas Físicas (`SET_PED_MONEY`):** derrotar um Nemesis derruba dinheiro real no chão proporcional à patente, cicatrizes e histórico dele.
- **Reencontros Cinematográficos:** banner estilo GTA VI com memória do último confronto, valor do Bounty e provocações contextuais flutuando acima do rival.

### 2. Usabilidade (UX), HUD 3D & Suporte a Controle
- **Novo Dossiê Interativo (`F8` ou `LB + D-Pad ↓`):** redesenhado em vidro fosco translúcido (`leonida_ui.h`) com barra visual de Honra (`-100..+100`), inspeção individual de rivais com histórico cronológico vindo do Rust, marcação de **Alvo de Caça Prioritária**, **Trégua Individual**, painel de **Zonas & Aliados** e ferramentas de Sandbox separadas em submenu próprio.
- **Barra 3D de Chamada Policial (`3.5s`):** indicador flutuante sobre testemunhas ligando para a VCPD para facilitar a interrupção com `Y` / `LT+A`.
- **Feedback Instantâneo (`T` `+25%` / `Y` `-35%`):** atualização in-place sem spam nos toasts e micro-barra 3D de tensão sobre o NPC provocado.
- **Controles Xbox + PlayStation DualSense:** leitura unificada via `ViceHook::getPadState` + navegação completa no menu por D-Pad e `A`/`B`.
- **5 Idiomas 100% Traduzidos:** Português (BR), Inglês, Espanhol, Francês e Alemão em todos os menus, toasts, falas e fichas.

### 3. Correções Críticas de Engenharia & Estabilidade
- **Ponte FFI C++ ↔ Rust corrigida:** sincronização real de eventos, decaimento temporal e consulta de histórico JSON com `nemesis_core.dll`, além de restauração idempotente em `storage.rs` (17/17 testes unitários passando).
- **Fim dos "Clones de Modelo":** vínculo por entidade real (`boundPed`) impede que todo policial ou membro de gangue do mesmo modelo exiba o NameCard de um rival sem relação.
- **Scanner Multi-Inimigo (`GET_PED_NEARBY_PEDS`):** rastreia até 12 combatentes feridos simultaneamente em tiroteios com vários NPCs.
- **Proteção Real de Missões da História:** integração com `ViceHook::getFlowState` pausa emboscadas automaticamente enquanto missões ou cenas da campanha estão ativas.
- **Compatibilidade Dinâmica & Hot-Reload Seguro (`Insert`):** bindings opcionais via `GetProcAddress` (compatível com ViceHook `0.6` a `0.11+`) e persistência debounced sem threads destacadas (`std::thread::detach` removido).

## Hotfixes finais v1.1
- Corrigidos hashes nativos de cicatrizes visuais (APPLY_PED_DAMAGE_PACK) e perseguicao veicular (GET_VEHICLE_PED_IS_USING / TASK_VEHICLE_CHASE).
- Chefe Nemesis garantido ao se aproximar de Operacoes Ilegais (inclusive em interiores), preservando furtividade e protecao total de missoes da historia.

