#pragma once
#include <process.h>
#include <io.h>
#include <cstdlib>
#include <cstdio>
#include <csignal>
using pid_t=int;
inline int getpagesize(){return 4096;}
#define SIGALRM SIGABRT
// Timeouts are enforced by Python, not by this port. Fail if explicitly requested.
inline int alarm(int){fputs("Use an external timeout on Windows\n",stderr);exit(2);}
