#include "../CPP/7zip/Bundles/WfmHelper/WfmEngine.h"
#include <sys/statvfs.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>

static unsigned long available = 10000;
static unsigned spaceChecks = 0;
extern "C" int wfm_test_fstatvfs(int, struct statvfs *space) {
  ++spaceChecks;
  memset(space, 0, sizeof(*space)); space->f_frsize = 1; space->f_bavail = available; return 0;
}
struct State { bool cancel; int completed; int skipped; };
static int canceled(void *p) { return ((State *)p)->cancel; }
static void event(void *p, const char *path, WfmEntryEvent e) {
  State *s = (State *)p;
  if (e == WFM_ENTRY_COMPLETED && !strcmp(path, "first.txt")) ++s->completed;
  if (e == WFM_ENTRY_STARTED && !strcmp(path, "second.txt") && s->completed) s->cancel = true;
  if (e == WFM_ENTRY_SKIPPED && !strcmp(path, "first.txt")) ++s->skipped;
}
static int extract(const char *src, const char *dst, bool cont, State &s, char *msg, bool overwrite = true) {
  WfmEngineCallbacks cb = {}; cb.context = &s; cb.isCanceled = canceled;
  WfmEngineOptions o = {}; o.continueExtraction = cont; o.entryContext = &s; o.entryEvent = event;
  return WfmEngineExtractWithOptions(src, dst, "", overwrite, &cb, &o, msg, 256);
}
int main(int argc, char **argv) {
  if (argc != 5) return 2;
  char msg[256] = {}; State s = {};
  if (!strcmp(argv[1], "duplicate")) {
    int mode = atoi(argv[4]);
    int r = extract(argv[2], argv[3], (mode & 1) != 0, s, msg, (mode & 2) != 0);
    printf("duplicate result=%d message=%s\n", r, msg);
    return r == WFM_ENGINE_UNSAFE_PATH || r == WFM_ENGINE_DATA_ERROR ? 0 : 1;
  }
  int r = extract(argv[2], argv[3], true, s, msg);
  printf("initial result=%d completed=%d\n", r, s.completed);
  if (r != WFM_ENGINE_CANCELED || s.completed != 1) return 1;
  s = {}; spaceChecks = 0; available = strtoul(argv[4], NULL, 10);
  r = extract(argv[2], argv[3], true, s, msg);
  printf("retry available=%lu result=%d skipped=%d message=%s\n", available, r, s.skipped, msg);
  if (r != (available >= 100 ? WFM_ENGINE_OK : WFM_ENGINE_NO_SPACE) || s.skipped != 1 || spaceChecks != 1) return 1;
  if (available >= 100) {
    s = {}; available = 0; spaceChecks = 0;
    r = extract(argv[2], argv[3], true, s, msg);
    printf("completed retry available=0 result=%d space checks=%u\n", r, spaceChecks);
    if (r != WFM_ENGINE_OK || spaceChecks != 0) return 1;
  }
  return 0;
}
