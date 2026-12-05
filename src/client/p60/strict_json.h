#pragma once
#include <map>
#include <cstdlib>
#include <limits>

namespace strict_json {
struct Value {
    enum Kind { Null,Boolean,Number,String,Array,Object } kind=Null;
    bool boolean=false; double number=0; std::string string;
    std::vector<Value> array; std::map<std::string,Value> object;
    const Value& get(const std::string& key) const {
        const auto i=object.find(key);
        if (kind!=Object||i==object.end()) throw std::runtime_error("Missing JSON field: "+key);
        return i->second;
    }
};
class Parser {
    const std::string& s; std::size_t at=0,nodes=0;
    void space() { while (at<s.size()&&(s[at]==' '||s[at]=='\r'||s[at]=='\n'||s[at]=='\t')) ++at; }
    char take() { if (at==s.size()) throw std::runtime_error("Truncated JSON"); return s[at++]; }
    bool consume(char c) { space(); if (at<s.size()&&s[at]==c) { ++at; return true; } return false; }
    unsigned hex4() {
        unsigned v=0;
        for (unsigned i=0;i<4;++i) { const char c=take(); v<<=4;
            if (c>='0'&&c<='9') v+=c-'0'; else if (c>='a'&&c<='f') v+=c-'a'+10;
            else if (c>='A'&&c<='F') v+=c-'A'+10; else throw std::runtime_error("Invalid JSON Unicode escape"); }
        return v;
    }
    static void utf8(std::string& out,unsigned c) {
        if (c<0x80) out.push_back(static_cast<char>(c));
        else if (c<0x800) { out.push_back(static_cast<char>(0xC0|(c>>6))); out.push_back(static_cast<char>(0x80|(c&63))); }
        else if (c<0x10000) { out.push_back(static_cast<char>(0xE0|(c>>12))); out.push_back(static_cast<char>(0x80|((c>>6)&63))); out.push_back(static_cast<char>(0x80|(c&63))); }
        else { out.push_back(static_cast<char>(0xF0|(c>>18))); out.push_back(static_cast<char>(0x80|((c>>12)&63))); out.push_back(static_cast<char>(0x80|((c>>6)&63))); out.push_back(static_cast<char>(0x80|(c&63))); }
    }
    std::string text() {
        if (take()!='"') throw std::runtime_error("Expected JSON string");
        std::string out;
        for (;;) {
            const auto c=static_cast<unsigned char>(take());
            if (c=='"') return out;
            if (c<32) throw std::runtime_error("Control character in JSON string");
            if (c=='\\') {
                switch (take()) {
                case '"': out+='"'; break; case '\\': out+='\\'; break; case '/': out+='/'; break;
                case 'b': out+='\b'; break; case 'f': out+='\f'; break; case 'n': out+='\n'; break;
                case 'r': out+='\r'; break; case 't': out+='\t'; break;
                case 'u': { unsigned code=hex4();
                    if (code>=0xD800&&code<=0xDBFF) {
                        if (take()!='\\'||take()!='u') throw std::runtime_error("Unpaired JSON surrogate");
                        const unsigned low=hex4(); if (low<0xDC00||low>0xDFFF) throw std::runtime_error("Unpaired JSON surrogate");
                        code=0x10000+((code-0xD800)<<10)+low-0xDC00;
                    } else if (code>=0xDC00&&code<=0xDFFF) throw std::runtime_error("Unpaired JSON surrogate");
                    utf8(out,code); break; }
                default: throw std::runtime_error("Invalid JSON escape");
                }
            } else out.push_back(static_cast<char>(c));
            if (out.size()>2048) throw std::runtime_error("JSON string exceeds limit");
        }
    }
    Value value(unsigned depth) {
        if (depth>24||++nodes>262144) throw std::runtime_error("JSON complexity exceeds limit");
        space(); if (at==s.size()) throw std::runtime_error("Missing JSON value");
        Value v;
        if (s[at]=='"') { v.kind=Value::String; v.string=text(); return v; }
        if (consume('{')) {
            v.kind=Value::Object; if (consume('}')) return v;
            do { space(); const std::string key=text(); if (!consume(':')) throw std::runtime_error("Missing JSON colon");
                if (!v.object.emplace(key,value(depth+1)).second) throw std::runtime_error("Duplicate JSON field: "+key);
            } while (consume(','));
            if (!consume('}')) throw std::runtime_error("Missing JSON object end"); return v;
        }
        if (consume('[')) {
            v.kind=Value::Array; if (consume(']')) return v;
            do { v.array.push_back(value(depth+1)); } while (consume(','));
            if (!consume(']')) throw std::runtime_error("Missing JSON array end"); return v;
        }
        for (const auto* literal:{"null","true","false"}) {
            const std::size_t n=std::strlen(literal);
            if (s.compare(at,n,literal)==0) { at+=n; v.kind=literal[0]=='n'?Value::Null:Value::Boolean; v.boolean=literal[0]=='t'; return v; }
        }
        const auto start=at;
        if (s[at]=='-') ++at;
        if (at==s.size()) throw std::runtime_error("Invalid JSON number");
        if (s[at]=='0') ++at;
        else { if (s[at]<'1'||s[at]>'9') throw std::runtime_error("Invalid JSON value");
            while (at<s.size()&&s[at]>='0'&&s[at]<='9') ++at; }
        if (at<s.size()&&s[at]=='.') { ++at; const auto begin=at;
            while (at<s.size()&&s[at]>='0'&&s[at]<='9') ++at;
            if (at==begin) throw std::runtime_error("Invalid JSON fraction"); }
        if (at<s.size()&&(s[at]=='e'||s[at]=='E')) { ++at;
            if (at<s.size()&&(s[at]=='+'||s[at]=='-')) ++at;
            const auto begin=at; while (at<s.size()&&s[at]>='0'&&s[at]<='9') ++at;
            if (at==begin) throw std::runtime_error("Invalid JSON exponent"); }
        std::istringstream input(s.substr(start,at-start)); input.imbue(std::locale::classic());
        input>>v.number;
        if (!input||!std::isfinite(v.number)) throw std::runtime_error("Nonfinite/out-of-range JSON number");
        v.kind=Value::Number; return v;
    }
public:
    explicit Parser(const std::string& input):s(input) {}
    Value parse() {
        if (s.size()>16*1024*1024) throw std::runtime_error("JSON exceeds 16 MiB");
        if (s.size()>=3&&static_cast<unsigned char>(s[0])==0xEF&&static_cast<unsigned char>(s[1])==0xBB&&static_cast<unsigned char>(s[2])==0xBF) at=3;
        auto v=value(0); space(); if (at!=s.size()) throw std::runtime_error("Trailing JSON data"); return v;
    }
};
inline const std::string& text(const Value& v) { if (v.kind!=Value::String) throw std::runtime_error("Expected string value"); return v.string; }
inline double number(const Value& v) { if (v.kind!=Value::Number) throw std::runtime_error("Expected numeric value"); return v.number; }
inline void fields(const Value& v,std::initializer_list<const char*> expected) {
    if (v.kind!=Value::Object||v.object.size()!=expected.size()) throw std::runtime_error("Unsupported JSON fields");
    for (auto key:expected) v.get(key);
}
}
