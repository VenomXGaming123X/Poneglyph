// PoneglyphBrain - governed learning buffer, privacy gate, training gate and checkpoint store with automatic rollback.
#pragma once
#include <filesystem>
#include <string>
#include <vector>
namespace pgbrain {
struct Sample { std::string prompt, toolResult, answer; };
struct ObserverPolicy { bool userEnabled=false; bool brainConfirmed=false; };      // both must be true before anything is recorded
enum class Gate { Accepted, Quarantined, RejectedSecret, RejectedEmpty, NotAllowed, WriteFailed };
const char* gateName(Gate g);
class Learner {
public:
    explicit Learner(const std::filesystem::path& brainDir);
    // sanitise -> secret-phrase check -> five-domain filter -> buffer (Tier 1) or quarantine (Tier 2, waits for the Owner)
    Gate submit(const Sample& s,const ObserverPolicy& policy,const std::vector<std::string>& extraNames=std::vector<std::string>());
    size_t bufferedCount() const;
    size_t quarantinedCount() const;
private:
    std::filesystem::path dir_;
};
struct TrainState { bool gameRunning=false, userChatting=false, pcIdle=false, ownerClickedTrain=false; };
// Training never runs while a game is open or while the user is chatting; it needs an idle PC or the Owner's click.
bool canTrainNow(const TrainState& st);
struct CommitResult { bool saved=false; int version=0; std::string message; };
class CheckpointStore {
public:
    explicit CheckpointStore(const std::filesystem::path& dir,double tolerance=0.0):dir_(dir),tol_(tolerance){}
    CommitResult commit(const std::string& blob,double validationLoss);         // rolls back (does not save) when the loss got worse
    int bestVersion() const;                                                    // 0 when none
    bool loadBest(std::string& blob) const;
private:
    struct Entry { int version; double loss; };
    std::vector<Entry> readRegistry() const;
    std::filesystem::path dir_; double tol_;
};
}
