// PoneglyphBrain - read-only inspection of a file the user attaches to the chat (any type). Never opens, runs or installs anything.
#pragma once
#include <filesystem>
#include <string>
namespace pgbrain {
std::string inspectAttachment(const std::filesystem::path& file);     // size, SHA-256, type-specific facts, privacy-filtered preview
std::string poneglyphView(const std::filesystem::path& file);         // can it be installed, and where would it go
}
