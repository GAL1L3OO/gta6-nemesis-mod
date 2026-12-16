# NEMESIS SYSTEM — Living Leonida v0.5 (GTA VI) — by LucVoid

> **Autor:** LucVoid — *Copyright (C) 2026 LucVoid. All Rights Reserved.* (Proibida redistribuição/reupload público sem autorização; veja `LICENSE.txt` e `SHA256SUMS.txt`.)

Mod de **Sistema Nemesis** criado do zero para o **GTA VI Story Mode offline** no PC (via **VODKA + ViceHook**), combinando motor nativo em **Rust** (`nemesis_core.dll`) e plugin **C++17** (`nemesis_mod.asi`).

## Novidades da v0.5 (Living Leonida)

- **Cartão de Identidade ao Mirar (`Name Card on Target`):** ao mirar em qualquer NPC vivo no mapa, exibe um cartão limpo com **Nome, Facção, Patente, Temperamento, HP e Rancor** (se já for um rival conhecido, mostra o dossiê completo dele).
- **Temperamento e Moral em Combate:** cada rival tem perfil próprio — **Agressivo** (+HP extra, nunca recua), **Frio** (calculista, traz escolta mais cedo), **Covarde** (foge em pânico quando o HP cai abaixo de 35% e guarda rancor para voltar depois) ou **Leal** (se morrer, enfurece os aliados da mesma facção).
- **Sucessão de Liderança + Feed de Leonida:** derrubar um líder nível 4 promove automaticamente o próximo rival da facção, e tudo (promoções, fugas, abates e sucessões) fica registrado na aba **Feed de Leonida (Notícias & Dossiê)** do menu `F8`.
- **Configurações Modulares + Presets (`COMPLETO` / `LEVE`) + Salvamento Assíncrono:** ative/desative módulos individualmente direto no menu `F8`, com salvamento em segundo plano (zero travadinha no meio do tiroteio).

## Recursos Principais
- **Polícia com Memória (VCPD → SWAT Blindado + escoltas)** com entrada automática em **2+ estrelas**.
- **5 Gangues Territoriais de Leonida:** Vice Beach (*Italian Mafia*), Downtown VC (*Kingfishers*), Leonida Keys (*San4San*), Grassrivers (*Polilla Negra*) e Port Gellhorn (*M7 Mara*).
- **Operações Ilegais (todas as 7 facções):** *Kingfishers, Kolt e Associados, M7, San4San, PTT Youngin$, Irmãos Guardia e Outros Criminosos*.
- **NPCs de Missões / História** (`IS_ENTITY_A_MISSION_ENTITY`, não-destrutivo), **Lojas/Segurança Privada**, **Civis de Rua**, promoção ao vivo de **NPCs já carregados no mapa**, **contagem crescente de abates** e **Resetar Ranking e Memória**.

## Controles In-Game

| Tecla | Função |
| :--- | :--- |
| **`F8`** | Abre / fecha o menu **Nemesis System v0.5** *(não conflita com `F4` do ViceMenu nem `F9`/`F10` do VODKA)* |
| **`Setas ↑ / ↓`** | Navega nas opções |
| **`Enter`** | Seleciona / alterna |
| **`Backspace`** | Volta / fecha |
| **`Insert`** | Hot reload sem reiniciar o jogo (ViceHook) |

## Instalação (Pacote Completo com ViceHook)
1. Extraia **`NemesisMod_v0.5_LucVoid.zip`**.
2. Execute **`INSTALAR_NO_VODKA.ps1`** (clique direito → *Executar com o PowerShell*) ou copie os 4 arquivos da pasta **`mods`** (`ViceHook.dll`, `ViceMenu.asi`, `nemesis_core.dll` e `nemesis_mod.asi`) para `vodka-win64\mods`.
3. No **VODKA → Mods**, clique em **Atualizar**, ative **`ViceHook.dll`**, **`ViceMenu.asi`** e **`nemesis_mod.asi`**, e clique em **Jogar**.
4. No Story Mode, a notificação **`Nemesis v0.5 by LucVoid (Living Leonida) pronto! Aperte F8`** confirma que está tudo ativo.
