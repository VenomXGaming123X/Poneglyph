# Poneglyph 1.0.0 - verification report (honest status)

## 1. Verified here (Linux sandbox, g++ 17, real files from your archive)
| Area | Result |
|---|---|
| RAR extraction of your project (own RAR5 decoder, CRC-checked) | OK |
| Core unit tests: SHA-256 vectors, INI, safe paths, PE parser, LAA patch/restore/tamper, ZIP (stored+deflate, 6 traversal variants, CRC, bomb), add-on policy (arch/dup/dep/conflict/cycle/proxy/disabled/game), crash recovery, install/uninstall engine with foreign-proxy backup+restore, package install/uninstall, frame stats, log rotation, report | **156 checks, 0 failures** |
| Real binaries: ffxiiiimg.exe (LAA off), ffxiii2img.exe and LRFF13.exe (LAA on), x86 PE32; a third-party d3d9.dll recognised and classified as a foreign proxy | OK |
| PE checksum implementation vs independent reference | identical |
| `pg_tool gendef` against a reference third-party d3d9.dll: produces ordinal-exact .def | OK |

## 1b. Verified on GitHub's real Windows machine (windows-latest, MSVC) - CI run that produced Poneglyph_v1_0_0_windows.zip
| Area | Result |
|---|---|
| Engine (x86), tools, tests, Manager (x64) compile and link with MSVC | OK (after 3 small fixes found by CI) |
| Build-time check of the engine's export names + ordinals against the genuine Windows d3d9.dll | OK |
| core_tests on Windows | passed |
| pg_proxytest on Windows: proxy loads by full path, ordinal + named exports resolve, Direct3DCreate9 reaches the genuine DLL, exactly 2 d3d9 modules (no recursion), valid add-on loaded and initialised, invalid add-on refused, crash-recovery disables an add-on that never finished loading | passed (the package is only produced after this step succeeds) |
| Static inspection of the packaged binaries: Manager = x64 PE, engine = x86 DLL importing only kernel32 (static CRT), 17/17 ordinals identical to the genuine DLL, no third-party strings | OK |

## 2. NOT verified (cannot be done in this sandbox - no Windows, no MSVC, no network)
* (Compilation is now verified - see 1b.)
* Engine behaviour inside a REAL GAME (the game's own Direct3D calls, frame-statistics hook / Present vtable indices, Steam editions).
* Manager GUI appearance and behaviour on a real desktop (it compiled, but nobody has looked at it yet): layout, DPI scaling, dialogs, process monitor.
* Anything on Windows 10 vs 11, Steam editions, AV reaction, SmartScreen.
These are covered by `pg_proxytest` (Stage B/C) and the CI workflow; they must pass on a Windows machine before release.

## 3. Known limits of v1.0 (by design - nothing faked)
Per-callback add-on profiling, in-game overlay, renderer/shader fixes, game-specific memory patches: not implemented.
Frame time = interval between Present calls (CPU-side), not GPU time. Optimisation claims are never made automatically.

## 4. Manual matrix to run (Windows) - mark each
For each of FFXIII, FFXIII-2, LR: clean install; install over another proxy then Remove (original d3d9.dll byte-identical?); add-on loads; broken add-on is skipped;
add-on that crashes during load is auto-disabled next start; 4 GB flag on/off/restore; game starts and reaches the menu; ZIP with `..\` entries is refused.

## 5. Update after the Update 6 / 7 work (assistant sandbox, Linux)
* Core unit tests now: **202 checks, 0 failures** (adds launch options, folder migration, graphics-engine status field, exit-code translator, memory levels, hang tracker, folder checks).
* NOT yet built or run on Windows: Update 7 (solid dropdowns, Play button, hover info box, DXVK chain) and the diagnostics wiring in the Manager. Treat them as unverified until CI is green and the owner has run them.
