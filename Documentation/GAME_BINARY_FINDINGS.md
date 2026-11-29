# Verified facts about the three game programs (extracted from the owner's files)

All values below were computed by the assistant from the owner's `Poneglyph_Project.rar` using the project's own tools (`pg_tool pe`, SHA-256). The executables are copyrighted and are not included.

## FINAL FANTASY XIII
* file: `ffxiiiimg.exe`, 36687360 bytes, SHA-256 `0e48f3f374a28958493be97a77a76764e33854f92714fe7cfbb01e12d606eb75`
* architecture: x86 (32-bit); 4 GB flag in the supplied file: OFF
* imported DLLs: d3dx9_43.dll, dinput8.dll, winmm.dll, ws2_32.dll, kernel32.dll, user32.dll, advapi32.dll, ole32.dll, oleaut32.dll, bink2w32.dll, version.dll, imm32.dll, d3d9.dll, gdi32.dll, shell32.dll
* launch-option strings found in the program: -DecideButtonReverse, -DecideButtonReverse=Enable, -FullScreenMode=Disable, -FullScreenMode=Force, -Height=, -MSAA=, -PadOnlyMode, -Shadow=, -VoiceJPMode, -Width=

## FINAL FANTASY XIII-2
* file: `ffxiii2img.exe`, 34123776 bytes, SHA-256 `bea6d43f8c3d4d8184077f89c6d3f6d4ed780f3b073c8f72c0257f10316196e6`
* architecture: x86 (32-bit); 4 GB flag in the supplied file: ON (Large Address Aware)
* imported DLLs: d3dx9_43.dll, dinput8.dll, winmm.dll, kernel32.dll, user32.dll, ole32.dll, oleaut32.dll, bink2w32.dll, version.dll, imm32.dll, d3d9.dll, gdi32.dll, shell32.dll
* launch-option strings found in the program: -CloudMode, -DecideButtonReverse, -DecideButtonReverse=Enable, -FullScreenMode=Disable, -FullScreenMode=Force, -Height=, -Lan=, -MSAA=, -PadOnlyMode, -Shadow=, -VoiceJPMode, -Width=

## LIGHTNING RETURNS
* file: `LRFF13.exe`, 33983488 bytes, SHA-256 `e4b86525fb84e34f76df4a3ed41d135e6de5deb41f9286c2eb0a936a5017e1f5`
* architecture: x86 (32-bit); 4 GB flag in the supplied file: ON (Large Address Aware)
* imported DLLs: dinput8.dll, winmm.dll, ws2_32.dll, kernel32.dll, user32.dll, advapi32.dll, shell32.dll, ole32.dll, oleaut32.dll, msvcp100.dll, msvcr100.dll, xinput1_3.dll, imm32.dll, imagehlp.dll, version.dll, bink2w32.dll, steam_api.dll, d3dx9_43.dll, d3d9.dll, gdi32.dll
* launch-option strings found in the program: none found

## Notes
* "Launch-option strings found" means the text exists inside the program; it does not by itself prove each option works. Behaviour of each option in-game is NOT verified.
* The FFXIII launcher (`FFXiiiLauncher.exe`) was also scanned: it builds `-Width=`, `-Height=`, `-FullScreenMode=Force`, `-MSAA=`, `-Shadow=`, `-VoiceJPMode`, `-DecideButtonReverse` for the game.

## Conclusions that follow from the import tables (verified) and corrections to earlier statements
* **All three** programs import `d3dx9_43.dll`, `d3d9.dll`, `dinput8.dll`, `winmm.dll`, `version.dll`, `bink2w32.dll`. So a DirectX 9 runtime check (`d3dx9_43.dll`) is justified, and `dinput8.dll`, `winmm.dll` and `version.dll` are all candidate proxy-DLL names (the owner's sheet #10 assumed this).
* **Controller API:** only `LRFF13.exe` imports `xinput1_3.dll`. `ffxiiiimg.exe` and `ffxiii2img.exe` list **no XInput DLL**; they import `dinput8.dll`.
* **Visual C++ runtimes:** only `LRFF13.exe` imports `msvcp100.dll` and `msvcr100.dll` (Visual C++ 2010, x86). **No program imports a Visual C++ 2005 or 2008 runtime DLL.** The owner's sheet #9 names "2005/2008/2010 x86"; the 2005/2008 part is **NOT supported by the import tables** (a runtime could still be loaded dynamically, which was not examined) -> flagged UNVERIFIED.
* `LRFF13.exe` also imports `steam_api.dll`; the two XIII programs do not list it.
* `-Lan=` exists only in `ffxiii2img.exe`; its accepted values are **UNKNOWN** (not found in the file).
* The 4 GB flag: OFF in the supplied `ffxiiiimg.exe`, ON in the supplied `ffxiii2img.exe` and `LRFF13.exe`.
