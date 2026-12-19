# Changelog
## 1.0.0
First release: engine proxy (d3d9 with ordinals generated from the system DLL), deterministic add-on loading, crash recovery,
safe ZIP install, LAA flag patcher with backup/restore, process monitor, optional frame statistics, reports, two themes.
## Update 8
Removed every reference to other tools' names from code, comments and documents Also removed documents that are not part of Poneglyph itself (old archive listing, third-party study notes, package-comparison notes, feature comparison). (no behaviour change: another d3d9.dll is still detected, backed up only with consent, and restorable).
Note: Update 7 features (Play button, info box, solid dropdowns, graphics-engine choice) and the newest diagnostics are written but not yet built or run on Windows.
## Update 9
- Fonts: each embedded font is now registered with a logged result; if Windows does not show it, a private copy is saved under %APPDATA%\Poneglyph\Fonts and registered from there. manager.log shows the outcome for every font.
- New optional setting "Explain how the game ended" (on by default): after a game started with Play ends, Poneglyph explains the exit code, session length, what Windows recorded (crash, freeze and graphics-driver reset events) and what the engine log shows. It does not poll or sample while the game runs.
- New optional setting "Hide in tray while playing" (off by default): Poneglyph rests in the system tray while the game runs and shows itself again when the game ends. A hidden Poneglyph runs no timers.
- Lag is not guessed after the fact; the summary points to Frame statistics for real numbers.
## Update 10
- Home: while a game started with Play is running, the next-step box says "Now playing", names the game, shows when it started and which graphics engine it is using. It goes back to normal when the game ends.
- Game Options: new "What is active" block at the top (last game start, graphics engine actually used - DXVK or Windows Direct3D 9, the 20-second DXVK check, automatic fallback, add-on loading). It reads the engine's own log once when you open the page, and once about 6 seconds after Play. Nothing runs or polls while you play.
- Includes everything from Update 9 (font registration fix, optional tray, quiet exit watcher, "how the game ended" summary).
## Update 11
- Game Options: optional display settings, all off by default - window mode (borderless window or borderless fullscreen), monitor choice, refresh rate, triple buffering, VSync and a frame limit. They work by adjusting the settings the game gives to Direct3D, so no game memory is touched and they work with both graphics engines. If the game does not stay up for 20 seconds with the window, monitor, refresh-rate or triple-buffer options on, Poneglyph switches them back to the game default at the next start and says so in the log.
- Game Options: optional Live FPS overlay, anisotropic filtering (DXVK engine), and a "Map size" entry marked coming soon.
- New Sogeking page: a read-only helper that looks over the game folder, engine log, settings and Windows crash records and only suggests; it changes nothing.
- The Performance report now shows the engine's real last start time.
## Update 12
- Anisotropic filtering now works with both graphics engines and only touches textures that have mip levels (3D scenery), so flat UI and pixel-art textures stay untouched. It no longer needs a DXVK settings file.
- New "Texture sharpness" choice (mip bias: sharper, sharpest, softer) with the same rule. If the game does not stay up for 20 seconds with these options on, they are switched back to the game default by themselves.
## Update 13
- Every option in Poneglyph is now a drop-down list (Game Options, Settings and the Home voice choice); there are no more on/off switches or click-to-cycle buttons.
- Game Options is regrouped under four headings: Picture and Display, Quality, Game, Engine and Tools.
- The Live FPS overlay now draws straight onto the game's back buffer (with a fallback for multisampled buffers) and writes a line to the engine log the first time it draws.
- Performance monitoring no longer redraws Poneglyph's window while the game has focus, and "Launch + Monitor" now also rests in the tray when that option is on.
## Update 14
- With the DXVK graphics engine, VSync, frame limit, anisotropic filtering, texture sharpness, triple buffering and the FPS display are now handed to DXVK itself (through its own settings file), instead of Poneglyph hooking every frame. On that path Poneglyph's engine only adds window mode, monitor and refresh rate, and installs no per-frame hook unless Frame statistics or the Windows-engine frame limiter needs one.
- Game Options "What is active" now also shows what the engine really handed to the game (window mode, back buffer size, buffer count, refresh rate, present interval), taken from the engine log.
- The engine log now records the display settings before and after Poneglyph changed them.
## Update 15 (in preparation)
- New standalone module PoneglyphBrain (tokenizer, exact-answer tools, privacy filter, five-domain filter, learning network and governed training with automatic rollback). The game engine never loads it.
- File saves now retry briefly when a file is locked.
- New privacy filter shared by reports and the Brain.
- DXVK settings: Poneglyph now keeps your own lines in dxvk.conf and only edits its own marked block; the Home and Game Options pages warn when the screen runs at 100 Hz or more with no frame limit.
- New safety and platform modules in the core, all with tests: strict JSON reader, language files (with English fallback), proxy DLL naming rules (reserved system names, known proxy names, who may use d3d9.dll), drop-file classification (add-on, preset, shader, archive, program, proxy DLL), ini-first deployment that never overwrites your changes, a staging check that notices when a security program removes or alters a new file, an update cache that remembers ETags, update choice that never offers a pulled release, Steam library discovery for the three games, and a signature-checked patch engine (a patch is applied only when the exact expected bytes are found at exactly one place; all patches succeed or none do; the original is backed up).
- New "Developers Lounge" page: a chat box for asking Poneglyph, Sogeking or both for exact, verified facts (SHA-256, PE header, ini values). The Brain (PoneglyphBrain.dll, next to Poneglyph.exe) is loaded only while this page is open and unloaded when you leave it. A drop-down turns learning from your chats On or Off (Off by default); a "Train Brain Now" button trains at low priority in the background, never while a game is running.
- Two new themes: Wano Night and Egghead Lab.
- New option "Screen refresh while playing": switches the screen to 60 Hz for the game and puts it back when the game closes.
- "Find My Game" now looks for the game through Steam first when no game file is chosen yet.
- The build now also packages PoneglyphBrain.dll.
## Update 16
- PoneglyphBrain is now built into Poneglyph.exe itself, so the Developers Lounge works with nothing extra to copy. It is idle code: no CPU and no memory until you ask it something or press Train. The game engine never links it.
- Frame limit now runs from 30 FPS up to Uncapped (30, 40, 45, 50, 60, 72, 75, 90, 100, 120, 144, 165, 180, 240).
- "Screen refresh while playing" now lists every refresh rate your screen supports at its current resolution, not just 60 Hz.
- The Linux test build links the Brain correctly.- The Lounge now answers greetings and "help" with a plain description of what it can check, instead of staying silent.
## Update 17
- Developers Lounge: Poneglyph and Sogeking now answer side by side in two panes that scroll to the newest message. Enter sends, Clear chat empties both panes, and the status bar shows a moving progress bar while anything is working (training, checking a file, asking GitHub).
- Attachments: attach any file (button or drop it on the page). Sogeking reports what is inside (text and log summaries with names and paths hidden, image sizes, ZIP contents with unsafe paths flagged, program headers, hashes); Poneglyph says whether it could be installed. Nothing is opened, run or installed from the chat.
- Poneglyph answers "how does this work" questions from its own documents; Sogeking answers file checks. Neither guesses.
- New Internet drop-down (Off by default). With it On: Sign in with GitHub (access token stored encrypted by Windows; the Owner account also needs the one-time 12-word phrase, kept only as a salted one-way check value), GitHub commands (whoami, repos, issues, read; creating an issue asks first) and an update check (Settings > Updates). The Internet is never used while a game is running.
- Frame limit: 30 FPS up to Uncapped; Screen refresh while playing lists every rate your screen supports.
- Documents now say five themes. Wano Night and Egghead Lab were added in an earlier update.

