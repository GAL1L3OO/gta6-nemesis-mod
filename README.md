# Leonida Nemesis v1.1 (GTA VI)
**by LucVoid**

> **Versão:** v1.1 | **Plataforma:** GTA VI Story Mode (Offline / PC via VODKA + ViceHook)  
> **Motor:** Núcleo em Rust (`nemesis_core.dll`) + Plugin Modular C++17 (`nemesis_mod.asi`)  
> **Autor:** LucVoid (`GAL1L3OO`) — *Copyright (C) 2026 LucVoid. All Rights Reserved.* (veja [docs/LICENSE.txt](docs/LICENSE.txt))

**Leonida Nemesis v1.1** é um sistema **Nemesis** orgânico, tático e cinematográfico para **GTA VI**. Em vez de gerar inimigos artificiais do nada ou poluir o mapa, o mod observa conflitos reais nas ruas de Leonida e transforma NPCs carregados pelo próprio jogo em rivais memoráveis que **lembram como você os derrotou**, adaptam suas armas e táticas, carregam cicatrizes visuais, oferecem escolhas morais no nocaute e derrubam recompensas reais em dinheiro.

## Principais Recursos (v1.1)

- **100% Orgânico por Padrão (`organic_empty_start=1`)**: seu dossiê começa limpo e só registra NPCs reais com quem você brigou, feriu, nocauteou, provocou ou por quem foi derrotado (sem clones falsos em NPCs genéricos da mesma facção).
- **Memória da Causa da Derrota & Adaptação Tática Real**:
  - **Anti-Briga (`CAUSE_MELEE_KO`):** quem foi nocauteado no soco volta equipado com **escopeta (`Kozlov KVGA-12`)** e mantém distância para não cair nos seus punhos de novo.
  - **Veterano de Cobertura (`CAUSE_GUNSHOT`):** sobreviventes de tiroteio voltam com cicatrizes visuais (`APPLY_PED_DAMAGE_PACK`), maior precisão e movimentação tática em cobertura.
  - **Fúria do Asfalto (`CAUSE_VEHICLE`):** quem sobreviveu a atropelamento (ou rivais Rank 3–4) pode iniciar **perseguição veicular** (`TASK_VEHICLE_CHASE`).
- **Escolha Moral no Nocaute (*Poupar / Humilhar / Executar*)**:
  - Ao nocautear um Nemesis vivo, você tem `6.5s` para decidir o destino dele:
    - **`Y` / `LT + A` — Poupar:** `+Honra`, o rival cria *Dívida de Honra*, baixa o rancor e esfria a tensão na zona.
    - **`T` / `LT + X` — Humilhar:** rancor vai a `100%`, ganha o título *"O Humilhado"* e **dobra a recompensa em dinheiro (`2x Bounty`)** no próximo encontro.
    - **Atirar / Finalizar — Executar:** morte permanente no dossiê, bônus de dinheiro imediato e **Sucessão de Facção** (outro membro sobe de patente jurando vingança pelo caído).
- **Recompensa Física em Dinheiro (`SET_PED_MONEY`)**: todo Nemesis carrega dinheiro real proporcional à patente, cicatrizes e vitórias contra você.
- **HUD 3D Contextual & Banner de Reencontro Estilo GTA VI (`leonida_ui.h`)**:
  - **Barra 3D de Ligação Policial (`3.5s`):** flutua sobre a cabeça da testemunha ligando para a VCPD para que você possa acalmá-la (`Y` / `LT+A`) ou impedi-la antes de ganhar `1★`.
  - **Banner Cinematográfico de Vendetta & Falas Contextuais:** reencontros exibem o histórico da última luta, o valor do Bounty e provocações contextuais acima do rival.
  - **Dossiê Interativo em Vidro Fosco (`F8` ou `LB + D-Pad Baixo`):** inspecione a ficha completa de cada rival, veja o histórico cronológico salvo no motor Rust (`nemesis_core.dll`), marque **Alvo de Caça Prioritária**, negocie **Trégua Individual**, acompanhe sua **Barra de Honra (`-100..+100`)**, **Aliados** e calor das 5 zonas de Leonida.
- **Suporte Completo a Teclado + Controles Xbox & PlayStation DualSense**:
  - Integração nativa via `ViceHook::getPadState` (suporta XInput e SDL3/DualSense no LARP/VODKA), incluindo abertura e navegação completa do Dossiê pelo controle.
- **Proteção Completa de Missões & Hot-Reload Seguro**:
  - Pausa emboscadas e provocações automaticamente durante missões/cenas da história (`ViceHook::getFlowState` + `IS_ENTITY_A_MISSION_ENTITY`) e dentro de interiores (`GET_INTERIOR_FROM_ENTITY`).
  - Persistência debounced sem threads destacadas: zero travadinhas em tiroteios e zero risco de crash ao recarregar plugins com `Insert`.

## Controles In-Game (Teclado & Controle)

| Teclado | Controle (Xbox / PlayStation) | Ação |
| :--- | :--- | :--- |
| `F8` *(configurável)* | `LB + D-Pad ↓` (`L1 + ↓`) | Abre / fecha o Dossiê Interativo **Leonida Nemesis v1.1** |
| `T` *(configurável)* | `LT + X` (`L2 + □`) | Provoca NPC (`+25%` tensão) **ou** Humilha Nemesis nocauteado (`2x Bounty`) |
| `Y` *(configurável)* | `LT + A` (`L2 + ×`) | Acalma NPC (`-35%`), faz amizade (Polícia/Lojas) **ou** Poupa Nemesis nocauteado |
| `Setas ↑ / ↓` | `D-Pad ↑ / ↓` | Navega no Dossiê e nas fichas de rivais |
| `Enter` / `Backspace` | `A` (`×`) / `B` (`○`) | Confirma ação / volta ou fecha o Dossiê |
| `Insert` | — | Hot-reload limpo do plugin (ViceHook) |

## Instalação Rápida (VODKA + ViceHook)

1. Instale o [ViceHook](https://github.com/0x000NULL/vicehook) na pasta `mods\` do seu VODKA/LARP (ou execute `docs\INSTALAR_NO_VODKA.ps1`).
2. Copie `nemesis_mod.asi`, `nemesis_core.dll` e `nemesis_config.ini` para a pasta `mods\`.
3. Inicie o jogo normalmente — seus Nemesis surgirão organicamente dos seus conflitos pelas ruas de Leonida (5 idiomas disponíveis em `F8 -> Configurações`: **PT-BR, EN, ES, FR, DE**).

## Arquitetura & Build (Windows x64)

- **`nemesis_core/`** (Rust) — motor determinístico de memória, histórico cronológico, traços táticos, cicatrizes e persistência JSON atômica (`nemesis_api.h`).
- **`nemesis_mod/`** (C++17 + CMake/Ninja) — plugin `.asi` modularizado (`leonida_ui.h`, `nemesis_models.h`, `nemesis_config.h`, `nemesis_core_bridge.h`, `nemesis_tactics.h`, `nemesis_ui_menu.h`, `nemesis_mod.cpp`) com compatibilidade dinâmica para ViceHook `0.6` a `0.11+`.
- **`docs/`** — [RELEASE_NOTES_v1.1.md](docs/RELEASE_NOTES_v1.1.md), [RELEASE_NOTES_v1.0.md](docs/RELEASE_NOTES_v1.0.md) e [LICENSE.txt](docs/LICENSE.txt).

## Permissões e Créditos
- **Autor:** **LucVoid** (`GAL1L3OO`) — *Copyright (C) 2026 LucVoid. All Rights Reserved.*
- **Créditos de terceiros:** `0x000NULL` pelo **ViceHook SDK**.
