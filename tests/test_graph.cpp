#include "ontotrace.hpp"
#include <iostream>
#include <sstream>
#include <stdexcept>
#define CHECK(x) do { if(!(x)) throw std::runtime_error("line "+std::to_string(__LINE__)+": "#x); } while(false)
using namespace onto;
Graph input(std::string claims) {
    Graph g;
    std::istringstream s("type\tPerson\ntype\tOrg\ntype\tCity\nrelation\tworks_at\tPerson\tOrg\tfunctional\nrelation\tlocated_in\tOrg\tCity\tmany\nrelation\tknows\tPerson\tPerson\tmany\n");
    std::istringstream e("p1\tPerson\tAda Smith\tA. Smith|Abe\np2\tPerson\tAlan Poe\tAbe\no1\tOrg\tExample Org\tExample\no2\tOrg\tOther Org\tOther\nc1\tCity\tTest City\tTown\n");
    std::istringstream c(claims);
    g.schema(s);g.entities(e);g.claims(c); return g;
}
int main() {
    try {
        CHECK(normalize("  ADA--Smith__.  ")=="ada smith");
        auto g=input(
            "a\t1\tl1\tAda Smith\tworks_at\tExample\t95\n"
            "a\t1\tl1\tAda Smith\tworks_at\tExample\t95\n"
            "a\t1\tl1\tp1\tworks_at\to1\t40\n"
            "b\t1\tl2\tA. Smith\tworks_at\to1\t80\n"
            "a\t1\tl3\tExample\tlocated_in\tTown\t85\n"
            "a\t1\tl4\tAbe\tworks_at\tExample\t90\n"
            "a\t1\tl5\tAbsent\tworks_at\tExample\t90\n"
            "a\t1\tl6\tExample\tworks_at\tAda Smith\t90\n"
            "a\t1\tl7\tAda Smith\tbad_relation\tExample\t90\n"
            "a\t1\tl8\tAda Smith\tworks_at\tExample\t101\n"
            "malformed\n");
        CHECK(g.edges().size()==2); CHECK(g.decisions().size()==11);
        CHECK(g.decisions()[1].status=="duplicate");
        CHECK(g.decisions()[2].reason=="inconsistent_evidence_confidence");
        CHECK(g.decisions()[5].reason=="subject_ambiguous_alias");
        CHECK(g.decisions()[6].reason=="subject_unknown_alias");
        CHECK(g.decisions()[7].reason=="type_mismatch");
        CHECK(g.decisions()[8].reason=="unknown_relation");
        CHECK(g.decisions()[9].reason=="invalid_confidence");
        CHECK(g.decisions()[10].reason=="malformed_record");
        CHECK(g.edges().at({"p1","works_at","o1"}).evidence.size()==2);
        CHECK(g.path("p1","c1")->size()==2);
        CHECK(!g.path("p1","c1",90));
        CHECK(g.path("p1","p1")->empty());
        CHECK(!g.path("c1","p1"));
        auto c=input(
            "a\t1\tl1\tp1\tworks_at\to1\t90\n"
            "b\t1\tl2\tp1\tworks_at\to2\t70\n"
            "a\t1\tl3\to1\tlocated_in\tc1\t90\n"
            "a\t1\tl4\to2\tlocated_in\tc1\t90\n"
            "a\t1\tl5\tp1\tknows\tp2\t90\n"
            "a\t1\tl6\tp2\tknows\tp1\t90\n");
        CHECK(c.edges().at({"p1","works_at","o1"}).conflict);
        CHECK(c.edges().at({"p1","works_at","o2"}).conflict);
        CHECK(!c.edges().at({"o2","located_in","c1"}).conflict);
        CHECK(!c.path("p1","c1"));
        CHECK(c.path("p1","c1",0,true)->at(0).object=="o1");
        CHECK(!c.path("p1","c1",99,true));
        CHECK(!c.path("p1","o2",0,false));
        CHECK(c.path("p1","p2")->size()==1);
        CHECK(c.path("p2","p1")->size()==1);
        CHECK(json("a\"b\\c\n")=="\"a\\\"b\\\\c\\u000a\"");
        std::ostringstream out; c.write_dot(out); CHECK(out.str().find("color=red")!=std::string::npos);
        bool thrown=false; try{ c.path("Abe","p2"); }catch(const std::invalid_argument&){thrown=true;} CHECK(thrown);
        thrown=false;try{auto bad=input(std::string(16385,'a'));(void)bad;}catch(const std::runtime_error&){thrown=true;}CHECK(thrown);
        std::cout<<"All behavioral checks passed\n";return 0;
    } catch(const std::exception& ex){std::cerr<<ex.what()<<"\n";return 1;}
}
