PONEGLYPH MOD MANAGER  v1.0.0
A mod manager and mod-making toolkit for PC games. Built-in one-click profiles for
FINAL FANTASY XIII, XIII-2 and LIGHTNING RETURNS (PC, 32-bit Steam versions).
=====================================================================================

WHAT IT IS
Poneglyph has two parts:
  * Poneglyph.exe  - the Manager (64-bit). Installs/removes the engine, manages add-ons, backups, 4 GB flag, reports.
                     It also holds the Developers Lounge (assistant, Brain, Sogeking) described below.
  * Engine\d3d9.dll - the Engine (32-bit). A Direct3D 9 proxy that loads your add-ons (.asi/.dll) in a safe, repeatable order.

REQUIREMENTS
Windows 10 or 11 (64-bit). One of the three games. No Visual C++ redistributable is needed (static runtime).

INSTALL
 1. Extract this folder anywhere you like (not inside the game folder).
 2. Run Poneglyph.exe. On Home, press "1. Find My Game" and pick:
      FINAL FANTASY XIII     ... ffxiiiimg.exe  (white_data\prog\win\bin)
      FINAL FANTASY XIII-2   ... ffxiii2img.exe (alba_data\prog\win\bin)
      LIGHTNING RETURNS      ... LRFF13.exe
 3. Press "2. Install Poneglyph". Any d3d9.dll already there is backed up first.
 4. Add mods: Add-ons > "Install ZIP...", or copy .asi/.dll files into <game folder>\.Poneglyph-Addons.

UNINSTALL
Home > "Uninstall Poneglyph (undo)". Your previous d3d9.dll is restored from the verified backup. Add-ons, settings and saves are kept.

IF ANOTHER d3d9.dll IS ALREADY INSTALLED
Only one Direct3D 9 proxy can exist per game. Poneglyph will not overwrite it silently: it asks, backs it up, and can put it back.

4 GB FLAG
Memory page. Makes the 32-bit game able to address up to 4 GB (never more). Backup + verification first; "Restore Original" included.

NOT ONLY FOR THE THREE BUILT-IN GAMES
The one-click install, backups and Game Options are wired for the three games above. Mod-making is not limited to
them: Sogeking can scan the .exe of any PC game and help you plan, create, compile and package a mod for it
(see SOGEKING below). Whether a mod works in a given game is only known after it is tested in that game.

LOOK AND FEEL
Three themes (Silver Chrome, Dark Purple Chrome, Elbaf Aurora). Settings lets you choose the font (Inter, Exo 2, Rajdhani, Chakra Petch, Nunito), text size, bold text, and whether the welcome note shows. Fonts are Google Fonts under the SIL Open Font License.

GAME OPTIONS (FFXIII and FFXIII-2)
Resolution, window mode, anti-aliasing, shadow quality, Japanese voice and swapping Confirm/Cancel. They use the games' own start-up options and apply when you press "Play the Game".
Plug your controller in BEFORE starting the game (these games look for controllers only at start-up). Home shows which controllers Poneglyph can see.

DEVELOPERS LOUNGE (Lounge page)
A chat with two voices: Poneglyph (the manager) and Sogeking (the helper). Choose the Helper mode in Settings:
  Off .................. no AI service, no internet. Built-in answers and the Brain only.
  Local AI ............. a model that runs on your PC (see LOCAL AI).
  Local AI + Web ....... as above, plus short web look-ups for gaming, modding and coding questions.
  AI service ........... your own API key (stored encrypted with Windows DPAPI, never shown or logged).
Type "help" for the topics. You can also type commands such as: train brain now, train brain indefinitely,
stop training, auto study on / off, learning on / off, review pending, approve <n>, calc <expression>.
The chat box has no length limit; long pastes are shown as a short tag and sent in full.
The Workspace (View button) is for code: it can write, explain and improve code in 36 languages, and shows a
basic safety check before you run anything. Code never changes the running Poneglyph by itself.

LOCAL AI
The model is Qwen2.5-Coder 7B Instruct (Q5_K_M, about 5 GB). When you choose Local AI, Poneglyph asks first, checks
for 8 GB of free disk space, downloads to a temporary file, checks it and then renames it in one step. Old model
files left from earlier versions are removed only after you say Yes. The model runs on 127.0.0.1 only and is
stopped when Poneglyph closes.

THE BRAIN
A small offline assistant inside Poneglyph. It remembers facts you teach it (teach: question => answer), keeps new
facts in a waiting list until you approve them, studies its own documents and trains a small neural network on
your PC. The Evolution badge in the Lounge shows how much it has learned (Awakening, Scholar, Navigator,
Poneglyph Sovereign). Training runs only when no game is running, and automatic study is OFF by default.

SOGEKING: SCAN AND MOD MAKER
Sogeking observes and suggests; he changes nothing in a game by himself. In the Sogeking panel:
  Scan Game .exe ..... reads a game's program file: 32 or 64 bit, graphics API, imports, 4 GB flag, packing,
                       anti-cheat hints, which proxy DLL fits, and a list of suggested mods.
  Create Mod ......... writes a starter project (mod.cpp, an ini, a README) into the Mods folder next to
                       Poneglyph. Also: type  create mod: <goal> for <game.exe>
  Compile Mod ........ builds the .asi with your own Visual Studio (C++ tools), only after you say Yes.
  Package Mod (.zip) . makes a zip plus a SHA-256 file.
The starter is a safe skeleton. Game-specific addresses must still be found and verified for that game, and
games with online play or anti-cheat are not suitable.

UPDATES (EVOLVE)
If you give Poneglyph a GitHub token, "Evolve" can upload the source to your repository so GitHub Actions builds
and tests it, then download the result. Installing an update asks first, refuses while a game is running, keeps
the old files until the new ones are in place, rolls back on any failure and cleans up afterwards.

WHAT IS INCLUDED / NOT INCLUDED IN 1.0
Included : engine proxy, deterministic add-on loading, crash recovery (auto-disables an add-on that crashed while loading),
           safe ZIP install/uninstall, 4 GB flag with backup, process monitor, optional frame-time statistics, reports, 3 themes.
Not included: in-game overlay, per-callback add-on profiling, shader/renderer replacement, ready-made game patches
           (mods are separate add-ons; Sogeking only creates the starting project).

SAFETY NOTES
 * Add-ons are native code and run inside the game. Only install mods from sources you trust.
 * Modifying game files can break online/copy-protection checks. Single-player only; keep the backups.
 * No telemetry. Poneglyph makes no network connection unless you turn on a feature that needs one (Helper with
   web or AI service, model download, GitHub Evolve/update). With Helper Off it asks once before going online.
 * Poneglyph asks Yes or No before: sending code to an AI service, running code, downloading a model or update,
   deleting old model files, compiling a mod and installing an update. AI-written patches are never applied
   automatically.
 * The GitHub token is only ever sent to api.github.com.
 * The Developers Lounge, Sogeking mod maker and updater are new. Treat them as a test version until your own
   checks pass, and report problems through Help > "Create Support Report".

LOGS AND SUPPORT
<game folder>\.Poneglyph\Logs\poneglyph.log, addon_status.ini, and reports from Help > "Create Support Report".

BUILD FROM SOURCE
Source\ holds PoneglyphManager (64-bit app), PoneglyphCore, PoneglyphBrain, PoneglyphEngine (32-bit), PoneglyphTools,
PoneglyphTests and PoneglyphSDK. The GitHub Actions workflow builds and tests everything and publishes the
Windows package.

LICENSE: MIT (see LICENSE). Not affiliated with or endorsed by Square Enix, Valve or Nexus Mods.
