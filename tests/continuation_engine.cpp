#include "../CPP/7zip/Bundles/WfmHelper/WfmEngine.h"
#include <cstdio>
#include <cstring>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <dirent.h>
struct State { bool cancel; int completed; int skipped; unsigned threads; const char *source; const char *replacement; bool mutate; };
static int canceled(void *p) { return ((State *)p)->cancel; }
static void event(void *p, const char *path, WfmEntryEvent e) {
  State *s = (State *)p;
  if (e == WFM_ENTRY_COMPLETED && !strcmp(path, "first.txt")) {
    ++s->completed;
    if (s->replacement && rename(s->replacement, s->source)) s->cancel = true;
    if (s->mutate) { int fd = open(s->source, O_WRONLY); if (fd >= 0) { char byte = 0; (void)pwrite(fd, &byte, 1, 0); close(fd); } }
  }
  if (e == WFM_ENTRY_STARTED && !strcmp(path, "second.txt") && s->completed && !s->source) s->cancel = true;
  if (e == WFM_ENTRY_SKIPPED && !strcmp(path, "first.txt")) ++s->skipped;
}
static int run(const char *src, const char *dst, State &s, char *msg) {
  WfmEngineCallbacks cb = {}; cb.context = &s; cb.isCanceled = canceled;
  WfmEngineDiagnostics stats = {}; WfmEngineOptions o = {}; o.diagnostics = &stats; o.numThreads = s.threads; o.continueExtraction = true; o.entryContext = &s; o.entryEvent = event;
  int result = WfmEngineExtractWithOptions(src, dst, "", true, &cb, &o, msg, 256);
  struct stat st; if (stat(src, &st)) return -1;
  printf("source hash bytes=%llu expected=0 archive-size=%llu output reread bytes=%llu\n", (unsigned long long)stats.sourceHashBytes, (unsigned long long)st.st_size, (unsigned long long)stats.outputHashBytes);
  if (stats.sourceHashBytes != 0) return -1;
  return result;
}
int main(int argc, char **argv) {
  if (argc != 4 && argc != 5) return 2;
  char msg[256] = {}; State s = {}; s.threads = argv[3][0] - '0';
  if (argc == 5) { s.source = argv[1]; if (!strcmp(argv[4], "mutate")) s.mutate = true; else s.replacement = argv[4]; }
  int r = run(argv[1], argv[2], s, msg);
  printf("first result=%d completed=%d message=%s\n", r, s.completed, msg);
  if (argc == 5) {
    if (s.mutate) return r == WFM_ENGINE_IO_ERROR && s.completed == 1 ? 0 : 1;
    return (r == WFM_ENGINE_OK || r == WFM_ENGINE_IO_ERROR) && s.completed == 1 ? 0 : 1;
  }
  if (r != WFM_ENGINE_CANCELED || s.completed != 1) return 1;
  char first[4096], second[4096]; snprintf(first,sizeof(first),"%s/first.txt",argv[2]); snprintf(second,sizeof(second),"%s/second.txt",argv[2]);
  if (access(first,F_OK) || !access(second,F_OK)) return 1;
  DIR *dir = opendir(argv[2]); if (!dir) return 1;
  struct dirent *entry;
  while ((entry = readdir(dir)) != NULL)
    if (!strncmp(entry->d_name, ".wfm-part-", 10)) { closedir(dir); return 1; }
  closedir(dir);
  s = {}; s.threads = argv[3][0] - '0'; r = run(argv[1], argv[2], s, msg);
  printf("retry result=%d skipped=%d message=%s\n", r, s.skipped, msg);
  if (r != WFM_ENGINE_OK || s.skipped != 1 || access(second,F_OK)) return 1;
  int fd = open(first,O_WRONLY); if (fd < 0 || write(fd,"X",1) != 1 || close(fd)) return 1;
  s = {}; s.threads = argv[3][0] - '0'; r = run(argv[1], argv[2], s, msg);
  printf("modified result=%d message=%s\n", r, msg);
  return r != WFM_ENGINE_OVERWRITE_REQUIRED ? 1 : 0;
}
