// One-shot diagnostic: only creates unique /data/wfm probe files, never reads
// the real game archive or changes/restarts the installed extraction helper.
#include "../CPP/7zip/Bundles/WfmHelper/WfmEngine.h"
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "ps5_probe_fixture.h"
static int logFd=-1;
static char root[160],source[192],destination[192];
static int completed,skipped;
static void logline(const char *fmt,...) {
 char b[768];va_list a;va_start(a,fmt);int n=vsnprintf(b,sizeof(b),fmt,a);va_end(a);
 if(n>0){if(n>=(int)sizeof(b))n=sizeof(b)-1;(void)write(logFd,b,n);(void)fsync(logFd);}
}
static void event(void *,const char *path,WfmEntryEvent e) {
 if(e==WFM_ENTRY_COMPLETED)++completed;
 if(e==WFM_ENTRY_SKIPPED)++skipped;
 logline("event=%d path=%s\n",(int)e,path);
}
static bool checkFile(const char *name,const char *pattern) {
 char path[256],data[16384];snprintf(path,sizeof(path),"%s/%s",destination,name);
 int fd=open(path,O_RDONLY|O_NOFOLLOW);if(fd<0)return false;
 ssize_t n=read(fd,data,sizeof(data));close(fd);size_t len=strlen(pattern);
 if(n!=(ssize_t)(len*1000))return false;
 for(size_t i=0;i<(size_t)n;++i)if(data[i]!=pattern[i%len])return false;
 return true;
}
static void *worker(void *) {
 WfmEngineOptions o={};WfmEngineDiagnostics d={};o.continueExtraction=true;o.numThreads=1;o.entryEvent=event;o.diagnostics=&d;
 char msg[256]={};
 for(int retry=0;retry<2;++retry) {
  completed=skipped=0;
  int r=WfmEngineExtractWithOptions(source,destination,"",false,NULL,&o,msg,sizeof(msg));
  logline("run=%d result=%d completed=%d skipped=%d source_hash_bytes=%llu output_hash_bytes=%llu message=%s\n",retry,r,completed,skipped,(unsigned long long)d.sourceHashBytes,(unsigned long long)d.outputHashBytes,msg);
  bool valid=checkFile("first.txt","first content")&&checkFile("second.txt","second content");
  logline("run=%d actual_output_content_valid=%d\n",retry,(int)valid);
  if(r||!valid||d.sourceHashBytes||completed!=(retry?0:2)||skipped!=(retry?2:0)||d.outputHashBytes!=(retry?27000:0)){logline("PROBE FAIL\n");return NULL;}
 }
 logline("PROBE PASS: fresh extraction and verified skip succeeded\n");return NULL;
}
int main() {
 char logpath[192];snprintf(logpath,sizeof(logpath),"/data/wfm/logs/engine-probe-log-%ld.txt",(long)getpid());
 logFd=open(logpath,O_WRONLY|O_CREAT|O_EXCL,0600);if(logFd<0)return 1;
 snprintf(root,sizeof(root),"/data/wfm/engine-probe-%ld",(long)getpid());
 if(mkdir(root,0700)){logline("mkdir failed errno=%d\n",errno);close(logFd);return 2;}
 snprintf(source,sizeof(source),"%s/tiny.7z",root);snprintf(destination,sizeof(destination),"%s/output",root);
 int fd=open(source,O_WRONLY|O_CREAT|O_EXCL,0600);if(fd<0){close(logFd);return 3;}
 ssize_t n=write(fd,fixture,sizeof(fixture));close(fd);if(n!=(ssize_t)sizeof(fixture)){close(logFd);return 4;}
 logline("Engine probe scope=%s synthetic_archive_bytes=%u\n",root,(unsigned)sizeof(fixture));
 pthread_t thread;int r=pthread_create(&thread,NULL,worker,NULL);logline("pthread_create=%d\n",r);
 if(!r)pthread_join(thread,NULL);
 close(logFd);return r?5:0;
}
