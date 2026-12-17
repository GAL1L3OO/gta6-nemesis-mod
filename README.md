# NEMESIS SYSTEM — Living Leonida (GTA VI)
**by LucVoid**

> **Versão atual:** v0.6 | **Plataforma:** GTA VI Story Mode (Offline / PC via VODKA + ViceHook)  
> **Motor:** Núcleo nativo em Rust (`nemesis_core.dll`) + Plugin C++17 (`nemesis_mod.asi`)  
> **Autor:** LucVoid (`GAL1L3OO`) — *Copyright (C) 2026 LucVoid. All Rights Reserved.* (veja [docs/LICENSE.txt](docs/LICENSE.txt))

Um sistema **Nemesis** completo criado do zero para o **GTA VI**. Em vez de NPCs genéricos que somem depois de um tiroteio, **policiais, membros de gangues, operadores de Operações Ilegais, inimigos de missões, comerciantes e civis de Leonida passam a lembrar de você**, reagem a provocações, evoluem de patente, agem com temperamento e moral próprios em combate e voltam para acertar as contas.

## Principais Recursos (v0.6 — Living Leonida)

### 1. Interação, Provocar/Ameaçar (`T` / `LT+X`) & Amenizar (`Y` / `LT+A`) + Sem Mapa até Hostil
- Ao mirar (ou focar com `LT` no controle) qualquer NPC vivo, aperte **`T`** (ou **`LT + X` — Zombar** no controle) para provocar/ameaçar (`+15%` de raiva, progressão gradual) ou **`Y`** (ou **`LT + A` — Cumprimentar** no controle) para **amenizar / acalmar** (`-25%` até ficar **De Boa** com você — funciona até para fazer um rival hostil baixar a arma se insistir!).
- **Escalada de Raiva (`0% → 100%`):** **De Boa / Calmo → Irritado (30%)** *(vira para te encarar)* **→ Furioso (65%) → HOSTIL (100%)**, com esfriamento natural quando você para de provocar.
- **Regra do Mapa:** NPCs provocados **não aparecem marcados no mapa** enquanto estão *Irritados* ou *Furiosos* (o nível de raiva aparece apenas no Cartão ao Mirar e em avisos discretos). Somente ao atingir **HOSTIL (100%)** o NPC saca arma, ataca, entra no dossiê Nemesis e ganha marcador no mapa.

### 2. Operações Ilegais (Máximo de 3 NPCs Específicos) & Spawn Aleatório Inteligente
- **Operações Ilegais (trio fixo de até 3 NPCs específicos):** em vez de gerar rivais infinitos, o mod mantém no máximo **3 NPCs específicos** de Operações Ilegais. Toda vez que você elimina um deles, **esse mesmo NPC sobe diretamente de nível** (`Nível 1 → 2 → 3 → 4`), ganhando mais HP, arma mais pesada, cicatrizes e escolta.
- **Spawn Aleatório Inteligente:** substitui o spawn fixo em linha reta por busca em até **6 ângulos aleatórios** (flancos, diagonais e retaguarda, `24m–46m` em emboscadas automáticas), validados em calçadas/solo real (`GET_SAFE_COORD_FOR_PED` + `GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD`), evitando água (`IS_ENTITY_IN_WATER`) e alta velocidade (`GET_ENTITY_SPEED`), com tempo variável entre emboscadas.

### 3. Cartão de Identidade ao Mirar (`Name Card on Target`)
- Ao mirar em qualquer NPC vivo carregado no mapa, exibe um cartão discreto com **Nome, Facção, Patente, Temperamento, HP, Rancor** e o **nível de raiva** em tempo real.
- Se o NPC já for um rival registrado, mostra seu dossiê completo e status em combate; se for um NPC novo do mapa, gera identidade consistente para aquele ped.

### 4. Temperamento, Moral em Combate e Sucessão de Liderança
- Cada rival possui temperamento persistente:
  - **Agressivo:** ganha +40 HP extra e nunca recua.
  - **Frio:** calculista, traz escolta mais cedo (a partir da patente 2).
  - **Covarde:** quando a vida cai abaixo de **35%**, entra em pânico e foge (`TASK_FLEE_PED`), registra a fuga no Feed e ganha **+18 de rancor** se escapar vivo.
  - **Leal:** ao ser derrotado, aumenta o rancor (`+6`) dos demais rivais da mesma categoria.
- **Sucessão:** derrubar um líder nível 4 promove automaticamente o próximo rival da mesma facção para preencher o vácuo de poder.

### 5. Feed de Leonida, Configurações Modulares & Multi-Idioma (`F8`)
- **Suporte a 5 Idiomas (troca instantânea em tempo real):** **Português (BR), English (US), Español, Français e Deutsch** — alterne direto em `F8 → Configurações, Presets & Idioma` com salvamento automático.
- **Feed de Leonida (Notícias & Dossiê):** aba dedicada no menu `F8` registrando os últimos eventos, provocações hostis, promoções, fugas, abates e sucessões.
- **Configurações & Presets (`COMPLETO` / `LEVE`):** ative ou desative módulos individualmente (*Cartão ao Mirar, Emboscadas Automáticas, Polícia Nemesis, Operações Ilegais & Missões, Lojas & Civis, Moral em Combate*).
- **Salvamento Assíncrono:** gravação em segundo plano (sem travadinhas durante tiroteios) + limite automático de cache.

### 6. Polícia com Memória (VCPD → SWAT), Gangues, Missões, Lojas & Civis
- **Polícia:** sobe de *Oficial VCPD → Sargento VCPD → Tenente SWAT → Capitão Tático (SWAT Blindado)* e entra automaticamente em perseguições com **2+ estrelas**.
- **5 Gangues Territoriais de Leonida:** *Italian Mafia* (Vice Beach), *Kingfishers* (Downtown VC), *San4San* (Leonida Keys), *Polilla Negra* (Grassrivers) e *M7 Mara* (Port Gellhorn / VCIA).
- **NPCs de Missões / História:** detecção não-destrutiva (`IS_ENTITY_A_MISSION_ENTITY`) que nunca quebra scripts de missão.
- **Lojas, Segurança Privada e Civis da Rua:** atendentes, seguranças e civis aleatórios com promoção ao vivo de NPCs carregados no mapa.

### 7. Persistência, Reset e Assinatura de Autoria
- Estado gerenciado pelo núcleo em **Rust** (`nemesis_core.dll`) e salvo em `nemesis_state.json` + `nemesis_roster.txt`.
- Opção **Resetar Ranking e Memória** no menu `F8` (com confirmação em 2 cliques).
- Metadados Windows `VERSIONINFO` (`0.6.0.0`), créditos `by LucVoid`, trava de integridade FNV-1a e `SHA256SUMS.txt` nos releases.

## Controles In-Game

| Tecla / Controle | Ação |
| :--- | :--- |
| `F8` | Abre / fecha o menu **Nemesis System v0.6** *(sem conflito com `F4` do ViceMenu ou `F9`/`F10` do VODKA)* |
| `T` ou `LT + X` (Controle) | Provoca / ameaça o NPC mirado ou focado (`Zombar`) — raiva gradual (`+15%`) até ficar **HOSTIL** |
| `Y` ou `LT + A` (Controle) | Ameniza / acalma o NPC (`Cumprimentar`) — `-25%` de raiva até ficar **De Boa**, ou baixa o rancor de um rival ativo |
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
