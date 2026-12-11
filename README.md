# Long Rest Powers

SKSE plugin for Skyrim SE/AE: greater powers recharge after a long rest (8+ hours of
uninterrupted sleep, by default) instead of 24 game hours after each use.

Status: **v1.0**. The core loop works in game (tested on AE 1.6.1170).
## Requirements

Build machine:

- Windows 10/11, Visual Studio 2022 with the "Desktop development with C++" workload
- CMake 3.21+ (bundled with VS 2022 is fine)
- Git
- A standalone, up-to-date vcpkg clone, with `VCPKG_ROOT` pointing at it. **Not** the copy
  bundled with Visual Studio: its scripts are too old for the ports this project pins.

In game:

- Skyrim Special Edition 1.5.97 or Anniversary Edition 1.6.x
- SKSE64 matching your game version
- Address Library for SKSE Plugins (the "All in one" file covers SE and AE)
- Optional: SKSE Menu Framework (version 3 recommended; 2 also works), for the in-game
  settings page. Without it the plugin runs normally and is configured through the INI.

## First-time setup

CommonLibSSE-NG is not included. Add it as a git submodule:

```powershell
cd LongRestPowers
git init
git submodule add -b ng https://github.com/alandtse/CommonLibSSE-NG.git lib/commonlibsse-ng
```

This project was written against CommonLib commit `98f770bff0b3ea4e3be5be4a12b2cf385c270554`
(8 Dec 2026). If a newer commit fails to build, pin that one:

```powershell
cd lib/commonlibsse-ng
git checkout 98f770bff0b3ea4e3be5be4a12b2cf385c270554
cd ../..
```

`vcpkg.json` copies CommonLib's dependency list and `builtin-baseline`. If you update the
submodule and vcpkg complains, copy those two fields again from
`lib/commonlibsse-ng/test_consumer_live/vcpkg.json`.

## Build

From a "Developer PowerShell for VS 2022". That shell sets `VCPKG_ROOT` to Visual Studio's
bundled vcpkg, so point it back at your clone first:

```powershell
$env:VCPKG_ROOT = "C:\dev\vcpkg"
cmake --preset vs2022
cmake --build --preset release
```

The first configure takes a while, because vcpkg builds the dependencies.
Output: `build/Release/LongRestPowers.dll` (plus `.pdb`).

To copy the build straight into a mod folder after each build, configure with:

```powershell
cmake --preset vs2022 -DDEPLOY_DIR="C:/path/to/MO2/mods/Long Rest Powers"
```

## Install (manual)

Copy into your Skyrim `Data` folder (or a mod manager folder):

```text
Data/SKSE/Plugins/LongRestPowers.dll
Data/SKSE/Plugins/LongRestPowers.ini   (from dist/SKSE/Plugins)
```

## Source layout

| File | Purpose |
| --- | --- |
| `src/main.cpp` | Plugin entry point, SKSE init, messaging, co-save callbacks |
| `src/Settings.*` | Thread-safe settings; reads and writes `LongRestPowers.ini` |
| `src/UI.*` | Optional SKSE Menu Framework page |
| `src/PowerState.*` | Spent-power set and long-rest rules |
| `src/Events.*` | Sleep event sinks (plus a log-only spell cast sink) |
| `src/Hooks.*` | Cast-gate and spend-tracking vtable hooks |
| `src/Serialization.*` | Co-save (`'LRPW'`) save, load and revert |
| `src/GameEvents.h` | Our definition of `RE::TESSleepStartEvent` (missing from CommonLib) |
| `include/PCH.h` | Precompiled header |
| `extern/SKSEMenuFramework/` | Menu framework API header, its license and source note |
| `dist/SKSE/Plugins/LongRestPowers.ini` | Default settings |
