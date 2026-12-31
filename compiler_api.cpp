// Shared compiler core. Gandr links this object instead of copying the driver.
#include "compiler_api.h"
#include "stdlib_data.h"
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

int goose_entry(int,char**);
extern "C" int ftlc_memory_entry(int,char**,const char*,const char*,std::size_t);
namespace goose { void ConfigureEmbedded(std::function<const std::string*(const std::string&)> provider,std::string* output); }
namespace fs=std::filesystem;
namespace ftlc_goose {
StageTimer::StageTimer(const char* label):label_(label),enabled_(false) {
    const char* flag=std::getenv("GOOSE_BUILD_TIMINGS");
    enabled_=flag && std::strcmp(flag,"1")==0;
    if(enabled_)start_=std::chrono::steady_clock::now();
}
StageTimer::~StageTimer() {
    if(enabled_)std::fprintf(stderr,"{\"stage\":\"%s\",\"seconds\":%.9f}\n",label_,
        std::chrono::duration<double>(std::chrono::steady_clock::now()-start_).count());
}
static int Invoke(int (*entry)(int,char**),std::vector<std::string>& words) {
    std::vector<char*> args;
    for(auto& w:words)args.push_back(w.data());
    args.push_back(nullptr);return entry(int(words.size()),args.data());
}
int EmitGoose(const fs::path& source,std::string& generated,const Sources& overlays,bool check) {
    StageTimer timer("goose");
    std::map<std::string,std::string> loaded;
    const std::string prefix="/__ftlc_goose_builtin__/stdlib/";
    generated.clear();
    goose::ConfigureEmbedded([&](const std::string& path)->const std::string* {
        if(auto f=overlays.find(path);f!=overlays.end())return &f->second;
        if(!path.starts_with(prefix))return nullptr;
        if(auto f=loaded.find(path);f!=loaded.end())return &f->second;
        auto name=path.substr(prefix.size());
        for(const auto& file:embedded_stdlib)
            if(name==file.name)return &loaded.emplace(path,std::string(file.data,file.size)).first->second;
        return nullptr;
    },&generated);
    std::vector<std::string> words={"ftlc-goose-frontend"};
    if(check)words.push_back("check");
    words.insert(words.end(),{"--offline","--debug","--stdlib",prefix});
    if(!check)words.insert(words.end(),{"--standalone","-o",source.string()+".generated.c"});
    words.push_back(source.string());
    int status=Invoke(goose_entry,words);
    goose::ConfigureEmbedded({},nullptr);
    if(!status&&!check&&generated.empty()) {std::fprintf(stderr,"frontend produced no C source\n");return 125;}
    if(!status&&!check&&std::getenv("FTLC_GOOSE_TRACE"))
        std::fprintf(stderr,"ftlc-goose: memory handoff, %zu C bytes, %zu builtin modules, one worker\n",generated.size(),loaded.size());
    return status;
}
int CompileC(const std::string& name,const std::string& generated,const fs::path& candidate,const NativeInputs& native) {
    StageTimer timer("native");
    // Respect explicit FTLC_CACHE / FTLC_NOCACHE settings; caching stays opt-in.
    std::vector<std::string> words={"ftlc-goose-backend","-O3","-march=x86-64"};
    words.insert(words.end(),native.flags.begin(),native.flags.end());
    words.push_back(name);words.insert(words.end(),native.sources.begin(),native.sources.end());
    words.insert(words.end(),{"-o",candidate.string()});
    std::vector<char*> args;
    for(auto& word:words)args.push_back(word.data());
    args.push_back(nullptr);
    return ftlc_memory_entry(int(words.size()),args.data(),name.c_str(),generated.data(),generated.size());
}
int RunWithOutput(const fs::path& output,bool check,const std::function<int(const fs::path&)>& job) {
    fs::path candidate;
    if(!check) {
        std::string pattern=output.string()+".candidate-XXXXXX";
        int fd=mkstemp(pattern.data());
        if(fd<0){std::perror("cannot create output candidate");return 125;}
        if(fchmod(fd,0700)){close(fd);unlink(pattern.c_str());return 125;}
        close(fd);candidate=pattern;
    }
    std::fflush(nullptr);auto child=fork();
    if(child<0){if(!candidate.empty())fs::remove(candidate);std::perror("fork");return 125;}
    if(child==0){int status=job(candidate);std::fflush(nullptr);_exit(status);}
    int wait=0;
    while(waitpid(child,&wait,0)<0)if(errno!=EINTR){if(!candidate.empty())fs::remove(candidate);std::perror("waitpid");return 125;}
    int status=WIFEXITED(wait)?WEXITSTATUS(wait):(WIFSIGNALED(wait)?128+WTERMSIG(wait):125);
    if(status||check){if(!candidate.empty())fs::remove(candidate);return status;}
    std::error_code error;fs::rename(candidate,output,error);
    if(error){fs::remove(candidate);std::fprintf(stderr,"cannot publish output: %s\n",error.message().c_str());return 125;}
    return 0;
}
int StandaloneMain(int argc,char** argv) {
    if(argc==2&&!std::strcmp(argv[1],"--version")){std::puts("ftlc-goose research: Goose v2026.6 + FTLC 0.5.3, memory handoff (Linux x86-64)");return 0;}
    if(argc<3||(std::strcmp(argv[1],"build")&&std::strcmp(argv[1],"check"))){std::fprintf(stderr,"usage: ftlc-goose build SOURCE.goose [-o OUTPUT]\n       ftlc-goose check SOURCE.goose\n");return 2;}
    bool check=!std::strcmp(argv[1],"check");
    if((check&&argc!=3)||(!check&&argc!=3&&!(argc==5&&!std::strcmp(argv[3],"-o")))){std::fprintf(stderr,"invalid prototype arguments\n");return 2;}
    std::error_code error;auto source=fs::absolute(argv[2],error);
    if(error||!fs::is_regular_file(source)||source.extension()!=".goose"){std::fprintf(stderr,"source must be an existing .goose file\n");return 2;}
    auto output=argc==5?fs::absolute(argv[4],error):fs::path(source).replace_extension();
    if(error||source.lexically_normal()==output.lexically_normal()||fs::is_directory(output)){std::fprintf(stderr,"invalid output path\n");return 2;}
    return RunWithOutput(output,check,[&](const fs::path& candidate){std::string generated;int status=EmitGoose(source,generated,{},check);return status||check?status:CompileC(source.string()+".generated.c",generated,candidate);});
}
}
