# PONEGLYPH MOD MANAGER `v1.1.0-beta.2`

[![Release](https://shields.io)](https://github.com)
[![Platform](https://shields.io)](https://github.com)
[![License](https://shields.io)](LICENSE)

A Windows 10/11 (64-bit) mod manager and mod-making toolkit with one-click support for the PC Steam versions of **FINAL FANTASY XIII**, **FINAL FANTASY XIII-2**, and **LIGHTNING RETURNS: FINAL FANTASY XIII**, plus general `.exe` scanning and starter mod generation for other PC games.

### Content Channels
* <a href="https://youtube.com" target="_blank"><img src="assets/youtube.png" alt="YouTube" width="36" align="absmiddle" /> **https://youtube.com**</a>
* <a href="https://tiktok.com" target="_blank"><img src="assets/tiktok.png" alt="TikTok" width="36" align="absmiddle" /> **https://tiktok.com**</a>

### Support & Donations
<p align="left">
  <a href="https://ko-fi.com" target="_blank">
    <img src="assets/kofi.png" alt="Support on Ko-fi" width="60" align="absmiddle" />
    &nbsp; <b>ko-fi.com/venomxgaming123</b>
  </a>
</p>

---

## Main Features

* **Two-Part Native Design:** Combines a 64-bit manager (`Poneglyph.exe`) with a 32-bit Direct3D 9 proxy (`Engine\d3d9.dll`) using a static runtime that requires no Visual C++ redistributable.
* **Safe Add-On & Backup Management:** Installs `.zip` packages or `.asi`/`.dll` plugins in deterministic order, backs up and verifies any pre-existing `d3d9.dll` for clean undo restoration, and auto-disables crashing plugins on startup.
* **4 GB Memory Patching & Game Options:** Patches 32-bit executables for 4 GB address space with pre-patch backups, and configures display, graphics, Japanese audio, Confirm/Cancel buttons, and startup controller checks for FFXIII and FFXIII-2.
* **Developers Lounge & Local AI:** Pairs Poneglyph and Sogeking across four helper modes (Off, local `Qwen2.5-Coder 7B Instruct Q5_K_M` on `127.0.0.1`, local AI with web lookup, or DPAPI-encrypted API keys) alongside a 36-language code workspace.
* **Offline Brain & Self-Updater:** Learns approved user facts, studies local documents, trains an offline neural network while no game is running, and builds/installs verified GitHub Actions updates with automatic rollback.
* **Sogeking Scanner & Mod Toolkit:** Scans any PC game `.exe` (architecture, graphics API, imports, 4 GB flag, anti-cheat hints, and proxy fit) and generates, compiles via Visual Studio C++ tools, and packages starter `.asi` mod projects with SHA-256 checksums.
* **Themes & Zero Telemetry:** Offers three UI themes, five Google Fonts, support report generation, and strict opt-in confirmation prompts before any network call, download, compilation, or file overwrite.

---

## Quick Start

1. Extract the release outside your game folder and run `Poneglyph.exe`.
2. Select your game executable under **Home > 1. Find My Game**, then click **2. Install Poneglyph**.
3. Install mods via **Add-ons > Install ZIP...** or place `.asi`/`.dll` files in `<game folder>\.Poneglyph-Addons`.
4. Inspect logs in `<game folder>\.Poneglyph\Logs\poneglyph.log` or generate diagnostics via **Help > Create Support Report**.

---

## Repository Structure & License

* **Source Modules:** `PoneglyphManager` (64-bit), `PoneglyphCore`, `PoneglyphBrain`, `PoneglyphEngine` (32-bit), `PoneglyphTools`, `PoneglyphTests`, and `PoneglyphSDK`, built and tested automatically via GitHub Actions.
* **License:** MIT License. Not affiliated with or endorsed by Square Enix, Valve, or Nexus Mods.
