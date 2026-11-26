#ifndef WFM_THREADS_H
#define WFM_THREADS_H
#include <unistd.h>
// C/MtDec.h MTDEC_THREADS_MAX: shared LZMA2/XZ decoder ceiling.
static inline unsigned WfmDefaultThreads() {
  long n = sysconf(_SC_NPROCESSORS_ONLN);
  return n < 1 ? 1 : n > 32 ? 32 : (unsigned)n;
}
#endif
