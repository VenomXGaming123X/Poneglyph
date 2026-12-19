#include "pg_attach.h"
#include "poneglyph/dropclass.hpp"
#include "poneglyph/pe.hpp"
#include "poneglyph/sanitize.hpp"
#include "poneglyph/sha256.hpp"
#include "poneglyph/util.hpp"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>
#include <vector>
namespace pgbrain {
namespace fs=std::filesystem;
static std::string readPrefix(const fs::path& p,size_t maxBytes){ std::ifstream f(p,std::ios::binary); std::string b(maxBytes,'\0'); f.read(&b[0],(std::streamsize)maxBytes); b.resize((size_t)f.gcount()); return b; }
static unsigned be32(const std::string& b,size_t o){ return ((unsigned)(unsigned char)b[o]<<24)|((unsigned)(unsigned char)b[o+1]<<16)|((unsigned)(unsigned char)b[o+2]<<8)|(unsigned)(unsigned char)b[o+3]; }
static unsigned be16(const std::string& b,size_t o){ return ((unsigned)(unsigned char)b[o]<<8)|(unsigned)(unsigned char)b[o+1]; }
static unsigned le32(const std::string& b,size_t o){ return (unsigned)(unsigned char)b[o]|((unsigned)(unsigned char)b[o+1]<<8)|((unsigned)(unsigned char)b[o+2]<<16)|((unsigned)(unsigned char)b[o+3]<<24); }
static unsigned le16(const std::string& b,size_t o){ return (unsigned)(unsigned char)b[o]|((unsigned)(unsigned char)b[o+1]<<8); }
static bool imageSize(const std::string& b,std::string& kind,unsigned& w,unsigned& h){
    if(b.size()>=24&&b.compare(0,8,"\x89PNG\r\n\x1a\n")==0){ kind="PNG"; w=be32(b,16); h=be32(b,20); return true; }
    if(b.size()>=10&&b.compare(0,4,"GIF8")==0){ kind="GIF"; w=le16(b,6); h=le16(b,8); return true; }
    if(b.size()>=26&&b.compare(0,2,"BM")==0){ kind="BMP"; w=le32(b,18); int hh=(int)le32(b,22); h=(unsigned)(hh<0?-hh:hh); return true; }
    if(b.size()>=30&&b.compare(0,4,"RIFF")==0&&b.compare(8,4,"WEBP")==0){ kind="WebP"; if(b.compare(12,4,"VP8X")==0){ w=1+(le32(b,24)&0xFFFFFF); h=1+(le32(b,27)&0xFFFFFF); return true; } w=h=0; return true; }
    if(b.size()>=4&&(unsigned char)b[0]==0xFF&&(unsigned char)b[1]==0xD8){ kind="JPEG"; size_t i=2; while(i+9<b.size()){ if((unsigned char)b[i]!=0xFF){ i++; continue; } unsigned char m=(unsigned char)b[i+1]; if(m==0xFF){ i++; continue; }
            if(m>=0xC0&&m<=0xCF&&m!=0xC4&&m!=0xC8&&m!=0xCC){ h=be16(b,i+5); w=be16(b,i+7); return true; } if(m==0xD8||m==0x01||(m>=0xD0&&m<=0xD7)){ i+=2; continue; } unsigned len=be16(b,i+2); if(len<2) break; i+=2+len; } w=h=0; return true; }
    return false;
}
static std::string listZip(const fs::path& p){
    std::ifstream f(p,std::ios::binary); if(!f) return "  Could not open the archive.\n"; f.seekg(0,std::ios::end); long long sz=(long long)f.tellg(); long long tailLen=std::min<long long>(sz,65557); f.seekg(sz-tailLen); std::string tail((size_t)tailLen,'\0'); f.read(&tail[0],(std::streamsize)tailLen);
    size_t e=std::string::npos; for(long long i=(long long)tail.size()-22;i>=0;i--) if(tail.compare((size_t)i,4,"PK\x05\x06")==0){ e=(size_t)i; break; }
    if(e==std::string::npos) return "  This does not look like a complete ZIP archive (no end record found).\n";
    unsigned total=le16(tail,e+10), cdSize=le32(tail,e+12), cdOff=le32(tail,e+16); if(total==0xFFFF||cdSize==0xFFFFFFFFu||cdOff==0xFFFFFFFFu) return "  ZIP64 archive: its list is not read here.\n";
    if(cdSize>16u*1024u*1024u||(long long)cdOff+cdSize>sz) return "  The archive index is damaged or too large to read.\n";
    f.seekg((long long)cdOff); std::string cd(cdSize,'\0'); f.read(&cd[0],(std::streamsize)cdSize); std::ostringstream o; size_t pos=0; unsigned n=0,unsafe=0,enc=0; unsigned long long unz=0;
    while(pos+46<=cd.size()&&cd.compare(pos,4,"PK\x01\x02")==0){ unsigned flags=le16(cd,pos+8), usz=le32(cd,pos+24), nl=le16(cd,pos+28), xl=le16(cd,pos+30), cl=le16(cd,pos+32); if(pos+46+nl>cd.size()) break; std::string name=cd.substr(pos+46,nl);
        bool bad=name.find("..")!=std::string::npos||(!name.empty()&&(name[0]=='/'||name[0]=='\\'))||name.find(':')!=std::string::npos; if(bad) unsafe++; if(flags&1) enc++; unz+=usz; if(n<15) o<<"    "<<(bad?"[UNSAFE PATH] ":"")<<name<<"\n"; n++; pos+=46+nl+xl+cl; }
    std::ostringstream h; h<<"  ZIP archive with "<<n<<" entries, "<<pg::formatBytes(unz)<<" when unpacked.\n"; if(unsafe) h<<"  WARNING: "<<unsafe<<" entries use paths that could write outside the install folder. Poneglyph would refuse this archive.\n"; if(enc) h<<"  "<<enc<<" entries are password-protected.\n";
    h<<"  First entries:\n"<<o.str(); if(n>15) h<<"    ... and "<<(n-15)<<" more\n"; return h.str();
}
static bool looksText(const std::string& b){ if(b.empty()) return true; size_t bad=0; for(unsigned char c:b){ if(c==0) return false; if(c<9||(c>13&&c<32)) bad++; } return bad*50<b.size(); }
static std::string textSummary(const std::string& raw,bool log){
    std::string t=pg::sanitizeText(raw); std::vector<std::string> lines; std::string cur; for(char c:t){ if(c=='\n'){ lines.push_back(cur); cur.clear(); } else if(c!='\r') cur.push_back(c); } if(!cur.empty()) lines.push_back(cur);
    std::ostringstream o; o<<"  "<<lines.size()<<" lines (read up to the first 256 KB; names, paths, IP addresses and tokens are hidden below).\n";
    std::string low=pg::toLower(t); auto count=[&](const char* k){ size_t n=0,pos=0; std::string key=k; while((pos=low.find(key,pos))!=std::string::npos){ n++; pos+=key.size(); } return n; };
    size_t er=count("error"),wa=count("warn"),fa=count("fail"),ex=count("exception"),cr=count("crash"),fatal=count("fatal"); if(er+wa+fa+ex+cr+fatal) o<<"  Mentions: error "<<er<<", warning "<<wa<<", fail "<<fa<<", exception "<<ex<<", crash "<<cr<<", fatal "<<fatal<<".\n";
    if(log){ int shown=0; o<<"  Lines that look like problems:\n"; for(const auto& l:lines){ std::string ll=pg::toLower(l); if(ll.find("error")!=std::string::npos||ll.find("fatal")!=std::string::npos||ll.find("exception")!=std::string::npos||ll.find("crash")!=std::string::npos||ll.find("fail")!=std::string::npos){ o<<"    "<<l.substr(0,160)<<"\n"; if(++shown>=6) break; } } if(!shown) o<<"    none found\n"; }
    size_t pv=std::min<size_t>(8,lines.size()); o<<"  First lines:\n"; for(size_t i=0;i<pv;i++) o<<"    "<<lines[i].substr(0,160)<<"\n"; if(lines.size()>16){ o<<"  Last lines:\n"; for(size_t i=lines.size()-6;i<lines.size();i++) o<<"    "<<lines[i].substr(0,160)<<"\n"; }
    return o.str();
}
std::string inspectAttachment(const fs::path& p){
    std::error_code ec; if(!fs::is_regular_file(p,ec)) return "That is not a file I can read.\n"; uint64_t size=(uint64_t)fs::file_size(p,ec); std::string name=p.filename().string(), ext=pg::toLower(p.extension().string()), lname=pg::toLower(name);
    std::ostringstream o; o<<name<<"  ("<<pg::formatBytes(size)<<")\n"; if(size<=256ull*1024*1024){ std::string hex; if(pg::Sha256::ofFile(p,hex)) o<<"  SHA-256: "<<hex<<"\n"; } else o<<"  Too large to hash here.\n";
    std::string head=readPrefix(p,262144); std::string kind; unsigned w=0,h=0;
    if(ext==".zip"){ o<<listZip(p); return o.str(); }
    if(ext==".rar"||ext==".7z"||ext==".tar"||ext==".gz"||ext==".tgz"){ const char* t=head.compare(0,4,"Rar!")==0?"RAR archive":head.compare(0,2,"7z")==0?"7-Zip archive":(head.size()>262&&head.compare(257,5,"ustar")==0)?"TAR archive":(head.size()>2&&(unsigned char)head[0]==0x1f&&(unsigned char)head[1]==0x8b)?"GZIP data":"archive (type not recognised from its header)"; o<<"  "<<t<<". Only ZIP archives are opened and listed here; this one is not unpacked or installed.\n"; return o.str(); }
    if(imageSize(head,kind,w,h)){ o<<"  "<<kind<<" image"; if(w&&h) o<<", "<<w<<" x "<<h<<" pixels"; o<<". I can read its size and type, but I cannot look at the picture itself.\n"; return o.str(); }
    if(head.size()>=2&&head.compare(0,2,"MZ")==0){ pg::PeInfo pe=pg::inspectPe(p); if(pe.valid){ o<<"  Windows "<<(pe.isDll?"DLL":"program")<<", "<<pe.archName()<<"; 4 GB (Large Address Aware) flag: "<<(pe.laa?"ON":"OFF")<<"; stored checksum "<<pe.storedChecksum<<".\n  Nothing is run or installed from a chat attachment.\n"; return o.str(); } }
    bool logLike=ext==".log"||ext==".debug"||lname.find("log")!=std::string::npos;
    static const std::set<std::string> textExt={".cpp",".c",".h",".hpp",".inl",".asm",".py",".ps1",".bat",".sh",".cmake",".sln",".vcxproj",".yml",".yaml",".json",".xml",".ini",".cfg",".toml",".csv",".txt",".md",".log",".debug",".svg"};
    if(textExt.count(ext)||lname=="cmakelists.txt"||looksText(head.substr(0,4096))){ if(looksText(head.substr(0,4096))){ o<<textSummary(head,logLike); return o.str(); } }
    o<<"  Binary data. First bytes:"; for(size_t i=0;i<std::min<size_t>(16,head.size());i++){ char b[8]; std::snprintf(b,sizeof b," %02X",(unsigned)(unsigned char)head[i]); o<<b; } o<<"\n  I do not know this format, so I only report its size and hash.\n"; return o.str();
}
std::string poneglyphView(const fs::path& file){
    pg::DropInfo d=pg::classifyDrop(file); std::ostringstream o;
    const char* k=d.kind==pg::DropKind::Addon?"an add-on":d.kind==pg::DropKind::ReShadePreset?"a ReShade preset":d.kind==pg::DropKind::Shader?"a shader":d.kind==pg::DropKind::ShaderHeader?"a shader header":d.kind==pg::DropKind::Archive?"a ZIP archive":d.kind==pg::DropKind::UnsupportedArchive?"an archive format I do not open":d.kind==pg::DropKind::ProxyDll?"a DLL with a protected name":d.kind==pg::DropKind::Program?"a program":d.kind==pg::DropKind::Config?"a settings file":"a file I do not recognise";
    o<<"This looks like "<<k<<" ("<<d.reason<<").\n"; if(d.installable) o<<"It can go through the Add-ons page into the \""<<d.target<<"\" folder. Nothing is installed from the chat.\n"; else o<<"I would not install it. Poneglyph only installs files it can classify safely.\n";
    return o.str();
}
}
