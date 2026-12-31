#pragma once
#include <cstring>
struct option { const char *name; int has_arg; int *flag; int val;};
static int optind=1; static char* optarg=nullptr;
static inline int getopt_long(int n,char**v,const char*opts,const option *,int*){
 if(optind>=n||v[optind][0]!='-')return -1;
 const char*s=v[optind++]; if(strlen(s)!=2)return '?';
 auto p=strchr(opts,s[1]);if(!p)return '?';
 if(p[1]==':'){if(optind>=n)return '?';optarg=v[optind++];}return s[1];
}
