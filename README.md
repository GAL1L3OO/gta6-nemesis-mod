# Leonida Nemesis v1.0 (GTA VI)
**by LucVoid**

> **Versão:** v1.0 | **Plataforma:** GTA VI Story Mode (Offline / PC via VODKA + ViceHook)  
> **Motor:** Núcleo em Rust (`nemesis_core.dll`) + Plugin C++17 (`nemesis_mod.asi`)  
> **Autor:** LucVoid (`GAL1L3OO`) — *Copyright (C) 2026 LucVoid. All Rights Reserved.* (veja [docs/LICENSE.txt](docs/LICENSE.txt))

**Leonida Nemesis v1.0** é um sistema **Nemesis** orgânico, leve e minimalista para **GTA VI**. Em vez de gerar inimigos artificiais do nada ou poluir o mapa, o mod observa conflitos reais e transforma NPCs carregados pelo próprio jogo em até **5 Nemesis memoráveis** que evoluem, ganham títulos dinâmicos e voltam para acertar as contas.

## Principais Recursos (v1.0)

- **100% Orgânico (Zero `CREATE_PED`)**: nenhum inimigo é criado do nada em telhados, praias ou áreas aleatórias. Seu dossiê começa vazio e só registra NPCs reais com quem você brigou, feriu, provocou ou por quem foi derrotado.
- **Classificação Estrita pelo Modelo Real**: VCPD/SWAT, gangues reais de Leonida (*Italian Mafia, Kingfishers, M7 Mara, Polilla Negra, San4San*) e civis de rua são reconhecidos exclusivamente pelo hash real do modelo carregado — nunca por quadrantes genéricos do mapa.
- **Até 5 Nemesis Memoráveis com Títulos Dinâmicos**: cada rival evolui do Nível `1` ao `4` com cicatrizes, rancor, moral em combate (covardes fogem com vida `< 35%`) e títulos dinâmicos (*O Implacável*, *Carrasco*, *Cicatriz de Ferro*, *Sobrevivente*, *Sede de Vingança*, *Caçador da VCPD*, *Oportunista*).
- **Retorno Orgânico & Otimização**:
  - Input e HUD a 60+ FPS (`WAIT(0)`), lógica de mundo em tick desacoplado de `350ms`.
  - Polícia Nemesis entra apenas durante perseguições reais (`2+★`) usando policiais já carregados pelo jogo.
  - **Interior Safety & Proteção de Missões/Golpes**: pausa retornos e bloqueia provocações dentro de interiores/lojas (`GET_INTERIOR_FROM_ENTITY`) e ignora estritamente NPCs de missão (`IS_ENTITY_A_MISSION_ENTITY`) em combates, provocações e retornos para nunca interferir em assaltos ou cenas da história.
  - **Disfarce de Veículo & Despawn Limpo**: dirigir dificulta reconhecimento; rivais a mais de `155m` por `10s` são liberados de forma limpa (`TASK_WANDER_STANDARD` + `SET_PED_AS_NO_LONGER_NEEDED`).
  - **Memory Decay**: o rancor esfria gradualmente conforme o relógio do jogo avança.
- **UI Minimalista estilo GTA VI (`leonida_ui.h`)**: toasts translúcidos discretos no canto superior esquerdo, Name Card compacto ao mirar e Dossiê enxuto no **`F8`** (sem conflito com `F4` do ViceMenu nem `F11` Noclip do ViceHook).
- **Configuração editável (`nemesis_config.ini`)**: ajuste tick, cooldown, limite de Nemesis, nível de notificação, tecla do menu (`menu_key_vk=119`) e ativação da provocação (`provoke_enabled=1`), recarregando ao vivo dentro do jogo.

## Controles In-Game

| Tecla / Controle | Ação |
| :--- | :--- |
| `F8` | Abre / fecha o Dossiê **Leonida Nemesis v1.0** *(configurável via `menu_key_vk=119` no `nemesis_config.ini`)* |
| `T` ou `LT + X` | Provoca o NPC mirado ou próximo (`+25%` de tensão até virar Nemesis em `100%`) |
| `Y` ou `LT + A` | Acalma o NPC provocado (`-35%` de tensão) |
| `Setas ↑ / ↓` | Navega no Dossiê |
| `Enter` / `Backspace` | Confirma / volta ou fecha |
| `Insert` | Hot reload do plugin sem reiniciar o jogo (ViceHook) |

## Instalação Rápida (VODKA + ViceHook)

1. Instale o [ViceHook](https://github.com/0x000NULL/vicehook) na pasta `mods\` do seu VODKA/LARP.
2. Copie `nemesis_mod.asi`, `nemesis_core.dll` e `nemesis_config.ini` para a pasta `mods\`.
3. Inicie o jogo normalmente — o dossiê começa limpo e seus Nemesis surgem organicamente conforme você joga.

## Arquitetura & Build (Windows x64)

- **`nemesis_core/`** (Rust) — motor de memória, rancor, eventos e interface C-ABI (`nemesis_api.h`).
- **`nemesis_mod/`** (C++17 + CMake/Ninja) — plugin `.asi` para **ViceHook SDK** (`deps/vicehook`).
- **`docs/`** — [RELEASE_NOTES_v1.0.md](docs/RELEASE_NOTES_v1.0.md) e [LICENSE.txt](docs/LICENSE.txt).

## Permissões e Créditos
- **Autor:** **LucVoid** — *Copyright (C) 2026 LucVoid. All Rights Reserved.*
- **Créditos de terceiros:** `0x000NULL` pelo **ViceHook SDK**.
