// Native filesystem backend with the PS5 SDK raw-error ABI: error return is
// positive errno + carry; errno itself is deliberately unchanged.
#define WFM_PS5_FS_TEST 1
#include "../CPP/7zip/Bundles/WfmHelper/WfmPs5Fs.h"
#undef openat
#undef fstatat
#undef mkdirat
#undef linkat
#undef renameat
#undef unlinkat
#include <cstdarg>
#include <cstdio>
static unsigned failures;
static bool failRename;
void WfmPs5FsFailNextRename() { failRename=true; }
long WfmPs5FsRaw(long number, long a1, long a2, long a3, long a4,
    long a5, long, unsigned char &failed)
{
  const int saved = errno;
  long r;
  switch(number) {
    case WFM_SYS_openat: r=openat((int)a1,(const char*)a2,(int)a3,(mode_t)a4); break;
    case WFM_SYS_fstatat: r=fstatat((int)a1,(const char*)a2,(struct stat*)a3,(int)a4); break;
    case WFM_SYS_mkdirat: r=mkdirat((int)a1,(const char*)a2,(mode_t)a3); break;
    // PS5 BFS rejects hard links even when ordinary file I/O succeeds.
    case WFM_SYS_linkat: (void)a5; r=-1; errno=EOPNOTSUPP; break;
    case WFM_SYS_renameat:
      if(failRename) {failRename=false; r=-1; errno=EIO;}
      else r=renameat((int)a1,(const char*)a2,(int)a3,(const char*)a4);
      break;
    case WFM_SYS_unlinkat: r=unlinkat((int)a1,(const char*)a2,(int)a3); break;
    default: r=-1; errno=EINVAL;
  }
  failed = r < 0;
  if(failed) { r=errno; ++failures; }
  errno=saved;
  return r;
}
// Used only for the RED build of the uncorrected engine: simulate SDK openat.
extern "C" int WfmSdkOpenAt(int dir, const char *path, int flags, ...)
{
  mode_t mode=0;
  if(flags&O_CREAT) { va_list args; va_start(args,flags); mode=(mode_t)va_arg(args,int); va_end(args); }
  unsigned char failed;
  return (int)WfmPs5FsRaw(WFM_SYS_openat,dir,(long)path,flags,mode,0,0,failed);
}
struct Report {
  ~Report() { fprintf(stdout,"PS5 raw filesystem errors exercised: %u\n",failures); }
} report;
