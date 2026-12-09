#include "poneglyph/json.hpp"
#include <cstdio>
#include <cstdlib>
namespace pg {
const Json* Json::get(const std::string& key) const { if(type!=Obj) return nullptr; for(const auto& kv:o) if(kv.first==key) return &kv.second; return nullptr; }
std::string Json::str(const std::string& key,const std::string& def) const { const Json* j=get(key); return (j&&j->type==Str)?j->s:def; }
namespace {
struct Parser {
    const std::string& t; size_t i=0; std::string err;
    explicit Parser(const std::string& s):t(s){}
    bool fail(const char* m){ if(err.empty()) err=std::string(m)+" at byte "+std::to_string(i); return false; }
    void ws(){ while(i<t.size()&&(t[i]==' '||t[i]=='\t'||t[i]=='\n'||t[i]=='\r')) i++; }
    static void utf8(std::string& o,unsigned cp){ if(cp<0x80) o+=(char)cp; else if(cp<0x800){ o+=(char)(0xC0|(cp>>6)); o+=(char)(0x80|(cp&0x3F)); } else if(cp<0x10000){ o+=(char)(0xE0|(cp>>12)); o+=(char)(0x80|((cp>>6)&0x3F)); o+=(char)(0x80|(cp&0x3F)); } else { o+=(char)(0xF0|(cp>>18)); o+=(char)(0x80|((cp>>12)&0x3F)); o+=(char)(0x80|((cp>>6)&0x3F)); o+=(char)(0x80|(cp&0x3F)); } }
    bool hex4(unsigned& v){ if(i+4>t.size()) return fail("short \\u escape"); v=0; for(int k=0;k<4;k++){ char c=t[i++]; v<<=4; if(c>='0'&&c<='9') v|=(unsigned)(c-'0'); else if(c>='a'&&c<='f') v|=(unsigned)(c-'a'+10); else if(c>='A'&&c<='F') v|=(unsigned)(c-'A'+10); else return fail("bad \\u escape"); } return true; }
    bool str(std::string& out){
        if(i>=t.size()||t[i]!='"') return fail("expected a string"); i++;
        while(i<t.size()){ unsigned char c=(unsigned char)t[i++]; if(c=='"') return true; if(c<0x20) return fail("control character in string");
            if(c!='\\'){ out+=(char)c; continue; } if(i>=t.size()) return fail("bad escape"); char d=t[i++];
            switch(d){ case '"': out+='"'; break; case '\\': out+='\\'; break; case '/': out+='/'; break; case 'b': out+='\b'; break; case 'f': out+='\f'; break; case 'n': out+='\n'; break; case 'r': out+='\r'; break; case 't': out+='\t'; break;
                case 'u': { unsigned v=0; if(!hex4(v)) return false; if(v>=0xD800&&v<0xDC00){ if(i+1<t.size()&&t[i]=='\\'&&t[i+1]=='u'){ i+=2; unsigned lo=0; if(!hex4(lo)) return false; if(lo<0xDC00||lo>0xDFFF) return fail("bad surrogate pair"); v=0x10000+((v-0xD800)<<10)+(lo-0xDC00); } else return fail("lone surrogate"); } utf8(out,v); break; }
                default: return fail("unknown escape"); } }
        return fail("unterminated string");
    }
    bool value(Json& j,int depth){
        if(depth>64) return fail("nested too deeply"); ws(); if(i>=t.size()) return fail("unexpected end");
        char c=t[i];
        if(c=='{'){ j.type=Json::Obj; i++; ws(); if(i<t.size()&&t[i]=='}'){ i++; return true; }
            for(;;){ ws(); std::string k; if(!str(k)) return false; ws(); if(i>=t.size()||t[i]!=':') return fail("expected ':'"); i++; Json v; if(!value(v,depth+1)) return false; j.o.emplace_back(k,std::move(v)); ws(); if(i<t.size()&&t[i]==','){ i++; continue; } if(i<t.size()&&t[i]=='}'){ i++; return true; } return fail("expected ',' or '}'"); } }
        if(c=='['){ j.type=Json::Arr; i++; ws(); if(i<t.size()&&t[i]==']'){ i++; return true; }
            for(;;){ Json v; if(!value(v,depth+1)) return false; j.a.push_back(std::move(v)); ws(); if(i<t.size()&&t[i]==','){ i++; continue; } if(i<t.size()&&t[i]==']'){ i++; return true; } return fail("expected ',' or ']'"); } }
        if(c=='"'){ j.type=Json::Str; return str(j.s); }
        if(t.compare(i,4,"true")==0){ i+=4; j.type=Json::Bool; j.b=true; return true; }
        if(t.compare(i,5,"false")==0){ i+=5; j.type=Json::Bool; j.b=false; return true; }
        if(t.compare(i,4,"null")==0){ i+=4; j.type=Json::Null; return true; }
        if(c=='-'||(c>='0'&&c<='9')){ size_t s=i; if(t[i]=='-') i++; while(i<t.size()&&((t[i]>='0'&&t[i]<='9')||t[i]=='.'||t[i]=='e'||t[i]=='E'||t[i]=='+'||t[i]=='-')) i++; std::string num=t.substr(s,i-s); char* end=nullptr; double d=std::strtod(num.c_str(),&end); if(end==num.c_str()||*end!=0) return fail("bad number"); j.type=Json::Num; j.n=d; return true; }
        return fail("unexpected character");
    }
};
}
bool parseJson(const std::string& text,Json& out,std::string* error){
    if(text.size()>8u*1024u*1024u){ if(error) *error="JSON text is too large"; return false; }
    Parser p(text); Json j; if(!p.value(j,0)){ if(error) *error=p.err; return false; } p.ws(); if(p.i!=text.size()){ if(error) *error="extra text after the JSON value"; return false; }
    out=std::move(j); return true;
}
std::string jsonQuote(const std::string& s){
    std::string o="\""; for(unsigned char c:s){ switch(c){ case '"': o+="\\\""; break; case '\\': o+="\\\\"; break; case '\n': o+="\\n"; break; case '\r': o+="\\r"; break; case '\t': o+="\\t"; break; default: if(c<0x20){ char b[8]; std::snprintf(b,sizeof b,"\\u%04x",(unsigned)c); o+=b; } else o.push_back((char)c); } } o+="\""; return o;
}
}
