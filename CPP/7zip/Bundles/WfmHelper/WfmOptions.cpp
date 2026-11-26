#include "WfmOptions.h"
#include "WfmProtocol.h"
#include <stdlib.h>
#include <string.h>
#include "WfmThreads.h"
void WfmOptionsDefaults(WfmExtractOptions *o)
{
  const char *c = getenv("WFM_CONTINUE"), *t = getenv("WFM_THREADS");
  o->overwrite = false;
  o->continueExtraction = !c || strcmp(c, "0") != 0;
  char *end = NULL;
  unsigned long n = t ? strtoul(t, &end, 10) : 0;
  o->decoderThreads = t && end != t && !*end && n >= 1 && n <= 32 ? (unsigned)n : WfmDefaultThreads();
}
int WfmOptionsParse(const unsigned char *p, size_t size, WfmExtractOptions *o)
{
  while (size) {
    if (size < 8) return -1;
    unsigned id = WfmRead32(p), len = WfmRead32(p + 4);
    p += 8; size -= 8;
    if (len > size) return -1;
    if (id == 1 || id == 2) {
      if (len != 1 || p[0] > 1) return -1;
      if (id == 1) o->overwrite = p[0] != 0; else o->continueExtraction = p[0] != 0;
    } else if (id == 3) {
      if (len != 4) return -1;
      unsigned n = WfmRead32(p);
      if (n < 1 || n > 32) return -1;
      o->decoderThreads = n;
    }
    p += len; size -= len;
  }
  return 0;
}
