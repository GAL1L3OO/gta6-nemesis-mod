# Nemesis System Mod para GTA VI (v0.4) — by LucVoid

> **Autor:** LucVoid — *Copyright (C) 2026 LucVoid. All Rights Reserved.* (Proibida redistribuição/reupload público sem autorização; veja `LICENSE.txt` e `SHA256SUMS.txt`.)

Mod de **Sistema Nemesis** (inspirado em *Shadow of Mordor*) para o **GTA VI Story Mode offline** no PC via **VODKA + ViceHook**. Agora **Polícia, Gangues Territoriais, Operações Ilegais, NPCs de Missões, Lojas/Segurança e Civis da rua** têm memória persistente, contagem crescente de abates e funcionam inclusive com **NPCs já carregados no mapa**.

## O que o mod faz no jogo

### 1. Operações Ilegais (todas as facções do jogo)
- Reconhece e captura NPCs de todas as facções das **Operações Ilegais**: **Kingfishers, Kolt e Associados, M7, San4San, PTT Youngin$, Irmãos Guardia e Outros Criminosos** (laboratórios, desmanches, contrabando de armas, narcotráfico e cartéis).
- Patentes: *Vigia de Operação → Operador Ilegal → Chefe de Operação → Barão do Crime* (com até 2 escoltas).

### 2. NPCs de Missões / História
- Usa `IS_ENTITY_A_MISSION_ENTITY` + modelos de história para registrar NPCs enfrentados durante missões **sem quebrar os scripts das missões**.
- Se um inimigo de missão te derrubar ou escapar vivo, ele entra no seu ranking (*Alvo de Missão → Sobrevivente de Missão → Rival de História → Arquivilão*) e pode voltar para se vingar depois em *free roam*.

### 3. Polícia com Memória (VCPD → SWAT) & Gangues por Território
- **Polícia:** sobe de *Oficial VCPD → Sargento VCPD → Tenente SWAT → Capitão Tático* (SWAT Blindado, Fuzil Duke 556, 470 HP + 2 escoltas) e entra automaticamente em perseguições com **2+ estrelas**.
- **Gangues separadas por região de Leonida:** Vice Beach (*Italian Mafia*), Downtown VC (*Kingfishers*), Leonida Keys (*San4San*), Grassrivers (*Polilla Negra*) e Port Gellhorn (*M7 Mara*).

### 4. Lojas, Civis de Rua & NPCs já carregados no mapa
- Atendentes de lojas (Ammu-Nation, postos, joalherias, Burger Shot, bancos), seguranças privados e civis aleatórios também ganham memória e patentes.
- Cada abate de NPC já carregado no mapa aumenta a **contagem daquela facção** (`+1`) e o **rancor** (`+8`); a cada **3 abates do mesmo grupo**, o rival daquela facção sobe automaticamente de patente.
- No menu `F8`, você também pode ativar o Nemesis **ao vivo** em um NPC que já está perto de você no mapa, ou usar **Resetar Ranking e Memória** (2 cliques no `Enter`).

## Controles In-Game

| Tecla | Função |
| :--- | :--- |
| **`F8`** | Abre / fecha o menu do **Nemesis System v0.4** *(não conflita com `F4` do ViceMenu nem `F9`/`F10` do FPS do VODKA)* |
| **`Setas ↑ / ↓`** | Navega nas opções |
| **`Enter`** | Executa a opção selecionada |
| **`Backspace`** | Volta / fecha o menu |
| **`Insert`** | Recarrega os plugins sem reiniciar o jogo (ViceHook hot reload) |

## Como Instalar (Pacote Completo com ViceHook)
1. Extraia **`NemesisMod_v0.4_Amigos.zip`**.
2. **Modo fácil:** clique com o botão direito em **`INSTALAR_NO_VODKA.ps1`** → *Executar com o PowerShell* e cole o caminho da sua pasta `mods` do VODKA.
3. **Modo manual:** copie os 4 arquivos da pasta **`mods`** (`ViceHook.dll`, `ViceMenu.asi`, `nemesis_core.dll` e `nemesis_mod.asi`) para `vodka-win64\mods`.
4. No **VODKA → Mods**, clique em **Atualizar**, ative **`ViceHook.dll`**, **`ViceMenu.asi`** e **`nemesis_mod.asi`**, e clique em **Jogar**.
5. No Story Mode, a notificação **`Nemesis v0.4 (Op. Ilegais + Missoes + Mapa) pronto! Aperte F8`** confirma que está tudo ativo.
