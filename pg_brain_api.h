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
PG_BRAIN_API int pgbrain_train_tokenizer(const char* corpusDir,const char* outFile,int vocabSize);
// Offers one verified question/answer pair to the governed learning buffer. Returns a Gate code (0 accepted, 1 quarantined, 2 secret, 3 empty, 4 not allowed, 5 write failed).
PG_BRAIN_API int pgbrain_submit(const char* prompt,const char* toolResult,const char* answer,int userEnabled,int brainConfirmed,const char* brainDir);
// One governed training run. Returns 1 saved a better checkpoint, 0 rolled back, -1 not allowed now, -2 not enough text, -3 error.
PG_BRAIN_API int pgbrain_train(const char* brainDir,const char* corpusDir,int steps,int gameRunning,int userChatting,int pcIdle,int ownerClickedTrain,double* outValLoss);
// Persona answers for the side-by-side chat. persona 0 = Poneglyph (how the app works, from its documents), 1 = Sogeking (checks on files). Returns bytes written.
PG_BRAIN_API int pgbrain_ask_persona(const char* prompt,int persona,const char* knowledgeDir,char* out,int capacity);
PG_BRAIN_API int pgbrain_inspect(const char* path,char* out,int capacity);      // Sogeking: what is in this attached file
PG_BRAIN_API int pgbrain_classify(const char* path,char* out,int capacity);     // Poneglyph: can this attached file be installed, and where
