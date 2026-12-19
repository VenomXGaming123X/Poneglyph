#include "poneglyph/dllpolicy.hpp"
#include "poneglyph/util.hpp"
#include <set>
namespace pg {
static const std::set<std::string>& reservedNames(){ static const std::set<std::string> s={"kernel32.dll","kernelbase.dll","ntdll.dll","user32.dll","gdi32.dll","gdi32full.dll","advapi32.dll","shell32.dll","ole32.dll","oleaut32.dll","combase.dll","rpcrt4.dll","sechost.dll","ws2_32.dll","msvcrt.dll","ucrtbase.dll","win32u.dll","shlwapi.dll","imm32.dll","bcrypt.dll","crypt32.dll","comctl32.dll","comdlg32.dll","setupapi.dll","cfgmgr32.dll","ntmarta.dll","wintrust.dll","apphelp.dll"}; return s; }
struct Row { const char* name; ProxyApi api; };
static const Row* rows(size_t& n){ static const Row r[]={{"d3d8.dll",ProxyApi::D3D8},{"d3d9.dll",ProxyApi::D3D9},{"d3d10.dll",ProxyApi::D3D10},{"d3d10_1.dll",ProxyApi::D3D10},{"d3d11.dll",ProxyApi::D3D11},{"d3d12.dll",ProxyApi::D3D12},{"dxgi.dll",ProxyApi::DXGI},{"ddraw.dll",ProxyApi::DDraw},{"dinput.dll",ProxyApi::DInput},{"dinput8.dll",ProxyApi::DInput},
    {"xinput1_1.dll",ProxyApi::XInput},{"xinput1_2.dll",ProxyApi::XInput},{"xinput1_3.dll",ProxyApi::XInput},{"xinput1_4.dll",ProxyApi::XInput},{"xinput9_1_0.dll",ProxyApi::XInput},{"opengl32.dll",ProxyApi::OpenGL},{"dsound.dll",ProxyApi::Audio},{"winmm.dll",ProxyApi::System},{"version.dll",ProxyApi::System},{"winhttp.dll",ProxyApi::System},{"msimg32.dll",ProxyApi::System},{"dbghelp.dll",ProxyApi::System},{"wsock32.dll",ProxyApi::System}}; n=sizeof r/sizeof r[0]; return r; }
bool isReservedSystemDll(const std::string& fileName){ return reservedNames().count(toLower(fileName))>0; }
ProxyNameInfo describeProxyName(const std::string& fileName,int bitness){
    ProxyNameInfo i; std::string n=toLower(fileName); std::string bits=bitness==64?"64-bit":"32-bit";
    if(isReservedSystemDll(n)){ i.known=true; i.reserved=true; i.api=ProxyApi::System; i.note="Reserved Windows system file name. Poneglyph never places a file with this name in a game folder."; return i; }
    size_t cnt=0; const Row* r=rows(cnt);
    for(size_t k=0;k<cnt;k++) if(n==r[k].name){ i.known=true; i.api=r[k].api; i.poneglyphUsesIt=(n=="d3d9.dll");
        if(i.poneglyphUsesIt) i.note="The "+bits+" Direct3D 9 name. Poneglyph's engine uses it and can chain DXVK or another graphics tool from its own folder, so other tools should not replace this file.";
        else if(i.api==ProxyApi::System) i.note="A general-purpose proxy name used by many tools ("+bits+"). Check the game folder before adding another tool with this name.";
        else i.note="A "+bits+" graphics or input proxy name. Only one tool can use it per game folder.";
        return i; }
    i.note="Not a known proxy name."; return i;
}
std::vector<std::string> findProxyDlls(const std::filesystem::path& gameDir){
    std::vector<std::string> out; size_t cnt=0; const Row* r=rows(cnt); std::error_code ec;
    for(size_t k=0;k<cnt;k++) if(std::filesystem::is_regular_file(gameDir/r[k].name,ec)) out.push_back(r[k].name);
    return out;
}
}
