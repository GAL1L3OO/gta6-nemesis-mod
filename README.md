# NEMESIS SYSTEM — Living Leonida (GTA VI)
**by LucVoid**

> **Versão atual:** v0.5 | **Plataforma:** GTA VI Story Mode (Offline / PC via VODKA + ViceHook)  
> **Motor:** Núcleo nativo em Rust (`nemesis_core.dll`) + Plugin C++17 (`nemesis_mod.asi`)  
> **Autor:** LucVoid (`GAL1L3OO`) — *Copyright (C) 2026 LucVoid. All Rights Reserved.* (veja [docs/LICENSE.txt](docs/LICENSE.txt))

Um sistema **Nemesis** completo criado do zero para o **GTA VI**. Em vez de NPCs genéricos que somem depois de um tiroteio, **policiais, membros de gangues, operadores de Operações Ilegais, inimigos de missões, comerciantes e civis de Leonida passam a lembrar de você**, evoluem de patente, reagem com temperamento e moral próprios em combate e voltam para acertar as contas.

## Principais Recursos (v0.5 — Living Leonida)

### 1. Cartão de Identidade ao Mirar (`Name Card on Target`)
- Ao mirar em qualquer NPC vivo carregado no mapa, exibe um cartão discreto com **Nome, Facção, Patente, Temperamento, HP e Rancor**.
- Se o NPC já for um rival registrado, mostra seu dossiê completo e status em combate; se for um NPC novo do mapa, gera identidade consistente para aquele ped.

### 2. Temperamento, Moral em Combate e Sucessão de Liderança
- Cada rival possui temperamento persistente:
  - **Agressivo:** ganha +40 HP extra e nunca recua.
  - **Frio:** calculista, traz escolta mais cedo (a partir da patente 2).
  - **Covarde:** quando a vida cai abaixo de **35%**, entra em pânico e foge (`TASK_FLEE_PED`), registra a fuga no Feed e ganha **+18 de rancor** se escapar vivo.
  - **Leal:** ao ser derrotado, aumenta o rancor (`+6`) dos demais rivais da mesma categoria.
- **Sucessão:** derrubar um líder nível 4 promove automaticamente o próximo rival da mesma facção para preencher o vácuo de poder.

### 3. Feed de Leonida, Configurações Modulares & Multi-Idioma (`F8`)
- **Suporte a 5 Idiomas (troca instantânea em tempo real):** **Português (BR), English (US), Español, Français e Deutsch** — alterne direto em `F8 → Configurações, Presets & Idioma` com salvamento automático.
- **Feed de Leonida (Notícias & Dossiê):** aba dedicada no menu `F8` registrando os últimos eventos, promoções, fugas, abates e sucessões.
- **Configurações & Presets (`COMPLETO` / `LEVE`):** ative ou desative módulos individualmente (*Cartão ao Mirar, Emboscadas Automáticas, Polícia Nemesis, Operações Ilegais & Missões, Lojas & Civis, Moral em Combate*).
- **Salvamento Assíncrono:** gravação em segundo plano (sem travadinhas durante tiroteios) + limite automático de cache.

### 4. Polícia com Memória (VCPD → SWAT) & Gangues por Território
- **Polícia:** sobe de *Oficial VCPD (200 HP, Duke 1922) → Sargento VCPD (290 HP, Kozlov KVGA-12) → Tenente SWAT (380 HP, BZI Vatra + 1 escolta) → Capitão Tático (470 HP, SWAT Blindado, Duke 556 + 2 escoltas)* e entra automaticamente em perseguições com **2+ estrelas**.
- **5 Gangues Territoriais de Leonida:**
  - **Vice Beach (Leste):** Italian Mafia
  - **Downtown Vice City (Centro):** Kingfishers
  - **Leonida Keys (Sul):** San4San
  - **Grassrivers (Norte):** Polilla Negra
  - **Port Gellhorn / VCIA (Oeste):** M7 Mara

### 5. Operações Ilegais, NPCs de Missões, Lojas & Civis
- **Operações Ilegais (todas as 7 facções):** *Kingfishers, Kolt e Associados, M7, San4San, PTT Youngin$, Irmãos Guardia e Outros Criminosos* (*Vigia → Operador Ilegal → Chefe de Operação → Barão do Crime*).
- **NPCs de Missões / História:** detecção não-destrutiva (`IS_ENTITY_A_MISSION_ENTITY`) que nunca quebra scripts de missão (*Alvo de Missão → Sobrevivente → Rival de História → Arquivilão*).
- **Lojas, Segurança Privada e Civis da Rua:** atendentes (Ammu-Nation, postos, joalherias, Burger Shot, bancos), seguranças privados e civis aleatórios entram no sistema, com **contagem crescente de abates** por facção (a cada 3 abates do mesmo grupo, o rival principal sobe de patente) e promoção ao vivo de NPCs já carregados no mapa.

### 6. Persistência, Reset e Assinatura de Autoria
- Estado gerenciado pelo núcleo em **Rust** (`nemesis_core.dll`) e salvo em `nemesis_state.json` + `nemesis_roster.txt`.
- Opção **Resetar Ranking e Memória** no menu `F8` (com confirmação em 2 cliques).
- Metadados Windows `VERSIONINFO`, créditos `by LucVoid`, trava de integridade FNV-1a e `SHA256SUMS.txt` nos releases.

## Controles In-Game

| Tecla | Ação |
| :--- | :--- |
| `F8` | Abre / fecha o menu **Nemesis System v0.5** *(sem conflito com `F4` do ViceMenu ou `F9`/`F10` do VODKA)* |
| `Setas ↑ / ↓` | Navega pelas opções |
| `Enter` | Seleciona / alterna |
| `Backspace` | Volta / fecha |
| `Insert` | Hot reload do plugin sem reiniciar o jogo (ViceHook) |

## Arquitetura & Build (Windows x64)
- **`nemesis_core/`**, **`nemesis_bridge/`**, **`nemesis_host/`** (Rust) — motor de memória, rancor, eventos e interface C-ABI (`nemesis_api.h`).
- **`nemesis_mod/`** (C++17 + RC + CMake/Ninja) — plugin `.asi` para **ViceHook SDK** (`deps/vicehook`).
- **`docs/`** — [guia para amigos](docs/guia_amigos_nemesis_mod.md), [LICENSE.txt](docs/LICENSE.txt) e [INSTALAR_NO_VODKA.ps1](docs/INSTALAR_NO_VODKA.ps1).

## Permissões e Créditos
- **Autor:** **LucVoid** — *Copyright (C) 2026 LucVoid. All Rights Reserved.*
- **Proibido** republicar/reenviar este mod sem autorização prévia ou alterar créditos e assinaturas do binário.
- **Créditos de terceiros:** `0x000NULL` pelo **ViceHook SDK**.
