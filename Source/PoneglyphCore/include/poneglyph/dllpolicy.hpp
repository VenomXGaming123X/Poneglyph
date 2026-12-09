// Poneglyph - proxy DLL naming rules: which names a game folder may use, which are reserved, and who is likely to own them.
#pragma once
#include <filesystem>
#include <string>
#include <vector>
namespace pg {
enum class ProxyApi { Unknown, D3D8, D3D9, D3D10, D3D11, D3D12, DXGI, DDraw, DInput, XInput, OpenGL, Audio, System };
struct ProxyNameInfo { bool known=false; bool reserved=false; ProxyApi api=ProxyApi::Unknown; bool poneglyphUsesIt=false; std::string note; };
ProxyNameInfo describeProxyName(const std::string& fileName,int bitness);   // bitness 32 or 64 (changes the wording of the note)
bool isReservedSystemDll(const std::string& fileName);                      // never installed into a game folder
std::vector<std::string> findProxyDlls(const std::filesystem::path& gameDir); // known proxy names that exist in the folder
}
