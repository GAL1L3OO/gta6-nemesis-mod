# Leonida Nemesis v1.0 — Essential Edition (by LucVoid)

**All Rights Reserved — Copyright (c) 2026 LucVoid.**

**Leonida Nemesis v1.0** é um sistema Nemesis orgânico e minimalista para **GTA VI (VODKA / ViceHook)**, construído em **C++17 (`nemesis_mod.asi`) + Rust (`nemesis_core.dll`)** com notificações sutis estilo GTA VI (`leonida_ui.h`).

## Arquitetura Essencial v1.0
- **100% Orgânico (Zero `CREATE_PED`)**: nenhum rival é criado artificialmente do nada em telhados, praias ou spas. Seu dossiê começa vazio e só registra NPCs reais com quem você entrou em conflito.
- **Classificação estrita por modelo real**: VCPD, gangues reais de Leonida (*Italian Mafia, Kingfishers, M7 Mara, Polilla Negra, San4San*) e civis de rua são identificados pelo hash real do modelo do ped — nunca por quadrantes genéricos do mapa.
- **Até 5 Nemesis Memoráveis**: cada rival evolui com **Títulos Dinâmicos** (*O Implacável*, *Carrasco*, *Cicatriz de Ferro*, *Sobrevivente*, *Sede de Vingança*, *Caçador da VCPD*, *Oportunista*), Nível (`1–4`), Cicatrizes, Rancor e Moral (covardes fogem com vida `< 35%`).
- **Otimização e Fluidez**: input/HUD a 60+ FPS (`WAIT(0)`), lógica de mundo em tick de `350ms`, *Interior Safety*, disfarce de veículo, *Memory Decay* ligado ao relógio do jogo e despawn limpo `> 155m`.
- **Dossiê enxuto sem conflito de teclas (`F11`)**: evita conflito com `F8` (câmera do VODKA) e `F4` (ViceMenu), com configuração ao vivo em `nemesis_config.ini`.

## Controles
- `F11`: Abrir Dossiê **Leonida Nemesis v1.0** (configurável via `menu_key_vk` no `nemesis_config.ini`)
- `T` ou `LT + X`: Provocar NPC (sobe tensão até virar Nemesis)
- `Y` ou `LT + A`: Acalmar NPC
