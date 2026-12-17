# Nemesis System Mod v0.6 — Living Leonida (by LucVoid)

## Português (PT-BR)

### Novidades da v0.6
- **Interação com NPCs (Teclado & Controle) — Provocar/Ameaçar (`T` / `LT+X`) e Amenizar (`Y` / `LT+A`):**
  - Mire ou foque (`LT` — Pessoas Locais) em qualquer NPC e pressione **`T`** ou **`LT + X` (Zombar)** no controle para provocar/ameaçar. A raiva sobe gradualmente (**+15%** por provocação, **+6%** a cada 2,5s mirando, **+22%** por empurrão/dano) passando pelos estágios **Irritado** (30%), **Furioso** (65%) até **HOSTIL** (100%).
  - NPCs provocados **não aparecem marcados no mapa** até atingirem a fase **HOSTIL**, quando entram em combate e são promovidos a rivais ativos com marcador.
  - Pressione **`Y`** ou **`LT + A` (Cumprimentar)** no controle para **Amenizar**: reduz a raiva em **-25%** por aperto até o NPC ficar **De Boa** (limpando tarefas agressivas). Também funciona em um rival **HOSTIL** ativo (**-18** de rancor por aperto; ao chegar em **≤ 20**, encerra o combate, remove o marcador do mapa e registra `[ACALMADO]` no Leonida Feed).
  - Resfriamento natural automático de **-5%** a cada **8s** sem provocar.
  - Teclas escolhidas sem conflito com o **VODKA v0.7.6** (`G` permanece livre para Arremesso rápido / Detonar).
- **Operações Ilegais — Limite de 3 NPCs Específicos com Evolução Direta:**
  - As Operações Ilegais agora mantêm um limite fixo de **no máximo 3 NPCs específicos** ativos.
  - Toda vez que você elimina um desses NPCs específicos, ele **sobe de nível diretamente**, acumulando poder e histórico de confrontos.
- **Sistema de Spawn Aleatório Inteligente:**
  - Cálculo de posição aprimorado com 6 ângulos aleatórios, validação de solo/calçada segura (`GET_SAFE_COORD_FOR_PED` e `GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD`), checagem de água e velocidade do jogador, além de variação aleatória no cooldown de emboscadas.
- **Interface & Multi-idioma:**
  - Name Card ao mirar atualizado com estado `| De Boa` e dica `T:Provocar Y:Acalmar` nos 5 idiomas (**PT-BR, EN-US, ES, FR, DE**).

### Controles
- **`F8`** — Abrir/fechar menu do Nemesis System
- **`T`** ou **`LT + X` (Controle)** — Provocar / ameaçar NPC (`Zombar`)
- **`Y`** ou **`LT + A` (Controle)** — Amenizar / acalmar NPC ou rival ativo (`Cumprimentar`)

### Instalação (VODKA v0.7.6+)
1. Extraia `nemesis_mod.asi` e `nemesis_core.dll` para `vodka-win64\mods\`.
2. Verifique a integridade opcionalmente com `SHA256SUMS.txt`.
3. Inicie o jogo pelo VODKA e pressione `F8` para abrir o menu.

---

## English (EN-US)

### What's New in v0.6
- **NPC Interaction (Keyboard & Controller) — Provoke/Threaten (`T` / `LT+X`) & Defuse (`Y` / `LT+A`):**
  - Aim or focus (`LT`) on any NPC and press **`T`** or **`LT + X` (Taunt)** on controller to provoke/threaten. Anger escalates gradually (**+15%** per press, **+6%** every 2.5s while aiming, **+22%** on shove/damage) across **Annoyed** (30%), **Furious** (65%), and **HOSTILE** (100%).
  - Provoked NPCs stay **hidden from the map** until they reach **HOSTILE**, when they attack and become tracked rivals.
  - Press **`Y`** or **`LT + A` (Greet)** on controller to **Defuse**: lowers anger by **-25%** per press until the NPC becomes **Chill** (clearing aggressive tasks). Also works on an active **HOSTILE** rival (**-18** grudge per press; at **≤ 20**, ends combat, clears the map marker, and logs `[CALMED]` to the Leonida Feed).
  - Automatic natural cooldown of **-5%** every **8s** without provocation.
  - Keybinds chosen to avoid conflicts with **VODKA v0.7.6** (`G` stays free for Quick Throw / Detonate).
- **Illegal Operations — 3 Specific NPCs Cap with Direct Leveling:**
  - Illegal Operations now cap at **3 specific NPCs** maximum.
  - Every time you take down one of these specific NPCs, they **level up directly**.
- **Smarter Random Spawn System:**
  - Improved spawn placement using 6 randomized angles, safe sidewalk/ground validation (`GET_SAFE_COORD_FOR_PED`, `GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD`), water/player-speed checks, and randomized ambush cooldown jitter.
- **UI & Multi-Language:**
  - Target Name Card updated with `| Chill` status and `T:Provoke Y:Calm` hint across all 5 languages (**PT-BR, EN-US, ES, FR, DE**).

### Controls
- **`F8`** — Toggle Nemesis System menu
- **`T`** or **`LT + X` (Controller)** — Provoke / threaten aimed NPC (`Taunt`)
- **`Y`** or **`LT + A` (Controller)** — Defuse / calm aimed NPC or active rival (`Greet`)

---

*Author: **LucVoid** (`GAL1L3OO`) — All Rights Reserved.*
