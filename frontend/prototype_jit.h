#pragma once
namespace goose {
struct TCCState {};
inline string JitLibPath(const string&) { return ""; }
inline TCCState *CompileJit(const string&,const string&,const vector<pair<string,const void*>>&,bool) {
    throw CompileError{"in-process run is outside this native-output prototype"};
}
inline int RunJit(TCCState*,const string&,const vector<string>&) {
    throw CompileError{"in-process run is outside this native-output prototype"};
}
}
