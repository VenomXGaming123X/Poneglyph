#include "poneglyph/dropclass.hpp"
#include "poneglyph/dllpolicy.hpp"
#include "poneglyph/pe.hpp"
#include "poneglyph/util.hpp"
#include <fstream>
#include <iterator>
namespace pg {
DropInfo classifyDrop(const std::filesystem::path& file){
    DropInfo d; std::error_code ec; if(!std::filesystem::is_regular_file(file,ec)){ d.reason="not a file"; return d; }
    std::string ext=toLower(file.extension().string()), name=toLower(file.filename().string());
    if(ext==".asi"){ d.kind=DropKind::Addon; d.installable=true; d.target="Addons"; d.reason="ASI add-on"; return d; }
    if(ext==".dll"){ if(isReservedSystemDll(name)){ d.kind=DropKind::ProxyDll; d.reason="reserved Windows file name"; return d; }
        if(describeProxyName(name,32).known){ d.kind=DropKind::ProxyDll; d.reason="this name replaces a graphics, input or system file; Poneglyph does not install it as an add-on"; return d; }
        PeInfo pe=inspectPe(file); if(!pe.valid){ d.reason="not a valid Windows DLL"; return d; } d.kind=DropKind::Addon; d.installable=true; d.target="Addons"; d.reason=std::string("DLL add-on (")+pe.archName()+")"; return d; }
    if(ext==".fx"){ d.kind=DropKind::Shader; d.installable=true; d.target="Shaders"; d.reason="shader"; return d; }
    if(ext==".fxh"){ d.kind=DropKind::ShaderHeader; d.installable=true; d.target="Shaders"; d.reason="shader header"; return d; }
    if(ext==".zip"){ d.kind=DropKind::Archive; d.installable=true; d.target="Addons"; d.reason="ZIP archive (checked before anything is extracted)"; return d; }
    if(ext==".7z"||ext==".rar"){ d.kind=DropKind::UnsupportedArchive; d.reason="only ZIP archives are supported"; return d; }
    if(ext==".exe"){ d.kind=DropKind::Program; d.reason="programs are never installed"; return d; }
    if(ext==".ini"){ std::ifstream f(file,std::ios::binary); std::string t((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); std::string low=toLower(t.substr(0,std::min<size_t>(t.size(),200000)));
        if(low.find("techniques=")!=std::string::npos){ d.kind=DropKind::ReShadePreset; d.installable=true; d.target="Presets"; d.reason="ReShade preset"; } else { d.kind=DropKind::Config; d.installable=true; d.target="Addons"; d.reason="settings file for an add-on"; } return d; }
    d.reason="unknown file type"; return d;
}
}
