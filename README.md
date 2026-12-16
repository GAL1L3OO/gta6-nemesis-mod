# GTA VI Nemesis System Mod (v0.4) — by LucVoid

> **Autor:** LucVoid (`GAL1L3OO`) — *Copyright (C) 2026 LucVoid. All Rights Reserved.*  
> Veja [docs/LICENSE.txt](docs/LICENSE.txt) para os termos de uso e autoria.

Mod de **Sistema Nemesis** para o **GTA VI Story Mode offline** no PC (via **VODKA + ViceHook**), combinando um motor de memória persistente em **Rust** (`nemesis_core.dll`) com um plugin nativo em **C++17** (`nemesis_mod.asi`).

## Arquitetura do Projeto

- **`nemesis_core/`** (Rust) — motor de memória, rancor, eventos, persistência JSON e interface C-ABI (`nemesis_api.h`).
- **`nemesis_bridge/`** & **`nemesis_host/`** (Rust) — ponte de integração e harness de testes.
- **`nemesis_mod/`** (C++17 + CMake/Ninja + `VERSIONINFO`) — plugin `.asi` para ViceHook com:
  - Polícia com memória e evolução (**VCPD → SWAT Blindado** + escoltas)
  - 5 Gangues separadas por território de Leonida (**Italian Mafia, Kingfishers, San4San, Polilla Negra, M7 Mara**)
  - Todas as facções das **Operações Ilegais** (**Kingfishers, Kolt e Associados, M7, San4San, PTT Youngin$, Irmãos Guardia e Outros Criminosos**)
  - Detecção não-destrutiva de **NPCs de Missões / História** (`IS_ENTITY_A_MISSION_ENTITY`)
  - **Lojas/Segurança Privada**, **Civis da Rua**, captura de **NPCs já carregados no mapa** e contagem crescente de abates por facção
  - Menu `F8`, trava de integridade de autoria (`LucVoid`) e opção de resetar ranking/memória
- **`docs/`** — guia de apresentação para testes, `LICENSE.txt` e instalador PowerShell para VODKA.

## Requisitos de Build (Windows x64)
1. **Rust** (`cargo`) + **Visual Studio 2022 Build Tools** (C++ x64, CMake, Ninja).
2. Clonar o **ViceHook SDK** (`https://github.com/0x000NULL/vicehook`) em `deps/vicehook`.
3. Compilar `nemesis_core` em Rust (`cargo build --release -p nemesis_core`) e `nemesis_mod` com CMake/Ninja (`cmake -S nemesis_mod -B nemesis_mod/build && cmake --build nemesis_mod/build`).
