// PoneglyphBrain - answers "how does this work" questions from Poneglyph's own documents (plain keyword scoring, no outside model).
#pragma once
#include <filesystem>
#include <string>
namespace pgbrain {
// Returns the best matching paragraph with its source file, or an empty string when nothing matches well enough.
std::string answerFromKnowledge(const std::string& question,const std::filesystem::path& knowledgeDir);
}
