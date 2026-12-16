# Relatório de Factibilidade — Nemesis Core (v0.1)

## Fonte
Dados extraídos de investigação estática sobre `GTA6.Xbox.v1.0.2.1.CYBERLEEK-GameDrive.Org\GTA6.Xbox.v1.0.2.1-CYBERLEEK\game_scarlett_master.exe`.

---

## 1. Resumo do Executável PE (`re\pe_resumo.txt`)

| Campo | Valor |
|-------|-------|
| Arquivo | `game_scarlett_master.exe` |
| Tamanho | 120.181.760 bytes (~114,61 MB) |
| Machine | 0x8664 (x64) |
| Seções | 10 |
| Characteristics | 0x0022 |

### Seções PE

| Seção | VA | VSize | RawSize | Flags |
|-------|-----|-------|---------|-------|
| `.text` | 0x00001000 | 0x05F3F966 | 0x05F3FA00 | 0x60000020 |
| `.rdata` | 0x05F41000 | 0x008A0C0C | 0x008A0E00 | 0x40000040 |
| `.data` | 0x067E2000 | 0x043EC398 | 0x00622E00 | 0xC0000040 |
| `.pdata` | 0x0ABCF000 | 0x0036CBAC | 0x0036CC00 | 0x40000040 |
| `.retplne` | 0x0AF3C000 | 0x000000E4 | 0x00000200 | 0x00000000 |
| `.tls` | 0x0AF3D000 | 0x00001481 | 0x00001600 | 0xC0000040 |
| `.voltbl` | 0x0AF3F000 | 0x00000724 | 0x00000800 | 0x00000000 |
| `.xbld` | 0x0AF40000 | 0x000006B9 | 0x00000800 | 0xC0000040 |
| `.reloc` | 0x0AF41000 | 0x012A350 | 0x0012A400 | 0x42000040 |
| `.xbld` (duplicado) | 0x0B06C000 | 0x000000DC | 0x00000200 | 0xC2000040 |

### Referência PDB (RSDS)
`X:/americas/src/sub_story/game/vs_project/Gaming.Xbox.Scarlett.x64/Build/master/game_scarlett_master.pdb`

---

## 2. Resumo de Extensões de Arquivo (`re\resumo_extensoes.txt`)

| Extensão | Count | TamanhoMB |
|----------|-------|-----------|
| `.dxil` | 95 | 6,3 |
| `.views` | 64 | 0,02 |
| `.ttpf` | 57 | 59334,81 |
| `.dll` | 41 | 526,46 |
| `.rpf` | 22 | 153834,47 |
| `.log` | 13 | 0,72 |
| `.ini` | 7 | 0 |
| `.png` | 5 | 2,86 |
| `.exe` | 5 | 187,04 |
| `.interface` | 5 | 0 |
| `.txt` | 5 | 0,03 |
| `.json` | 4 | 0,03 |
| `.xml` | 2 | 0,02 |
| `.md` | 2 | 0,12 |
| `.bin` | 2 | 0,79 |
| `.Config` | 1 | 0 |
| `.ps1` | 1 | 0,01 |
| `.alignmentchunk` | 1 | 0 |
| `.xvd` | 1 | 331,95 |
| `.lnk` | 1 | 0 |
| (sem ext) | 1 | 0,03 |
| `.pri` | 1 | 0 |
| `.dmp` | 1 | 8,31 |
| `.cmd` | 1 | 0,01 |

**Observações:**
- `.rpf` domina o espaço em disco (~153,8 GB), típico de arquivos de pacote de recursos do motor RAGE.
- `.ttpf` (texturas/fonts) consome ~59,3 TB, indicando grande volume de assets de mídia.
- `.json` está presente (4 arquivos, ~30 KB total), viável para persistência de estado do sistema Nemesis.

---

## 3. Termos de Interesse (`re\termos_interesse.txt`)

| Termo | Ocorrências |
|-------|-------------|
| `scrThread` | 0 |
| `scrProgram` | 0 |
| `NativeHandler` | 0 |
| `RegisterNative` | 0 |
| `CPed` | 0 |
| `CPlayer` | 0 |
| `Relationship` | 0 |
| `PedGroup` | 0 |
| `rage::` | 0 |
| `RAGE` | 21 |
| `Damage` | 7 |
| `Death` | 0 |
| `Reputation` | 3 |
| `Nemesis` | 0 |
| `.pdb` | 1 |
| `.ysc` | 0 |

### Amostras relevantes

**[RAGE]** (21 ocorrências)
- `Rage.fwLocalisedStringScript`
- `userAgent`
- `common:/data/garages`
- `fiDeviceDirectStorage`
- `DStorage`
- `DStorageGetFactory`
- Erros de `LocalStorageService` (WriteAsync, ReadAsync, DeleteAsync)

**[Damage]** (7 ocorrências)
- `MeterDamageChunkContainer`
- `ExplosionVehicleDamageBuffer`
- `ExplosionPedDamageBuffer`
- `MeterDamageChunkFill`
- `MeterDamageChunkStroke`
- `DAMAGED_SERIOUS`
- `DAMAGED_CRITICAL`

**[Reputation]** (3 ocorrências)
- Símbolos C++ relacionados a `ReputationService` no namespace `social::services::xbox`.

**[.pdb]** (1 ocorrência)
- Confirma o caminho PDB já listado acima.

---

## 4. Conclusões de Factibilidade

### Fatos confirmados
1. O binário alvo é um PE x64 com 10 seções, incluindo `.text` (código), `.rdata` (dados somente-leitura) e `.data` (dados mutáveis).
2. Existe referência PDB para símbolos de depuração (`game_scarlett_master.pdb`), o que auxilia engenharia reversa futura.
3. O formato `.json` já é usado no pacote de instalação (4 arquivos), suportando persistência JSON para `nemesis_state.json`.
4. Não há strings de `Nemesis`, `CPed`, `CPlayer`, `Relationship` ou `scrThread` no binário analisado — o sistema Nemesis ainda não está implementado no jogo.
5. `ReputationService` existe no namespace `social::services::xbox`, indicando infraestrutura de reputação parcial.
6. `Damage` aparece com buffers de dano de veículo/ped e níveis `DAMAGED_SERIOUS` / `DAMAGED_CRITICAL`, úteis para cicatrizes e status de NPC rival.

### Hipóteses
- A ausência de strings `Nemesis` sugere que o recurso precisa ser desenvolvido do zero (módulo `nemesis_core`).
- A infraestrutura de reputação da Xbox (`ReputationService`) pode ser reutilizada ou espelhada pelo motor de regras do Nemesis.
- Danos graves (`DAMAGED_CRITICAL`) podem gerar cicatrizes permanentes nos NPCs rivais.

### Recomendação
Implementar `nemesis_core` como biblioteca Rust (`rlib` + `cdylib`) com FFI C, persistência atômica em JSON e motor de regras determinístico com seed. Isso permite integração futura com o binário do jogo via DLL/injeção ou chamada externa.

---

*Relatório gerado a partir de arquivos em `re\` do workspace do projeto Nemesis.*