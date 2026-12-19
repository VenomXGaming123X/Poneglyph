// PoneglyphBrain - plain C interface. Built into PoneglyphManager (idle code, no threads, no memory until the Developers Lounge is used); PoneglyphEngine never links it.
#pragma once
#ifdef _WIN32
  #if defined(PG_BRAIN_EXPORTS)
    #define PG_BRAIN_API extern "C" __declspec(dllexport)
  #elif defined(PG_BRAIN_STATIC)
    #define PG_BRAIN_API extern "C"
  #else
    #define PG_BRAIN_API extern "C" __declspec(dllimport)
  #endif
#else
  #define PG_BRAIN_API extern "C"
#endif
PG_BRAIN_API const char* pgbrain_version(void);
// Answers from verified tools first. Returns the number of bytes written to out (0 when the brain has nothing verified to say).
PG_BRAIN_API int pgbrain_ask(const char* prompt,char* out,int capacity);
// Learns a vocabulary from every text file under corpusDir and saves it (SHA-256 protected). Returns the vocabulary size, or 0 on failure.
// The Lounge chat. persona: 0 Poneglyph, 1 Sogeking, 2 both. context: key=value lines (game, exe, config, gamedir) then optionally "---SCAN---" and the last Sogeking report.
// Returns the answer length (text in out), or -1 on error. Sets *needScan to 1 when Sogeking must run a fresh scan first (then out is empty), or to 2 when nothing local could answer (out holds the honest "I do not know" text).
PG_BRAIN_API int pgbrain_chat(const char* prompt,int persona,const char* context,const char* brainDir,int learningOn,char* out,int capacity,int* needScan);
// Studies .txt/.md documents in the folders (separated by '|'), tidies the memory, writes a plain-words report into out. Returns the number of passages kept.
// pgbrain_evolve: writes pg_knowledge_evolved.inc + EVOLVED_README.txt into outDir from everything learned. Returns 1 on success, 0 on failure; the plain-words report goes to out.
PG_BRAIN_API int pgbrain_evolve(const char* brainDir,const char* outDir,char* out,int capacity);
// pgbrain_evolution: the live Brain evolution figures and tooltip text (see pgbrain::evolutionReport). Returns the text length, or -1 on error.
// pgbrain_scan_exe: universal game .exe scan (see pgbrain::scanExe). Returns the text length, or -1 on error.
// pgbrain_notes: the best matching notes for a mod question (built-in, taught, studied and what Evolve Brain learned), one "- [kind] title: text" line each. Returns the text length (0 if nothing matches), or -1 on error. *evolved receives how many evolved lines are included.
PG_BRAIN_API int pgbrain_notes(const char* query,int persona,const char* brainDir,char* out,int capacity,int* evolved);
PG_BRAIN_API int pgbrain_inspect(const char* path,char* out,int capacity);      // Sogeking: read-only facts about an attached file (size, SHA-256, type details, privacy-filtered preview)
PG_BRAIN_API int pgbrain_classify(const char* path,char* out,int capacity);     // Poneglyph: could this file be installed, and where would it go (nothing is installed)
PG_BRAIN_API int pgbrain_scan_exe(const char* exePathUtf8,char* out,int capacity);
PG_BRAIN_API int pgbrain_evolution(const char* brainDir,int localInstalled,int helperMode,int localAnswers,int syncAgeDays,char* out,int capacity);
PG_BRAIN_API int pgbrain_study(const char* brainDir,const char* docDirs,char* out,int capacity);
// Local language model helpers (the app runs the llama.cpp server and does the HTTP; these only build and check the text).
// pgbrain_local_request: builds the JSON body for /v1/chat/completions from the question, the best matching notes and the recent chat. Returns its length.
PG_BRAIN_API int pgbrain_local_request(const char* question,int persona,const char* context,const char* brainDir,char* out,int capacity);
// pgbrain_local_finish: reads the server's JSON reply, rejects replies that claim actions, cuts length, checks support in the notes (*grounded) and remembers it so "good" can keep it. Returns text length, or -1 if unusable.
PG_BRAIN_API int pgbrain_local_finish(const char* question,const char* responseJson,char* out,int capacity,int* grounded);
// pgbrain_note_turn: tells the Brain what was just said so the local model can follow the conversation.
PG_BRAIN_API void pgbrain_note_turn(const char* question,const char* answer);
PG_BRAIN_API int pgbrain_train_tokenizer(const char* corpusDir,const char* outFile,int vocabSize);
// Offers one verified question/answer pair to the governed learning buffer. Returns a Gate code (0 accepted, 1 quarantined, 2 secret, 3 empty, 4 not allowed, 5 write failed).
PG_BRAIN_API int pgbrain_submit(const char* prompt,const char* toolResult,const char* answer,int userEnabled,int brainConfirmed,const char* brainDir);
// One governed training run. Returns 1 saved a better checkpoint, 0 rolled back, -1 not allowed now, -2 not enough text, -3 error.
PG_BRAIN_API int pgbrain_train(const char* brainDir,const char* corpusDir,int steps,int gameRunning,int userChatting,int pcIdle,int ownerClickedTrain,double* outValLoss);
