#pragma once
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>
#include <optional>
#include <iosfwd>

namespace onto {
struct Relation { std::string from, to; bool functional; };
struct Entity { std::string type, label; };
struct Evidence { std::string source, version, locator; int confidence; };
using Triple = std::tuple<std::string, std::string, std::string>;
struct Edge { std::vector<Evidence> evidence; bool conflict = false; };
struct Decision { std::size_t line; std::string status, reason; };
struct Step { std::string subject, relation, object; };
class Graph {
    std::map<std::string, Entity> entities_;
    std::set<std::string> types_;
    std::map<std::string, Relation> relations_;
    std::map<std::string, std::set<std::string>> aliases_;
    std::map<Triple, Edge> edges_;
    std::vector<Decision> decisions_;
    bool loaded_schema_ = false, loaded_entities_ = false, loaded_claims_ = false;
public:
    void schema(std::istream&);
    void entities(std::istream&);
    void claims(std::istream&);
    std::pair<std::string,std::string> resolve(const std::string&) const;
    std::optional<std::vector<Step>> path(const std::string&, const std::string&, int min_confidence = 0, bool include_conflicts = false) const;
    void write_json(std::ostream&) const;
    void write_dot(std::ostream&) const;
    const auto& edges() const { return edges_; }
    const auto& decisions() const { return decisions_; }
};
std::string json(const std::string&);
std::string normalize(std::string);
}
