// PoneglyphBrain - the Lounge assistant: exact tools, built-in knowledge, studied documents, and what the owner teaches it.
// Written from scratch for this project. No outside model, no network.
#pragma once
#include <string>
#include <utility>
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
struct Passage { std::string title,text; std::string source; };
// Best matching notes for the local language model (built-in knowledge, taught facts, studied documents). minConf is lower than for direct answers.
std::vector<Passage> retrieve(const ChatRequest& req,int n,double minConf=0.12);
// Notes for mod making: the best matching knowledge for a query, with up to three evolved entries (what Evolve Brain learned) always included when they match.
// Each line is "- [built-in|evolved|taught|document] title: text". Empty when nothing matches. evolvedCount (optional) receives how many evolved lines were used.
std::string notesFor(const std::string& query,int persona,const std::string& brainDir,int* evolvedCount=nullptr);
// Short memory of the conversation (for the local model) and of the last answer (so "good" / "wrong" know what they refer to).
void noteTurn(const std::string& question,const std::string& answer);
std::vector<std::pair<std::string,std::string>> recentTurns(int n);
void noteLocalAnswer(const std::string& question,const std::string& answer);
// Share of the reply's meaningful words that also appear in the supporting text (0..1).
double supportCoverage(const std::string& reply,const std::string& support);
// The local language model (llama.cpp server running on this PC). These only build and check text: the app does the HTTP.
std::string localRequest(const ChatRequest& req);
bool localFinish(const std::string& question,const std::string& responseJson,std::string& text,bool& grounded);
// Evolve Brain: merge and de-duplicate what was learned and write pg_knowledge_evolved.inc (+ README) into outDir. Returns false (and says why in report) on failure.
bool evolve(const std::string& brainDir,const std::string& outDir,std::string& report);
// Evolution indicator: "key=value" lines (total, stage, vault, ranker, reasoning, wins), then ---TIP--- and the plain-text breakdown. Every figure comes from real files and the settings passed in.
// scanExe: read-only look at any Windows game program. Returns "ok=1\narch=x64|x86\nproxy=<dll>\n---REPORT---\n<text>" or "ok=0\nerror=...".
std::string scanExe(const std::string& pathUtf8);
std::string evolutionReport(const std::string& brainDir,int localInstalled,int helperMode,int localAnswers,int syncAgeDays);
}
