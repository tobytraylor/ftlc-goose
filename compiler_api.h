#pragma once
#include <chrono>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace ftlc_goose {
using Sources=std::map<std::string,std::string>;
// Opt-in research measurements; no change to source/cache semantics.
class StageTimer {
    const char* label_;
    bool enabled_;
    std::chrono::steady_clock::time_point start_;
public:
    explicit StageTimer(const char* label);
    ~StageTimer();
    StageTimer(const StageTimer&)=delete;
    StageTimer& operator=(const StageTimer&)=delete;
};
struct NativeInputs {
    std::vector<std::string> sources;
    std::vector<std::string> flags;
};
// All borrowed sources live through the call. Both functions are worker-only;
// RunWithOutput contains upstream process exits and global compiler state.
int EmitGoose(const std::filesystem::path& source,std::string& generated,
              const Sources& overlays={},bool check=false);
int CompileC(const std::string& name,const std::string& generated,
             const std::filesystem::path& candidate,const NativeInputs& native={});
int RunWithOutput(const std::filesystem::path& output,bool check,
                  const std::function<int(const std::filesystem::path&)>& job);
int StandaloneMain(int argc,char** argv);
}
