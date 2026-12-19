// Tests for the platform modules: JSON, language files, DLL rules, drop classification, ini deployment, staging check,
// ETag cache, update choice, Steam discovery and the signature-checked patch engine.
#include "poneglyph/dllpolicy.hpp"
#include "poneglyph/dropclass.hpp"
#include "poneglyph/etagcache.hpp"
#include "poneglyph/ini.hpp"
#include "poneglyph/inideploy.hpp"
#include "poneglyph/json.hpp"
#include "poneglyph/ownerbind.hpp"
#include "poneglyph/patchengine.hpp"
#include "poneglyph/sha256.hpp"
#include "poneglyph/stageverify.hpp"
#include "poneglyph/steam.hpp"
#include "poneglyph/translator.hpp"
#include "poneglyph/updatecheck.hpp"
#include "poneglyph/util.hpp"
#include <cstdio>
#include <ctime>
#include <fstream>
#include <iterator>
namespace fs=std::filesystem;
static int g_ok=0,g_bad=0;
#define CHECK(c) do{ if(c) g_ok++; else { g_bad++; std::printf("FAIL line %d: %s\n",__LINE__,#c); } }while(0)
static std::string slurp(const fs::path& p){ std::ifstream f(p,std::ios::binary); return std::string((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); }
static void put(const fs::path& p,const std::string& t){ std::error_code ec; fs::create_directories(p.parent_path(),ec); std::ofstream o(p,std::ios::binary); o<<t; }
int main(){
    fs::path T=fs::temp_directory_path()/("pg_plat_"+std::to_string((long long)std::time(nullptr))); std::error_code ec; fs::remove_all(T,ec); fs::create_directories(T,ec);
    // ---- JSON
    { pg::Json j; std::string err; CHECK(pg::parseJson("{\"a\":[1,2.5,true,null,\"x\\n\\u00e9\\ud83d\\ude00\"],\"b\":{\"c\":\"d\"}}",j,&err)); CHECK(j.type==pg::Json::Obj); CHECK(j.get("a")->a.size()==5); CHECK(j.get("a")->a[1].n==2.5); CHECK(j.get("a")->a[4].s=="x\n\xC3\xA9\xF0\x9F\x98\x80"); CHECK(j.get("b")->str("c")=="d"); CHECK(j.get("zzz")==nullptr);
      CHECK(!pg::parseJson("{\"a\":1,}",j,&err)); CHECK(!pg::parseJson("{\"a\":1} extra",j,&err)); CHECK(!pg::parseJson("[1,2",j,&err)); CHECK(!pg::parseJson("\"\\ud800\"",j,&err)); CHECK(!pg::parseJson("",j,&err));
      std::string deep(100,'['); CHECK(!pg::parseJson(deep,j,&err)); CHECK(pg::jsonQuote("a\"b\\c\n")=="\"a\\\"b\\\\c\\n\""); pg::Json r; CHECK(pg::parseJson(pg::jsonQuote("t\"x\\y\n\t\x01"),r)&&r.s=="t\"x\\y\n\t\x01"); }
    // ---- language files
    { pg::Translator t; CHECK(t.loadText("{\"menu\":{\"home\":\"Inicio\",\"play\":\"Jugar\"},\"title\":\"Poneglyph\",\"n\":5}")); CHECK(t.size()==3); CHECK(t.tr("menu.home","Home")=="Inicio"); CHECK(t.tr("menu.missing","Fallback")=="Fallback"); CHECK(!t.loadText("[1,2]")); CHECK(t.tr("menu.home","Home")=="Inicio");
      put(T/"de.json","\xEF\xBB\xBF{\"menu\":{\"home\":\"Start\"}}"); pg::Translator d; CHECK(d.loadFile(T/"de.json")); CHECK(d.tr("menu.home","Home")=="Start"); CHECK(!d.loadFile(T/"nope.json")); }
    // ---- DLL rules
    { auto a=pg::describeProxyName("D3D9.dll",32); CHECK(a.known&&a.poneglyphUsesIt&&!a.reserved&&a.api==pg::ProxyApi::D3D9); CHECK(pg::describeProxyName("dxgi.dll",64).known); CHECK(!pg::describeProxyName("dxgi.dll",64).poneglyphUsesIt);
      CHECK(pg::describeProxyName("kernel32.dll",32).reserved); CHECK(pg::isReservedSystemDll("NTDLL.DLL")); CHECK(!pg::describeProxyName("mymod.asi",32).known);
      put(T/"g"/"d3d9.dll","x"); put(T/"g"/"dxgi.dll","x"); put(T/"g"/"readme.txt","x"); auto f=pg::findProxyDlls(T/"g"); CHECK(f.size()==2); }
    // ---- drop classification
    { put(T/"d"/"mod.asi","x"); put(T/"d"/"a.fx","x"); put(T/"d"/"a.fxh","x"); put(T/"d"/"p.zip","x"); put(T/"d"/"p.7z","x"); put(T/"d"/"setup.exe","x"); put(T/"d"/"d3d9.dll","x"); put(T/"d"/"kernel32.dll","x"); put(T/"d"/"junk.dll","not a dll"); put(T/"d"/"preset.ini","[GENERAL]\nTechniques=A,B\n"); put(T/"d"/"cfg.ini","[Mod]\nSpeed=2\n"); put(T/"d"/"notes.bin","x");
      CHECK(pg::classifyDrop(T/"d"/"mod.asi").kind==pg::DropKind::Addon); CHECK(pg::classifyDrop(T/"d"/"mod.asi").target=="Addons"); CHECK(pg::classifyDrop(T/"d"/"a.fx").target=="Shaders"); CHECK(pg::classifyDrop(T/"d"/"a.fxh").kind==pg::DropKind::ShaderHeader);
      CHECK(pg::classifyDrop(T/"d"/"p.zip").kind==pg::DropKind::Archive); CHECK(!pg::classifyDrop(T/"d"/"p.7z").installable); CHECK(!pg::classifyDrop(T/"d"/"setup.exe").installable); CHECK(pg::classifyDrop(T/"d"/"d3d9.dll").kind==pg::DropKind::ProxyDll); CHECK(!pg::classifyDrop(T/"d"/"d3d9.dll").installable);
      CHECK(pg::classifyDrop(T/"d"/"kernel32.dll").kind==pg::DropKind::ProxyDll); CHECK(!pg::classifyDrop(T/"d"/"junk.dll").installable); CHECK(pg::classifyDrop(T/"d"/"preset.ini").kind==pg::DropKind::ReShadePreset); CHECK(pg::classifyDrop(T/"d"/"cfg.ini").kind==pg::DropKind::Config); CHECK(pg::classifyDrop(T/"d"/"notes.bin").kind==pg::DropKind::Unknown); CHECK(!pg::classifyDrop(T/"d"/"missing.asi").installable); }
    // ---- ini-first deployment never overwrites
    { fs::path ini=T/"i"/"mod.ini"; CHECK(pg::deployDefaultIni(ini,"[Mod]\nSpeed=1\n")); CHECK(slurp(ini)=="[Mod]\nSpeed=1\n"); put(ini,"[Mod]\nSpeed=9\n"); CHECK(!pg::deployDefaultIni(ini,"[Mod]\nSpeed=1\n")); CHECK(slurp(ini)=="[Mod]\nSpeed=9\n");
      CHECK(pg::mergeMissingIniKeys(ini,"[Mod]\nSpeed=1\nLook=wide\n[Extra]\nOn=1\n")==2); pg::IniFile f; CHECK(f.load(ini)); CHECK(f.get("Mod","Speed","")=="9"); CHECK(f.get("Mod","Look","")=="wide"); CHECK(f.get("Extra","On","")=="1"); CHECK(pg::mergeMissingIniKeys(ini,"[Mod]\nSpeed=1\n")==0); }
    // ---- staging check
    { std::string data="staged bytes"; std::string msg; CHECK(pg::stageFile(T/"s"/"a.bin",data,&msg)==pg::StageResult::Ok); std::string hex=pg::Sha256::ofBuffer(data.data(),data.size());
      CHECK(pg::verifyStaged(T/"s"/"a.bin",data.size(),hex)==pg::StageResult::Ok); CHECK(pg::verifyStaged(T/"s"/"missing.bin",1,hex)==pg::StageResult::Missing); CHECK(pg::verifyStaged(T/"s"/"a.bin",data.size()+1,hex)==pg::StageResult::SizeMismatch);
      put(T/"s"/"a.bin","staged bytez"); CHECK(pg::verifyStaged(T/"s"/"a.bin",data.size(),hex)==pg::StageResult::HashMismatch); CHECK(std::string(pg::stageMessage(pg::StageResult::Missing)).find("security program")!=std::string::npos);
      put(T/"blk","x"); CHECK(pg::stageFile(T/"blk"/"c.bin","x",&msg)==pg::StageResult::WriteFailed); }
    // ---- ETag cache
    { pg::EtagCache c(T/"cache"); CHECK(c.load()); CHECK(c.conditionalHeader("https://x/y").empty()); std::string body;
      CHECK(c.resolve("https://x/y",200,"\"abc\"","{\"v\":1}",body)&&body=="{\"v\":1}"); CHECK(c.conditionalHeader("https://x/y")=="If-None-Match: \"abc\"");
      std::string b2; CHECK(c.resolve("https://x/y",304,"","",b2)&&b2=="{\"v\":1}"); CHECK(!c.resolve("https://x/y",500,"","",b2)); CHECK(!c.resolve("https://x/other",304,"","",b2));
      pg::EtagCache c2(T/"cache"); CHECK(c2.load()); CHECK(c2.etagFor("https://x/y")=="\"abc\""); std::string b3; CHECK(c2.bodyFor("https://x/y",b3)&&b3=="{\"v\":1}");
      CHECK(c.resolve("https://x/y",200,"\"def\"","{\"v\":2}",body)); pg::EtagCache c3(T/"cache"); c3.load(); CHECK(c3.etagFor("https://x/y")=="\"def\""); }
    // ---- versions and updates
    { CHECK(pg::compareVersions("1.10.0","1.9.9")>0); CHECK(pg::compareVersions("1.2","1.2.0")==0); CHECK(pg::compareVersions("1.2.0-beta","1.2.0")<0); CHECK(pg::compareVersions("2.0","1.99.99")>0); CHECK(pg::compareVersions("1.0.0","1.0.1")<0);
      std::string m="{\"releases\":[{\"version\":\"1.2.0\",\"url\":\"https://h/1.2.0.zip\",\"sha256\":\""+std::string(64,'a')+"\"},{\"version\":\"1.3.0\",\"url\":\"https://h/1.3.0.zip\",\"sha256\":\""+std::string(64,'b')+"\"},{\"version\":\"1.4.0\",\"url\":\"http://h/1.4.0.zip\",\"sha256\":\""+std::string(64,'c')+"\"},{\"version\":\"1.5.0\",\"url\":\"https://h/1.5.0.zip\",\"sha256\":\"short\"}],\"pulled\":[\"1.3.0\"]}";
      std::vector<pg::Release> rs; std::string err; CHECK(pg::parseReleaseManifest(m,rs,&err)); CHECK(rs.size()==4); CHECK(rs[1].pulled); const pg::Release* u=pg::chooseUpdate(rs,"1.1.0"); CHECK(u&&u->version=="1.2.0"); CHECK(pg::chooseUpdate(rs,"1.2.0")==nullptr);
      CHECK(!pg::parseReleaseManifest("{\"x\":1}",rs,&err)); CHECK(!pg::parseReleaseManifest("not json",rs,&err)); }
    // ---- Steam discovery
    { auto esc=[](const std::string& q){ std::string o; for(char c:q){ if(c=='\\') o+="\\\\"; else o+=c; } return o; };   // Steam writes backslashes doubled
      std::string vdf="\"libraryfolders\"\n{\n\t\"0\"\n\t{\n\t\t\"path\"\t\t\""+esc((T/"steamA").string())+"\"\n\t}\n\t\"1\"\n\t{\n\t\t\"path\"\t\t\""+esc((T/"steamB").string())+"\"\n\t}\n}\n"; auto libs=pg::parseSteamLibraries(vdf); CHECK(libs.size()==2); CHECK(libs[1]==T/"steamB");
      put(T/"steamB"/"steamapps"/"appmanifest_292140.acf","\"AppState\"\n{\n\t\"appid\"\t\t\"292140\"\n\t\"installdir\"\t\t\"FINAL FANTASY XIII-2\"\n}\n"); fs::create_directories(T/"steamB"/"steamapps"/"common"/"FINAL FANTASY XIII-2",ec);
      CHECK(pg::findSteamGame(libs,"292140")==T/"steamB"/"steamapps"/"common"/"FINAL FANTASY XIII-2"); CHECK(pg::findSteamGame(libs,"292120").empty());
      put(T/"steamA"/"steamapps"/"appmanifest_345350.acf","\"AppState\"\n{\n\t\"installdir\"\t\t\"..\\\\evil\"\n}\n"); CHECK(pg::findSteamGame(libs,"345350").empty());
      CHECK(pg::steamAppIdFor("ffxiii")=="292120"); CHECK(pg::steamAppIdFor("ffxiii2")=="292140"); CHECK(pg::steamAppIdFor("lr13")=="345350"); CHECK(pg::steamAppIdFor("other").empty()); }
    // ---- patch engine
    { std::string img("\x10\x20\x30\x40\x50\x60\x70\x80\x90",9); pg::PatchSpec s; s.name="demo"; s.pattern={0x30,0x40,-1,0x60}; s.replacement={0x31,-1,0xAA,0x61};
      std::string a=img; auto o=pg::applyPatch(a,s); CHECK(o.status==pg::PatchStatus::Applied); CHECK(o.offset==2); CHECK((unsigned char)a[2]==0x31&&(unsigned char)a[3]==0x40&&(unsigned char)a[4]==0xAA&&(unsigned char)a[5]==0x61);
      std::string again=a; CHECK(pg::applyPatch(again,s).status==pg::PatchStatus::AlreadyPatched); CHECK(again==a);
      std::string other("\x01\x02\x03\x04\x05",5); CHECK(pg::applyPatch(other,s).status==pg::PatchStatus::NotFound); CHECK(other==std::string("\x01\x02\x03\x04\x05",5));
      std::string dup=img+img; CHECK(pg::applyPatch(dup,s).status==pg::PatchStatus::Ambiguous); CHECK(dup==img+img);
      pg::PatchSpec bad; bad.pattern={1,2}; bad.replacement={1}; CHECK(pg::applyPatch(a,bad).status==pg::PatchStatus::BadSpec); pg::PatchSpec bad2; bad2.pattern={300}; bad2.replacement={1}; CHECK(pg::applyPatch(a,bad2).status==pg::PatchStatus::BadSpec);
      put(T/"game.exe",img); std::string msg; CHECK(pg::patchFile(T/"game.exe",{s},T/"game.exe.bak",&msg)); CHECK(slurp(T/"game.exe")==a); CHECK(slurp(T/"game.exe.bak")==img); CHECK(pg::patchFile(T/"game.exe",{s},T/"game.exe.bak",&msg)); CHECK(slurp(T/"game.exe.bak")==img);
      pg::PatchSpec miss; miss.name="miss"; miss.pattern={0xEE,0xEE}; miss.replacement={0,0}; put(T/"g2.exe",img); CHECK(!pg::patchFile(T/"g2.exe",{s,miss},T/"g2.bak",&msg)); CHECK(slurp(T/"g2.exe")==img); CHECK(!fs::exists(T/"g2.bak")); CHECK(msg.find("miss")!=std::string::npos);
      CHECK(pg::restoreFile(T/"game.exe",T/"game.exe.bak",&msg)); CHECK(slurp(T/"game.exe")==img); CHECK(!pg::restoreFile(T/"game.exe",T/"none.bak",&msg)); CHECK(!pg::patchFile(T/"missing.exe",{s},T/"m.bak",&msg)); }
    // ---- owner binding (12-word phrase check value)
    { std::vector<std::string> ph={"apple","river","stone","cloud","tiger","lemon","green","piano","water","flame","ocean","happy"}; std::string why; CHECK(pg::phraseWordsValid(ph,&why));
      std::string rec=pg::makeOwnerBinding(ph,"0123456789abcdef",2000); CHECK(rec.compare(0,8,"PGBIND1:")==0); CHECK(rec.find("apple")==std::string::npos); CHECK(pg::checkOwnerBinding(rec,ph));
      auto up=ph; up[0]=" APPLE "; up[3]="Cloud"; CHECK(pg::checkOwnerBinding(rec,up)); auto wrong=ph; wrong[11]="sadly"; CHECK(!pg::checkOwnerBinding(rec,wrong)); auto swapped=ph; std::swap(swapped[0],swapped[1]); CHECK(!pg::checkOwnerBinding(rec,swapped));
      auto few=ph; few.pop_back(); CHECK(!pg::phraseWordsValid(few,&why)); CHECK(why.find("12")!=std::string::npos); auto bad=ph; bad[2]="st0ne"; CHECK(!pg::phraseWordsValid(bad,&why)); auto shortw=ph; shortw[4]="to"; CHECK(!pg::phraseWordsValid(shortw,&why));
      CHECK(pg::makeOwnerBinding(few,"0123456789abcdef",2000).empty()); CHECK(pg::makeOwnerBinding(ph,"short",2000).empty());
      std::string tampered=rec; tampered[tampered.size()-3]=(tampered[tampered.size()-3]=='a')?'b':'a'; CHECK(!pg::checkOwnerBinding(tampered,ph)); CHECK(!pg::checkOwnerBinding("garbage",ph)); CHECK(!pg::checkOwnerBinding(rec.substr(0,20),ph));
      std::string other=pg::makeOwnerBinding(ph,"fedcba9876543210",2000); CHECK(other!=rec); CHECK(pg::checkOwnerBinding(other,ph)); }
    fs::remove_all(T,ec); std::printf("%d checks passed, %d failed\n",g_ok,g_bad); return g_bad==0?0:1;
}
