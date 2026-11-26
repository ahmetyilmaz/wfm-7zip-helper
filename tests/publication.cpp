// Publication fallback must reject existing targets and clean failed reservations.
#define WFM_PS5_FS_TEST 1
#include "../CPP/7zip/Bundles/WfmHelper/WfmPublish.h"
#include <cstdlib>
#include <cstring>
extern void WfmPs5FsFailNextRename();
static bool put(int dir,const char *name,const char *data) {
 int fd=openat(dir,name,O_WRONLY|O_CREAT|O_EXCL,0600);if(fd<0)return false;
 bool ok=write(fd,data,strlen(data))==(ssize_t)strlen(data);close(fd);return ok;
}
static bool contents(int dir,const char *name,const char *data) {
 int fd=openat(dir,name,O_RDONLY|O_NOFOLLOW);if(fd<0)return false;
 char b[128];ssize_t n=read(fd,b,sizeof(b));close(fd);
 return n==(ssize_t)strlen(data)&&!memcmp(b,data,(size_t)n);
}
int main() {
 char path[4096];const char *tmp=getenv("TMPDIR");if(!tmp)return 2;
 snprintf(path,sizeof(path),"%s/wfm-publication-XXXXXX",tmp);if(!mkdtemp(path))return 3;
 int dir=open(path,O_RDONLY|O_DIRECTORY|O_NOFOLLOW);if(dir<0)return 4;
 if(!put(dir,"incoming","fresh")||!put(dir,"keep","original"))return 5;
 if(WfmPublishNoReplace(dir,"incoming","keep")||!contents(dir,"keep","original")||!contents(dir,"incoming","fresh"))return 6;
 if(symlinkat("keep",dir,"symlink"))return 7;
 if(WfmPublishNoReplace(dir,"incoming","symlink")||!contents(dir,"keep","original"))return 8;
 if(!WfmPublishNoReplace(dir,"incoming","published")||!contents(dir,"published","fresh"))return 9;
 if(!put(dir,"pending","pending contents"))return 10;
 WfmPs5FsFailNextRename();
 if(WfmPublishNoReplace(dir,"pending","failed"))return 11;
 struct stat st;if(!fstatat(dir,"failed",&st,AT_SYMLINK_NOFOLLOW)||!contents(dir,"pending","pending contents"))return 12;
 printf("Publication fallback passed: existing file/symlink preserved, successful rename, failed reservation removed; %s\n",path);
 close(dir);return 0;
}
