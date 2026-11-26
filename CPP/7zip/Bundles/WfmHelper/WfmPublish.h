// Private publication helper. Include after platform-normalized dirfd calls.
#ifndef WFM_PUBLISH_H
#define WFM_PUBLISH_H
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>
#include "WfmPs5Fs.h"
static bool WfmSameEntryAt(int dir, const char *name, const struct stat &owned)
{
  struct stat now;
  return fstatat(dir, name, &now, AT_SYMLINK_NOFOLLOW) == 0 &&
      S_ISREG(now.st_mode) && now.st_dev == owned.st_dev &&
      now.st_ino == owned.st_ino;
}
static bool WfmPublishNoReplace(int dir, const char *temp, const char *name)
{
  if (linkat(dir, temp, dir, name, 0) == 0)
    return unlinkat(dir, temp, 0) == 0;
  if (errno != EOPNOTSUPP && errno != ENOSYS) return false;

  // PS5 BFS does not support hard links. Exclusively reserve the destination
  // before renaming, so existing files/symlinks and competing non-overwrite
  // extractors are rejected. Hold and recheck the reservation inode. As with
  // the rest of extraction, external deletion/replacement of destination
  // entries during the operation is unsupported (renameat has no NOREPLACE).
  const int reservation = openat(dir, name,
      O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0700);
  if (reservation < 0) return false;
  struct stat owned;
  if (fstat(reservation, &owned) != 0) { close(reservation); return false; }
  bool published = false;
  if (WfmSameEntryAt(dir, name, owned))
    published = renameat(dir, temp, dir, name) == 0;
  const int error = errno;
  if (!published && WfmSameEntryAt(dir, name, owned))
    (void)unlinkat(dir, name, 0);
  close(reservation);
  errno = error;
  return published;
}
#endif
