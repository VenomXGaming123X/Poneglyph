// Poneglyph - privacy sanitiser: removes personal and secret details from text before it is shared or learned from.
#pragma once
#include <string>
#include <vector>
namespace pg {
// Replaces local drive paths (keeping only the file name), user names, e-mail addresses, IP addresses,
// access tokens and "password = value" style secrets. extraNames (for example the Windows user and computer name) are removed too.
std::string sanitizeText(const std::string& in, const std::vector<std::string>& extraNames = std::vector<std::string>());
// True when the text looks like a recovery/secret phrase (a numbered 1-12 word list, or 12 plain words next to a phrase cue).
bool looksLikeSecretPhrase(const std::string& text);
}
