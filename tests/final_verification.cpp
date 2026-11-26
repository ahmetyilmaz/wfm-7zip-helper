// Output verification is for remnants only, never a fresh-output reread.
#include "../CPP/7zip/Bundles/WfmHelper/WfmEngine.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
struct State { const char *mode; bool cancel; int verified; int failed; int skipped; };
static int canceled(void *p) { return ((State*)p)->cancel; }
static void event(void *p,const char *,WfmEntryEvent e) {
 State &s=*(State*)p;
 if(e==WFM_ENTRY_VERIFY_STARTED && !strcmp(s.mode,"cancel"))s.cancel=true;
 if(e==WFM_ENTRY_VERIFIED)++s.verified;
 if(e==WFM_ENTRY_VERIFY_FAILED)++s.failed;
 if(e==WFM_ENTRY_SKIPPED)++s.skipped;
}
int main(int argc,char **argv){
 if(argc!=6)return 2;
 State s={"none",false,0,0,0};
 WfmEngineCallbacks cb={};cb.context=&s;cb.isCanceled=canceled;
 WfmEngineDiagnostics d={};
 WfmEngineOptions o={};o.diagnostics=&d;o.continueExtraction=argv[4][0]=='1';o.entryContext=&s;o.entryEvent=event;
 char msg[256]={};
 const bool retry=argv[5][0]=='1';
 std::string first=std::string(argv[2])+"/first.txt",second=std::string(argv[2])+"/second.txt";
 if(retry) {
  if(WfmEngineExtractWithOptions(argv[1],argv[2],"",false,&cb,&o,msg,sizeof(msg)))return 3;
  if(d.sourceHashBytes || d.outputHashBytes || s.verified)return 4;
 }
 s.mode=argv[3];s.verified=s.failed=s.skipped=0;
 if(!strcmp(s.mode,"missing") && unlink(first.c_str()))return 5;
 if(!strcmp(s.mode,"tamper")) {int fd=open(first.c_str(),O_WRONLY);if(fd<0 || write(fd,"X",1)!=1 || close(fd))return 6;}
 struct stat before={};if(retry && stat(second.c_str(),&before))return 7;
 int r=WfmEngineExtractWithOptions(argv[1],argv[2],"",false,&cb,&o,msg,sizeof(msg));
 printf("mode=%s continue=%d retry=%d result=%d verified=%d skipped=%d source-hash=%llu output-reread=%llu message=%s\n",s.mode,o.continueExtraction,retry,r,s.verified,s.skipped,(unsigned long long)d.sourceHashBytes,(unsigned long long)d.outputHashBytes,msg);
 if(d.sourceHashBytes)return 8;
 if(!strcmp(s.mode,"tamper"))return r==WFM_ENGINE_OVERWRITE_REQUIRED && s.failed==1?0:1;
 if(!strcmp(s.mode,"cancel"))return r==WFM_ENGINE_CANCELED?0:1;
 if(r!=WFM_ENGINE_OK)return 9;
 if(!retry)return !s.verified && !d.outputHashBytes?0:1;
 struct stat after={},f={};if(stat(second.c_str(),&after) || stat(first.c_str(),&f))return 10;
 if(before.st_ino!=after.st_ino || before.st_mtime!=after.st_mtime)return 11;
 const bool missing=!strcmp(s.mode,"missing");
 const uint64_t expected=(uint64_t)after.st_size+(missing?0:(uint64_t)f.st_size);
 return d.outputHashBytes==expected && s.verified==(missing?1:2) && s.skipped==s.verified?0:1;
}
