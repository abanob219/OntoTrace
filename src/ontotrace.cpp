#include "ontotrace.hpp"
#include <algorithm>
#include <charconv>
#include <deque>
#include <istream>
#include <ostream>
#include <stdexcept>

namespace onto {
namespace {
constexpr auto MAX_LINE=16384u, MAX_ROWS=100000u, MAX_FIELD=4096u;
constexpr std::size_t MAX_BYTES=32u*1024u*1024u;
std::vector<std::string> split(const std::string& line, char separator) {
    std::vector<std::string> out;
    std::size_t begin=0, end;
    while ((end=line.find(separator,begin))!=std::string::npos) {
        out.emplace_back(line.substr(begin,end-begin));
        begin=end+1;
    }
    out.emplace_back(line.substr(begin)); return out;
}
bool identifier(const std::string&s) {
    if(s.empty()||s.size()>128) return false;
    for(unsigned char c:s) if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-')) return false;
    return true;
}
bool field(const std::string&s) {
    if(s.empty()||s.size()>MAX_FIELD) return false;
    for(unsigned char c:s) if(c<32 || c>126) return false;
    return true;
}
// A streaming, bounded reader: reject an oversized physical line without allocating it.
bool read_line(std::istream& in,std::string& v,std::size_t& i,std::size_t& total) {
    v.clear(); char c; bool got=false;
    while(in.get(c)) {
        got=true;
        if(++total>MAX_BYTES) throw std::runtime_error("file byte limit exceeded");
        if(c=='\n') break;
        if(v.size()>=MAX_LINE) throw std::runtime_error("line "+std::to_string(i+1)+": exceeds line limit");
        v.push_back(c);
    }
    if(!got) { if(in.bad()) throw std::runtime_error("read failure"); return false; }
    if(++i>MAX_ROWS) throw std::runtime_error("row limit exceeded");
    if(!v.empty() && v.back()=='\r') v.pop_back();
    return true;
}
[[noreturn]] void fail(std::size_t n,const std::string& e) {throw std::runtime_error("line "+std::to_string(n)+": "+e);}
bool ignore(const std::string&s) {return s.empty()||s[0]=='#';}
int parse_confidence(const std::string& s) {
    int n=0;
    const auto r=std::from_chars(s.data(),s.data()+s.size(),n);
    if(r.ec!=std::errc()||r.ptr!=s.data()+s.size()||n<0||n>100) return -1;
    return n;
}
int confidence(const Edge&e) {
    int best=0; for(const auto& ev:e.evidence) best=std::max(best,ev.confidence); return best;
}
}
std::string normalize(std::string s) {
    std::string out; bool space=false;
    for(unsigned char c:s) {
        if(c==' '||c=='\t'||c=='\n'||c=='\r'||c=='-'||c=='_'||c=='.') {space=!out.empty(); continue;}
        if(space) {out+=' '; space=false;}
        out+=static_cast<char>(c>='A'&&c<='Z'?c+32:c);
    }
    return out;
}
std::string json(const std::string& s) {
    std::string out="\""; const char* hex="0123456789abcdef";
    for(unsigned char c:s) {
        if(c=='"'||c=='\\') {out+='\\'; out+=static_cast<char>(c);}
        else if(c<32||c>126) {out+="\\u00"; out+=hex[c>>4]; out+=hex[c&15];}
        else out+=static_cast<char>(c);
    }
    return out+'"';
}
void Graph::schema(std::istream& in) {
    if(loaded_schema_) throw std::logic_error("schema already loaded");
    std::string line; std::size_t n=0,total=0;
    while(read_line(in,line,n,total)) {
        if(ignore(line)) continue;
        auto f=split(line,'\t');
        if(f.size()==2&&f[0]=="type"&&identifier(f[1])) {
            if(!types_.insert(f[1]).second) fail(n,"duplicate type");
        } else if(f.size()==5&&f[0]=="relation"&&identifier(f[1])&&types_.count(f[2])&&types_.count(f[3])&&(f[4]=="many"||f[4]=="functional")) {
            if(!relations_.emplace(f[1],Relation{f[2],f[3],f[4]=="functional"}).second) fail(n,"duplicate relation");
        } else fail(n,"invalid schema directive (declare types first)");
    }
    if(types_.empty()||relations_.empty()) throw std::runtime_error("empty schema");
    loaded_schema_=true;
}
void Graph::entities(std::istream& in) {
    if(!loaded_schema_||loaded_entities_) throw std::logic_error("entities require one loaded schema");
    std::string line; std::size_t n=0,total=0;
    while(read_line(in,line,n,total)) {
        if(ignore(line)) continue;
        auto f=split(line,'\t');
        if(f.size()!=4||!identifier(f[0])||!types_.count(f[1])||!field(f[2])||normalize(f[2]).empty()) fail(n,"invalid entity");
        if(!entities_.emplace(f[0],Entity{f[1],f[2]}).second) fail(n,"duplicate entity ID");
        aliases_[normalize(f[0])].insert(f[0]);
        aliases_[normalize(f[2])].insert(f[0]);
        const auto aliases=split(f[3],'|');
        if(aliases.size()>64) fail(n,"too many aliases");
        if(!f[3].empty()) for(const auto& a:aliases) {
            if(!field(a)||normalize(a).empty()) fail(n,"invalid alias");
            aliases_[normalize(a)].insert(f[0]);
        }
    }
    if(entities_.empty()) throw std::runtime_error("empty entity registry");
    loaded_entities_=true;
}
std::pair<std::string,std::string> Graph::resolve(const std::string& name) const {
    const auto i=aliases_.find(normalize(name));
    if(i==aliases_.end()) return {"","unknown_alias"};
    if(i->second.size()!=1) return {"","ambiguous_alias"};
    return {*i->second.begin(),""};
}
void Graph::claims(std::istream& in) {
    if(!loaded_entities_||loaded_claims_) throw std::logic_error("claims require one loaded entity registry");
    std::string line; std::size_t n=0,total=0;
    std::map<std::tuple<std::string,std::string,std::string,Triple>,int> seen;
    auto decision=[&](const std::string& s,const std::string& r){decisions_.push_back({n,s,r});};
    while(read_line(in,line,n,total)) {
        if(ignore(line)) continue;
        auto f=split(line,'\t');
        if(f.size()!=7||!std::all_of(f.begin(),f.end(),field)) {decision("rejected","malformed_record"); continue;}
        const int conf=parse_confidence(f[6]);
        if(conf<0) {decision("rejected","invalid_confidence"); continue;}
        const auto [s,s_err]=resolve(f[3]);
        const auto [o,o_err]=resolve(f[5]);
        if(!s_err.empty()) {decision("rejected","subject_"+s_err); continue;}
        if(!o_err.empty()) {decision("rejected","object_"+o_err); continue;}
        const auto ri=relations_.find(f[4]);
        if(ri==relations_.end()) {decision("rejected","unknown_relation"); continue;}
        if(entities_.at(s).type!=ri->second.from||entities_.at(o).type!=ri->second.to) {decision("rejected","type_mismatch"); continue;}
        const Triple t{s,f[4],o};
        const auto [at, fresh]=seen.emplace(std::make_tuple(f[0],f[1],f[2],t),conf);
        if(!fresh) {
            if(at->second==conf) decision("duplicate","same_evidence");
            else decision("rejected","inconsistent_evidence_confidence");
            continue;
        }
        edges_[t].evidence.push_back({f[0],f[1],f[2],conf});
        decision("accepted","validated");
    }
    std::map<std::pair<std::string,std::string>,std::size_t> counts;
    for(const auto& [t,e]:edges_) if(relations_.at(std::get<1>(t)).functional) ++counts[{std::get<0>(t),std::get<1>(t)}];
    for(auto& [t,e]:edges_) {
        e.conflict=counts[{std::get<0>(t),std::get<1>(t)}]>1;
        std::sort(e.evidence.begin(),e.evidence.end(),[](auto& a,auto& b){return std::tie(a.source,a.version,a.locator,a.confidence)<std::tie(b.source,b.version,b.locator,b.confidence);});
    }
    loaded_claims_=true;
}
std::optional<std::vector<Step>> Graph::path(const std::string& a,const std::string& b,int min,bool include_conflicts) const {
    if(!loaded_claims_) throw std::logic_error("load claims before querying");
    if(min<0||min>100) throw std::invalid_argument("confidence out of range");
    const auto [start,sa]=resolve(a); const auto [target,sb]=resolve(b);
    if(!sa.empty()||!sb.empty()) throw std::invalid_argument("query endpoint unknown or ambiguous");
    std::map<std::string,std::vector<Step>> adj;
    for(const auto& [t,e]:edges_) {
        const auto& [s,r,o]=t;
        if((include_conflicts||!e.conflict)&&confidence(e)>=min) adj[s].push_back({s,r,o});
    }
    std::map<std::string,Step> parent;
    std::set<std::string> visited{start};
    std::deque<std::string> q{start};
    while(!q.empty()) {
        auto current=q.front(); q.pop_front();
        if(current==target) {
            std::vector<Step> result;
            while(current!=start) {const auto& p=parent.at(current); result.push_back(p); current=p.subject;}
            std::reverse(result.begin(),result.end()); return result;
        }
        for(const auto& next:adj[current]) if(visited.insert(next.object).second) {parent.emplace(next.object,next); q.push_back(next.object);}
    }
    return std::nullopt;
}
void Graph::write_json(std::ostream& out) const {
    out<<"{\"entities\":["; bool first=true;
    for(const auto& [id,e]:entities_) {if(!first)out<<","; first=false; out<<"{\"id\":"<<json(id)<<",\"type\":"<<json(e.type)<<",\"label\":"<<json(e.label)<<"}";}
    out<<"],\"edges\":["; first=true;
    for(const auto& [t,e]:edges_) {
        if(!first) out<<",";
        first=false; const auto&[s,r,o]=t;
        out<<"{\"subject\":"<<json(s)<<",\"relation\":"<<json(r)<<",\"object\":"<<json(o)<<",\"confidence\":"<<confidence(e)<<",\"conflict\":"<<(e.conflict?"true":"false")<<",\"evidence\":[";
        bool f=true; for(const auto& ev:e.evidence) {if(!f)out<<",";f=false;out<<"{\"source\":"<<json(ev.source)<<",\"version\":"<<json(ev.version)<<",\"locator\":"<<json(ev.locator)<<",\"confidence\":"<<ev.confidence<<"}";}
        out<<"]}";
    }
    out<<"],\"decisions\":[";first=true;
    for(const auto& d:decisions_) {if(!first)out<<",";first=false;out<<"{\"line\":"<<d.line<<",\"status\":"<<json(d.status)<<",\"reason\":"<<json(d.reason)<<"}";}
    out<<"]}\n";
}
void Graph::write_dot(std::ostream& out) const {
    out<<"digraph OntoTrace {\n  rankdir=LR;\n  node [shape=box,style=rounded];\n";
    for(const auto& [id,e]:entities_) out<<"  "<<json(id)<<" [label="<<json(e.label+" ["+e.type+"]")<<"];\n";
    for(const auto& [t,e]:edges_) {const auto&[s,r,o]=t;out<<"  "<<json(s)<<" -> "<<json(o)<<" [label="<<json(r+" ("+std::to_string(confidence(e))+"%)")<<(e.conflict?", color=red, style=dashed":"")<<"];\n";}
    out<<"}\n";
}
}
