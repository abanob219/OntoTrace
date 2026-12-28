#include "ontotrace.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <charconv>
int main(int argc,char*argv[]) {
    try {
        if(argc<5) throw std::invalid_argument("usage: ontotrace json|dot SCHEMA ENTITIES CLAIMS | ontotrace path SCHEMA ENTITIES CLAIMS FROM TO [MIN_CONFIDENCE] [--include-conflicts]");
        const std::string mode=argv[1]; onto::Graph g;
        std::ifstream s(argv[2]),e(argv[3]),c(argv[4]);
        if(!s||!e||!c) throw std::runtime_error("cannot open one or more input files");
        g.schema(s); g.entities(e); g.claims(c);
        if(mode=="json"&&argc==5) g.write_json(std::cout);
        else if(mode=="dot"&&argc==5) g.write_dot(std::cout);
        else if(mode=="path"&&argc>=7&&argc<=9) {
            int min=0; bool include=false, min_set=false;
            for(int i=7;i<argc;++i) {
                std::string a=argv[i];
                if(a=="--include-conflicts"&&!include) include=true;
                else if(!min_set) {auto r=std::from_chars(a.data(),a.data()+a.size(),min); if(r.ec!=std::errc()||r.ptr!=a.data()+a.size()) throw std::invalid_argument("invalid confidence"); min_set=true;}
                else throw std::invalid_argument("unexpected path argument");
            }
            auto p=g.path(argv[5],argv[6],min,include);
            std::cout<<"{\"found\":"<<(p?"true":"false")<<",\"steps\":[";
            if(p) {bool first=true; for(const auto& step:*p) {if(!first)std::cout<<",";first=false;std::cout<<"{\"subject\":"<<onto::json(step.subject)<<",\"relation\":"<<onto::json(step.relation)<<",\"object\":"<<onto::json(step.object)<<"}";}}
            std::cout<<"]}\n";
        } else throw std::invalid_argument("invalid command or argument count");
        return 0;
    } catch(const std::exception& ex) {std::cerr<<"ontotrace: "<<ex.what()<<"\n";return 2;}
}
