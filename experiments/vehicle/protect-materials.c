#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <stdarg.h>
#include <errno.h>
#include <unistd.h>
static int ends(const char* s,const char* e){size_t n=strlen(s),m=strlen(e);return n>=m&&!strcmp(s+n-m,e);}
static int covered(const char* s){
 return s&&(ends(s,"texmat.bin")||ends(s,"vehicles.bin")||ends(s,".texmat")||ends(s,".txm")||ends(s,".rgd"));
}
static int block(const char* s){
 if(!covered(s))return 0;
 (void)!write(2,"ASSET_WRITE_BLOCKED\n",20);
 errno=EROFS;return 1;
}
static int flagswrite(int flags){return (flags&O_ACCMODE)!=O_RDONLY||(flags&(O_CREAT|O_TRUNC))!=0;}
static int needsmode(int flags){return (flags&O_CREAT)||((flags&O_TMPFILE)==O_TMPFILE);}
#define OPEN_WRAPPER(F) int F(const char* s,int flags,...){ \
  int (*actual)(const char*,int,...)=dlsym(RTLD_NEXT,#F); \
  if(flagswrite(flags)&&block(s))return -1; \
  if(needsmode(flags)){va_list ap;va_start(ap,flags);int mode=va_arg(ap,int);va_end(ap);return actual(s,flags,mode);} \
  return actual(s,flags); }
#define OPENAT_WRAPPER(F) int F(int d,const char* s,int flags,...){ \
  int (*actual)(int,const char*,int,...)=dlsym(RTLD_NEXT,#F); \
  if(flagswrite(flags)&&block(s))return -1; \
  if(needsmode(flags)){va_list ap;va_start(ap,flags);int mode=va_arg(ap,int);va_end(ap);return actual(d,s,flags,mode);} \
  return actual(d,s,flags); }
#define FOPEN_WRAPPER(F) FILE* F(const char* s,const char* mode){ \
  FILE* (*actual)(const char*,const char*)=dlsym(RTLD_NEXT,#F); \
  if((strchr(mode,'w')||strchr(mode,'a')||strchr(mode,'+'))&&block(s))return NULL; \
  return actual(s,mode); }
OPEN_WRAPPER(open) OPEN_WRAPPER(open64)
OPENAT_WRAPPER(openat) OPENAT_WRAPPER(openat64)
FOPEN_WRAPPER(fopen) FOPEN_WRAPPER(fopen64)
int rename(const char* s,const char* t){int (*actual)(const char*,const char*)=dlsym(RTLD_NEXT,"rename");if(block(s)||block(t))return -1;return actual(s,t);}
int unlink(const char* s){int (*actual)(const char*)=dlsym(RTLD_NEXT,"unlink");if(block(s))return -1;return actual(s);}
