// Attachment inspection, persona answers and document retrieval.
#include "pg_attach.h"
#include "pg_brain_api.h"
#include "pg_retrieval.h"
#include <cstdio>
#include <ctime>
#include <fstream>
#include <utility>
#include <vector>
namespace fs=std::filesystem;
static int g_ok=0,g_bad=0;
#define CHECK(c) do{ if(c) g_ok++; else { g_bad++; std::printf("FAIL line %d: %s\n",__LINE__,#c); } }while(0)
static bool has(const std::string& s,const std::string& n){ return s.find(n)!=std::string::npos; }
static void put(const fs::path& p,const std::string& t){ std::error_code ec; fs::create_directories(p.parent_path(),ec); std::ofstream o(p,std::ios::binary); o.write(t.data(),(std::streamsize)t.size()); }
static void le32(std::string& s,unsigned v){ for(int i=0;i<4;i++) s.push_back((char)((v>>(8*i))&0xFF)); }
static void le16(std::string& s,unsigned v){ s.push_back((char)(v&0xFF)); s.push_back((char)((v>>8)&0xFF)); }
static std::string zipWith(const std::vector<std::pair<std::string,unsigned>>& e){
    std::string cd; for(const auto& x:e){ cd+="PK\x01\x02"; le16(cd,20); le16(cd,20); le16(cd,0); le16(cd,0); le16(cd,0); le16(cd,0); le32(cd,0); le32(cd,x.second); le32(cd,x.second); le16(cd,(unsigned)x.first.size()); le16(cd,0); le16(cd,0); le16(cd,0); le16(cd,0); le32(cd,0); le32(cd,0); cd+=x.first; }
    std::string z; z+=cd; z+="PK\x05\x06"; le16(z,0); le16(z,0); le16(z,(unsigned)e.size()); le16(z,(unsigned)e.size()); le32(z,(unsigned)cd.size()); le32(z,0); le16(z,0); return z; }
int main(){
    fs::path T=fs::temp_directory_path()/("pgbrain_at_"+std::to_string((long long)std::time(nullptr))); std::error_code ec; fs::remove_all(T,ec); fs::create_directories(T,ec);
    put(T/"notes.txt","line one\nline two\nC:\\Users\\Alice\\secret\\a.txt at 10.1.2.3\n"); std::string r=pgbrain::inspectAttachment(T/"notes.txt"); CHECK(has(r,"notes.txt")); CHECK(has(r,"SHA-256")); CHECK(has(r,"3 lines")); CHECK(!has(r,"Alice")); CHECK(!has(r,"10.1.2.3")); CHECK(has(r,"<path>"));
    put(T/"game.log","start\nERROR: could not open device\nok\nFatal exception in thread\n"); r=pgbrain::inspectAttachment(T/"game.log"); CHECK(has(r,"Lines that look like problems")); CHECK(has(r,"could not open device")); CHECK(has(r,"error 1"));
    put(T/"run.debug","d1\nd2\n"); CHECK(has(pgbrain::inspectAttachment(T/"run.debug"),"2 lines"));
    std::string png("\x89PNG\r\n\x1a\n",8); png+=std::string("\0\0\0\rIHDR",8); for(int s:{0,0,2,0}) png.push_back((char)s); for(int s:{0,0,1,64}) png.push_back((char)s); png+=std::string(20,'\0'); put(T/"a.png",png); r=pgbrain::inspectAttachment(T/"a.png"); CHECK(has(r,"PNG image, 512 x 320"));
    std::string jpg("\xFF\xD8\xFF\xE0\x00\x10JFIF\x00\x01\x01\x00\x00\x01\x00\x01\x00\x00",20); jpg+=std::string("\xFF\xC0\x00\x11\x08\x01\xE0\x02\x80\x03\x01\x11\x00\x02\x11\x01\x03\x11\x01",19); put(T/"b.jpg",jpg); r=pgbrain::inspectAttachment(T/"b.jpg"); CHECK(has(r,"JPEG image, 640 x 480"));
    put(T/"ok.zip",zipWith({{"a.txt",10},{"dir/b.asi",2048}})); r=pgbrain::inspectAttachment(T/"ok.zip"); CHECK(has(r,"2 entries")); CHECK(has(r,"b.asi")); CHECK(!has(r,"UNSAFE"));
    put(T/"bad.zip",zipWith({{"../evil.dll",5},{"fine.txt",5}})); r=pgbrain::inspectAttachment(T/"bad.zip"); CHECK(has(r,"UNSAFE PATH")); CHECK(has(r,"refuse"));
    put(T/"broken.zip","PK-not-a-zip"); CHECK(has(pgbrain::inspectAttachment(T/"broken.zip"),"does not look like"));
    put(T/"a.rar",std::string("Rar!\x1a\x07\x00",7)+std::string(50,'x')); CHECK(has(pgbrain::inspectAttachment(T/"a.rar"),"RAR archive")); put(T/"a.7z",std::string("7z\xBC\xAF\x27\x1C",6)+std::string(50,'x')); CHECK(has(pgbrain::inspectAttachment(T/"a.7z"),"7-Zip"));
    put(T/"mystery.bin",std::string("\x00\x01\x02\x03\xFF",5)+std::string(40,'\0')); r=pgbrain::inspectAttachment(T/"mystery.bin"); CHECK(has(r,"Binary data")); CHECK(has(r,"00 01 02 03 FF"));
    put(T/"fake.dll","MZ-this-is-not-pe"); CHECK(!has(pgbrain::inspectAttachment(T/"fake.dll"),"Windows DLL")); CHECK(has(pgbrain::inspectAttachment(T/"missing.txt"),"not a file"));
    put(T/"mod.asi","x"); CHECK(has(pgbrain::poneglyphView(T/"mod.asi"),"add-on")); CHECK(has(pgbrain::poneglyphView(T/"mod.asi"),"Nothing is installed from the chat")); put(T/"setup.exe","x"); CHECK(has(pgbrain::poneglyphView(T/"setup.exe"),"would not install"));
    put(T/"k"/"help.txt","Installing Poneglyph\n\nPress Install Poneglyph on the Home page. Poneglyph keeps a verified backup of the original d3d9 file and can undo the install at any time.\n\nFrame limit\n\nThe frame limit option caps the frames per second of the game. Choose 60 FPS for games built for sixty frames per second.\n");
    std::string a=pgbrain::answerFromKnowledge("how do I install poneglyph and keep a backup",T/"k"); CHECK(has(a,"verified backup")); CHECK(has(a,"(from help.txt)")); a=pgbrain::answerFromKnowledge("what does the frame limit do",T/"k"); CHECK(has(a,"frames per second"));
    CHECK(pgbrain::answerFromKnowledge("zebra giraffe astronaut",T/"k").empty()); CHECK(pgbrain::answerFromKnowledge("anything",T/"nodir").empty());
    char out[2048]; std::string kd=(T/"k").string(); int n=pgbrain_ask_persona("hello",0,kd.c_str(),out,2048); CHECK(n>0&&has(out,"I am Poneglyph")); n=pgbrain_ask_persona("hello",1,kd.c_str(),out,2048); CHECK(has(out,"Sogeking here"));
    n=pgbrain_ask_persona("how do I install poneglyph and keep a backup",0,kd.c_str(),out,2048); CHECK(has(out,"verified backup")); n=pgbrain_ask_persona("how do I install poneglyph and keep a backup",1,kd.c_str(),out,2048); CHECK(has(out,"not a file check"));
    std::string q="sha256 of \""+(T/"notes.txt").string()+"\""; n=pgbrain_ask_persona(q.c_str(),1,kd.c_str(),out,2048); CHECK(has(out,"SHA-256 of notes.txt")); n=pgbrain_ask_persona(q.c_str(),0,kd.c_str(),out,2048); CHECK(has(out,"Sogeking's job"));
    n=pgbrain_ask_persona("quantum banana",0,kd.c_str(),out,2048); CHECK(has(out,"will not guess")); std::string p=(T/"notes.txt").string(); n=pgbrain_inspect(p.c_str(),out,2048); CHECK(n>0&&has(out,"notes.txt")); n=pgbrain_classify(p.c_str(),out,2048); CHECK(n>0);
    fs::remove_all(T,ec); std::printf("%d checks passed, %d failed\n",g_ok,g_bad); return g_bad==0?0:1;
}
