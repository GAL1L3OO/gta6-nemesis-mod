# Leonida Nemesis v1.1.1 — Universal Compatibility & Illegal Operations Hotfix

**by LucVoid**

This hotfix resolves the loading failures reported on other PCs and improves Illegal Operation Nemesis Boss detection.

## What's Fixed in v1.1.1
- **Zero VC++ Redistributable Dependency (Static CRT `/MT`)**: `nemesis_mod.asi` and `nemesis_core.dll` are now compiled with the static MSVC runtime, eliminating `MSVCP140.dll` / `VCRUNTIME140_1.dll` Windows loader errors (`126`/`127`) on PCs without the latest Visual C++ 2022 Redistributable.
- **Broad ViceHook Compatibility (`0.6.0` – `0.11.0+`)**: Version-gated ViceHook exports (`unloadHandlerRegister`, `mapMarkerAddForEntity`, `mapMarkerRemove`, `blockGameKey`, `giveWeapon`) are now resolved dynamically via `GetProcAddress` with safe fallbacks, so the mod loads cleanly even on older ViceHook builds.
- **Illegal Operations & World Ped Scanner Fix (`worldGetAll`)**:
  - Replaced unreliable GTA VI `GET_PED_NEARBY_PEDS` / `GET_CLOSEST_PED` calls (which returned 0 peds even with 38 active NPCs nearby) with dynamic `ViceHook.dll` `worldGetAll(0=Peds)` pool enumeration (with safe fallback on older ViceHook builds).
  - Removed the mission-tick blocker and `IS_ENTITY_A_MISSION_ENTITY` restriction that prevented Illegal Operation enemies from being promoted to Nemesis Bosses.
  - Added a persistent 3D floating Boss Plate (name, rank, bounty, live HP bar, and distance) above active Nemesis Bosses.

## Installation
1. Extract the ZIP archive.
2. Copy `nemesis_mod.asi`, `nemesis_core.dll`, and `nemesis_config.ini` into your `vodka-win64\mods\` folder (or right-click `INSTALAR_NO_VODKA.ps1` -> **Run with PowerShell**).
3. Launch GTA VI via **VODKA** with **ViceHook** and press **F8** in-game to open the Nemesis Dossier.
