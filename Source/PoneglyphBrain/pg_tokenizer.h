// PoneglyphBrain - from-scratch byte-pair tokenizer. Its vocabulary is learned only from text you give it.
#pragma once
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <utility>
#include <vector>
namespace pgbrain {
class Tokenizer {
public:
    Tokenizer();
    bool train(const std::string& corpus,int vocabSize);                 // learns merges (deterministic)
    std::vector<int> encode(const std::string& text) const;
    std::string decode(const std::vector<int>& ids) const;
    int vocabSize() const { return (int)vocab_.size(); }
    size_t mergeCount() const { return merges_.size(); }
    int specialId(const std::string& name) const;                        // -1 when unknown
    bool save(const std::filesystem::path& file) const;                  // atomic, SHA-256 verified on load
    bool load(const std::filesystem::path& file,std::string* error=nullptr);
private:
    void rebuild();
    void encodeChunk(const std::string& chunk,std::vector<int>& out) const;
    std::vector<std::string> specials_;
    std::vector<std::pair<int,int>> merges_;
    std::vector<std::string> vocab_;
    std::map<std::pair<int,int>,int> rank_;
    std::map<std::pair<int,int>,int> mergedId_;
};
}
