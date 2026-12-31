#include <sys/resource.h>
extern "C" void gs_raise_main_stack(void) {
    rlimit r{}; if(getrlimit(RLIMIT_STACK,&r)) return;
    const rlim_t wanted = 64ULL*1024*1024;
    if(r.rlim_cur < wanted) { r.rlim_cur = r.rlim_max == RLIM_INFINITY ? wanted : (r.rlim_max < wanted ? r.rlim_max : wanted); setrlimit(RLIMIT_STACK,&r); }
}
