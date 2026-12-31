#pragma once
// Only local, uncompressed WCNF files are used by this Windows build.
#include <cstdio>
#include <io.h>
using gzFile = FILE*;
#define Z_NULL nullptr
inline gzFile gzopen(const char* path,const char*){return fopen(path,"rb");}
inline gzFile gzdopen(int fd,const char*){return _fdopen(fd,"rb");}
inline int gzread(gzFile f,void* p,unsigned size){return (int)fread(p,1,size,f);}
inline int gzclose(gzFile f){return fclose(f);}
