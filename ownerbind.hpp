// Poneglyph - owner binding: a 12-word secret phrase is turned into a salted, slow one-way check value.
// The phrase itself is never stored, logged or shown; only the check value is kept.
#pragma once
#include <string>
#include <vector>
namespace pg {
bool phraseWordsValid(const std::vector<std::string>& words,std::string* why=nullptr);              // exactly 12 words, 3-12 letters a-z each (after trimming and lower-casing)
std::vector<std::string> normalizePhrase(const std::vector<std::string>& words);
std::string makeOwnerBinding(const std::vector<std::string>& words,const std::string& salt,int iterations=60000);   // record: PGBIND1:<iterations>:<salt hex>:<check hex>
bool checkOwnerBinding(const std::string& record,const std::vector<std::string>& words);           // constant-time comparison
}
