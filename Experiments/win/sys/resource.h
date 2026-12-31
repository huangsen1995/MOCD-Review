#pragma once
#include <sys/time.h>
struct rusage {timeval ru_utime;};
#define RUSAGE_SELF 0
inline int getrusage(int,rusage* r){auto t=clock();r->ru_utime.tv_sec=long(t/CLOCKS_PER_SEC);r->ru_utime.tv_usec=long((t%CLOCKS_PER_SEC)*(1000000./CLOCKS_PER_SEC));return 0;}
