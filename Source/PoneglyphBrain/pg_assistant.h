// PoneglyphBrain - the Lounge assistant: exact tools, built-in knowledge, studied documents, and what the owner teaches it.
// Written from scratch for this project. No outside model, no network.
#pragma once
#include <string>
#include <vector>
namespace pgbrain {
struct ChatRequest {
    std::string prompt;
    int persona=0;              // 0 Poneglyph, 1 Sogeking, 2 both
    std::string context;        // "key=value" lines (game, exe, config, gamedir, theme), then optionally a line ---SCAN--- followed by the last Sogeking report
    std::string brainDir;
    bool learning=false;        // the owner's "Learning from my chats" switch
};
struct ChatReply { int code=0; std::string text; };   // code 1: Sogeking needs a fresh scan first (the caller runs it and asks again); code 2: nothing local could answer
ChatReply chat(const ChatRequest& req);
// Studies the owner's own .txt/.md documents in the given folders (top level only), keeps useful passages for answering,
// tidies the teaching memory and writes a plain-text corpus for the practice network. Returns a plain-words report.
std::string study(const std::string& brainDir,const std::vector<std::string>& docDirs,int* chunksOut=nullptr);
}
