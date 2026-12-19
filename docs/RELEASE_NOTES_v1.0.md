# Leonida Nemesis v1.0 — Living Leonida (by LucVoid)

**All Rights Reserved — Copyright (c) 2026 LucVoid.**

**Leonida Nemesis v1.0** traz um sistema dinâmico de rivais, reputação, amizade seletiva e reação policial orgânica para **GTA VI (VODKA v0.7.6 / ViceHook)**, com engine híbrida em **C++17 (`nemesis_mod.asi`) + Rust (`nemesis_core.dll`)** e notificações sutis no estilo GTA VI (`leonida_ui.h`).

## Novidades da Atualização v1.0 (Fases 1, 2 e 3)

### Fase 1 — Base Limpa e Fluida
- **Desacoplamento de FPS (`logic_tick_ms = 350`)**: HUD, inputs (`T`/`Y`, `F8`, controle) e chamadas policiais rodam a 60+ FPS (`WAIT(0)`), enquanto scans de mundo, aliados, polícia vinculada e emboscadas rodam em um tick otimizado de 350 ms.
- **Segurança em Interiores (`interior_safety`)**: detecta interiores (`GET_INTERIOR_FROM_ENTITY`) e pausa emboscadas automáticas e provocação passiva em locais fechados.
- **Configuração editável (`nemesis_config.ini`)**: criado automaticamente em `mods\` e recarregável ao vivo em `F8 -> Configurações -> Recarregar nemesis_config.ini`.
- **Níveis de Notificação (`notify_level`)**: `0` (Silencioso), `1` (Eventos Principais — padrão) ou `2` (Completo), sempre em toasts translúcidos e discretos no canto superior esquerdo.

### Fase 2 — Profundidade Orgânica
- **Esquecimento Gradual (*Memory Decay*)**: ligado ao relógio do jogo (`memory_decay_hours = 6`), esfria gradualmente o rancor dos rivais, reduz a tensão das facções e remove bloqueios antigos de lojistas.
- **Disfarce de Veículo & Despawn Inteligente**: dirigir reduz a chance de reconhecimento e aumenta o intervalo de emboscadas; rivais que ficam a mais de 155 m por 10 s são liberados de forma limpa (`TASK_WANDER_STANDARD` + `SET_PED_AS_NO_LONGER_NEEDED`) sem deixar NPCs parados na rua.
- **Janela de Chamada Policial Interrompível (`call_window_ms = 3500`)**: quando civis ou lojistas ligam para a polícia, você tem 3,5 segundos para impedi-los ou acalmá-los (`Y` / `LT+A`) antes de receber `1★`.

### Fase 3 — Identidade e Agência do Jogador
- **Limite de 5 Nemesis Memoráveis (`max_active_nemeses = 5`)**: substitui listas genéricas por até 5 rivais marcantes com **Títulos Dinâmicos** (*O Implacável*, *Carrasco*, *Cicatriz de Ferro*, *Sobrevivente*, *Sede de Vingança*, *Caçador da VCPD*, *Chefe do Submundo*, *Oportunista*).
- **Recompensas ao Derrotar Nemesis**: derrubar um Nemesis reduz a pressão local da facção e ajusta sua Honra/Reputação.
- **Efeito Lenda Viva (`living_legend`)**: com alta infâmia no território ou honra baixa, NPCs de rua e gangues de baixo escalão podem reconhecer você e fugir em pânico ao serem provocados.
- **Trégua / Redenção no menu `F8`**: esfria o rancor geral, corta pela metade o calor das facções e libera lojistas bloqueados.

## Controles
- `F8`: Abrir menu **Leonida Nemesis v1.0**
- `T` ou `LT + X`: Provocar / ameaçar NPC
- `Y` ou `LT + A`: Acalmar NPC / construir amizade (Polícia e Lojistas viram aliados aos `60%`)
