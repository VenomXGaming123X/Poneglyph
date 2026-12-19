// PoneglyphBrain - one governed training run: vocabulary, data, network, checkpoint with automatic rollback.
#pragma once
#include "pg_learner.h"
#include <filesystem>
#include <string>
namespace pgbrain {
struct TrainConfig { int vocabTarget=2048, dModel=96, layers=3, heads=4, ctx=64, steps=300, batch=4; float lr=2e-3f; unsigned long long seed=1; };
struct TrainOutcome { int code=0; std::string message; double valLoss=0; int version=0; int tokens=0; };   // code: 1 saved, 0 rolled back, -1 not allowed now, -2 no data, -3 error
// Only reads the owner's own text: files under corpusDir (docs, ini, source) plus the approved training_buffer.jsonl.
// Refuses to run while a game is open or the user is chatting (see canTrainNow).
TrainOutcome trainBrain(const std::filesystem::path& brainDir,const std::filesystem::path& corpusDir,const TrainConfig& cfg,const TrainState& state);
// Turns the buffered question/tool/answer lines into training text with persona control tokens.
std::string buildTrainingText(const std::filesystem::path& bufferFile);
}
