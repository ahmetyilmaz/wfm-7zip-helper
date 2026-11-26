// Normalize raw FreeBSD dirfd syscalls. SDK v0.50's libc.a stubs execute
// syscall; ret without checking carry: on error they return a positive errno
// as if it were a descriptor, and leave libc errno unchanged.
#ifndef WFM_PS5_FS_H
#define WFM_PS5_FS_H
#if defined(WFM_PLATFORM_PS5) || defined(WFM_PS5_FS_TEST)
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef WFM_PS5_FS_TEST
// FreeBSD syscall IDs; the native regression backend simulates carry + errno.
enum { WFM_SYS_fstatat = 493, WFM_SYS_mkdirat = 496,
  WFM_SYS_openat = 499, WFM_SYS_linkat = 495,
  WFM_SYS_renameat = 501, WFM_SYS_unlinkat = 503 };
long WfmPs5FsRaw(long number, long a1, long a2, long a3, long a4,
    long a5, long a6, unsigned char &failed);
#else
#include <sys/syscall.h>
enum { WFM_SYS_fstatat = SYS_fstatat, WFM_SYS_mkdirat = SYS_mkdirat,
  WFM_SYS_openat = SYS_openat, WFM_SYS_linkat = SYS_linkat,
  WFM_SYS_renameat = SYS_renameat, WFM_SYS_unlinkat = SYS_unlinkat };
static inline long WfmPs5FsRaw(long number, long a1, long a2, long a3,
    long a4, long a5, long a6, unsigned char &failed)
{
  register long r10 __asm__("r10") = a4;
  register long r8 __asm__("r8") = a5;
  register long r9 __asm__("r9") = a6;
  __asm__ volatile ("syscall\n\tsetc %1"
      : "+a"(number), "=qm"(failed)
      : "D"(a1), "S"(a2), "d"(a3), "r"(r10), "r"(r8), "r"(r9)
      : "rcx", "r11", "memory", "cc");
  return number;
}
#endif
static inline long WfmPs5FsCall(long number, long a1, long a2, long a3 = 0,
    long a4 = 0, long a5 = 0, long a6 = 0)
{
  unsigned char failed;
  const long result = WfmPs5FsRaw(number, a1, a2, a3, a4, a5, a6, failed);
  if (failed) { errno = (int)result; return -1; }
  return result;
}
static inline int WfmPs5OpenAt(int dir, const char *path, int flags, mode_t mode = 0)
  { return (int)WfmPs5FsCall(WFM_SYS_openat, dir, (long)path, flags, mode); }
static inline int WfmPs5FstatAt(int dir, const char *path, struct stat *st, int flags)
  { return (int)WfmPs5FsCall(WFM_SYS_fstatat, dir, (long)path, (long)st, flags); }
static inline int WfmPs5MkdirAt(int dir, const char *path, mode_t mode)
  { return (int)WfmPs5FsCall(WFM_SYS_mkdirat, dir, (long)path, mode); }
static inline int WfmPs5LinkAt(int from, const char *src, int to, const char *dst, int flags)
  { return (int)WfmPs5FsCall(WFM_SYS_linkat, from, (long)src, to, (long)dst, flags); }
static inline int WfmPs5RenameAt(int from, const char *src, int to, const char *dst)
  { return (int)WfmPs5FsCall(WFM_SYS_renameat, from, (long)src, to, (long)dst); }
static inline int WfmPs5UnlinkAt(int dir, const char *path, int flags)
  { return (int)WfmPs5FsCall(WFM_SYS_unlinkat, dir, (long)path, flags); }
#define openat WfmPs5OpenAt
#define fstatat WfmPs5FstatAt
#define mkdirat WfmPs5MkdirAt
#define linkat WfmPs5LinkAt
#define renameat WfmPs5RenameAt
#define unlinkat WfmPs5UnlinkAt
#endif
#endif
