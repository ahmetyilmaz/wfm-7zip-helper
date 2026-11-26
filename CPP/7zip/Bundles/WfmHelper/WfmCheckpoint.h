// Private, bounded continuation journal. Included after dirfd helpers.
#if __has_include("../../../../../C/Sha256.h")
#include "../../../../../C/Sha256.h"
#else
#include "../../../../C/Sha256.h"
#endif
#include <sys/file.h>
#include <map>
#include <string>
#include <memory>

class WfmCheckpoint {
  int _dir, _journal, _root, _source, _recordsFd;
  struct stat _sourceStat;
  size_t _journalBytes, _recordCount;
  std::string _identity;
  std::map<std::string, std::string> _records;
  std::set<std::string> _completed;
  const WfmEngineCallbacks *_callbacks;
  WfmEngineDiagnostics *_diagnostics;
  static std::string Hex(const Byte *p, size_t n) {
    static const char h[] = "0123456789abcdef"; std::string s;
    for (size_t i=0;i<n;++i) { s += h[p[i]>>4]; s += h[p[i]&15]; } return s;
  }
  static bool SameStat(const struct stat &a, const struct stat &b) {
    return a.st_dev == b.st_dev && a.st_ino == b.st_ino && a.st_size == b.st_size &&
      a.st_mtime == b.st_mtime && a.st_ctime == b.st_ctime &&
#ifdef __APPLE__
      a.st_mtimespec.tv_nsec == b.st_mtimespec.tv_nsec && a.st_ctimespec.tv_nsec == b.st_ctimespec.tv_nsec;
#else
      a.st_mtim.tv_nsec == b.st_mtim.tv_nsec && a.st_ctim.tv_nsec == b.st_ctim.tv_nsec;
#endif
  }
  bool Hash(int fd, std::string &out) {
    struct stat before, after; if (fstat(fd,&before) || !S_ISREG(before.st_mode)) return false;
    // PS5's default worker stack is only 64 KiB. Keep the I/O buffer off it.
    const size_t bufferSize = 65536;
    std::unique_ptr<Byte[]> buf(new (std::nothrow) Byte[bufferSize]);
    if (!buf) return false;
    CSha256 sha; Sha256_Init(&sha); off_t pos=0;
    for (;;) { if (IsCanceled(_callbacks)) return false; ssize_t n=pread(fd,buf.get(),bufferSize,pos);
      if (n<0 && errno==EINTR) continue; if (n<0) return false; if (!n) break;
      Sha256_Update(&sha,buf.get(),(size_t)n); pos+=n;
      if (_diagnostics) { if (fd == _source) _diagnostics->sourceHashBytes += n; else _diagnostics->outputHashBytes += n; }
    }
    if (fstat(fd,&after) || !SameStat(before,after)) return false;
    Byte digest[32]; Sha256_Final(&sha,digest); out=Hex(digest,32); return true;
  }
  int OpenMember(const char *path) {
    // Read-only lookup: never create or chmod while verifying.
    char copy[4096]; if (strlen(path)>=sizeof(copy)) return -1; strcpy(copy,path);
    char *slash=strrchr(copy,'/'); int parent;
    bool unsafe=false;
    if (slash) { *slash=0; parent=OpenDirectoryTreeAt(_root,copy,false,false,&unsafe); }
    else parent=openat(_root,".",O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
    if (parent<0) return -1;
    int fd=openat(parent,slash?slash+1:copy,O_RDONLY|O_NOFOLLOW|O_NONBLOCK); close(parent); return fd;
  }
public:
  std::set<std::string> selected;
  void InitMemory(int root, const WfmEngineCallbacks *cb, WfmEngineDiagnostics *d) { _root=root; _callbacks=cb; _diagnostics=d; if(d){d->sourceHashBytes=0;d->outputHashBytes=0;} }
  bool Persistent() const { return _source>=0; }
  bool OutputsCompleted() const { return selected == _completed; }
  WfmCheckpoint():_dir(-1),_journal(-1),_root(-1),_source(-1),_recordsFd(-1),_journalBytes(0),_recordCount(0),_callbacks(NULL),_diagnostics(NULL) {}
  ~WfmCheckpoint() { if(_journal>=0)close(_journal); if(_dir>=0)close(_dir); if(_source>=0)close(_source); if(_recordsFd>=0)close(_recordsFd); }
  bool Init(int root,int sourceFd,const WfmEngineCallbacks *cb, WfmEngineDiagnostics *diagnostics) {
    _diagnostics=diagnostics; if (_diagnostics) { _diagnostics->sourceHashBytes=0; _diagnostics->outputHashBytes=0; }
    _root=root; _callbacks=cb; _source=dup(sourceFd);
    if (_source<0 || fstat(_source,&_sourceStat) || !S_ISREG(_sourceStat.st_mode)) return false;
    // Versioned metadata identity: never read archive payload for continuation.
    // Moving/replacing/modifying the source invalidates reuse rather than risking
    // accepting outputs belonging to a different archive. Old content-keyed
    // journals are intentionally not reused.
#ifdef __APPLE__
    const long mtimeNs = _sourceStat.st_mtimespec.tv_nsec;
    const long ctimeNs = _sourceStat.st_ctimespec.tv_nsec;
#else
    const long mtimeNs = _sourceStat.st_mtim.tv_nsec;
    const long ctimeNs = _sourceStat.st_ctim.tv_nsec;
#endif
    char identity[256];
    snprintf(identity, sizeof(identity), "v2-%llx-%llx-%llx-%llx-%lx-%llx-%lx",
        (unsigned long long)_sourceStat.st_dev, (unsigned long long)_sourceStat.st_ino,
        (unsigned long long)_sourceStat.st_size, (unsigned long long)_sourceStat.st_mtime,
        (unsigned long)mtimeNs, (unsigned long long)_sourceStat.st_ctime,
        (unsigned long)ctimeNs);
    _identity = identity;
    if (mkdirat(root,".wfm-state",0700) && errno!=EEXIST) return false;
    _dir=openat(root,".wfm-state",O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
    struct stat st; if(_dir<0 || fstat(_dir,&st) || st.st_uid!=geteuid() || (st.st_mode&0777)!=0700) return false;
    // One destination-wide lock prevents concurrent continue tasks.
    _journal=openat(_dir,"lock",O_RDWR|O_CREAT|O_NOFOLLOW|O_NONBLOCK,0600);
    if(_journal<0 || fstat(_journal,&st) || !S_ISREG(st.st_mode) || st.st_nlink!=1 || st.st_uid!=geteuid() || (st.st_mode&0777)!=0600 || flock(_journal,LOCK_EX|LOCK_NB)) return false;
    std::string name=_identity+".journal";
    int fd=openat(_dir,name.c_str(),O_RDWR|O_CREAT|O_APPEND|O_NOFOLLOW|O_NONBLOCK,0600);
    if(fd<0) return false;
    if(fstat(fd,&st) || !S_ISREG(st.st_mode) || st.st_nlink!=1 || st.st_uid!=geteuid() || (st.st_mode&0777)!=0600 || st.st_size>16*1024*1024) {close(fd);return false;}
    std::string data; char buf[4096]; ssize_t n;
    while((n=read(fd,buf,sizeof(buf)))>0) { data.append(buf,(size_t)n); if(data.size()>16*1024*1024) { close(fd); return false; } }
    if(n<0) { close(fd); return false; }
    _recordsFd=fd; _journalBytes=data.size();
    size_t pos=0;
    while(pos<data.size()) { size_t end=data.find('\n',pos); if(end==std::string::npos)return false;
      std::string line=data.substr(pos,end-pos); if(line.size()<66 || line[64]!=' ')return false;
      for (size_t i=0;i<64;++i) if (!((line[i]>='0' && line[i]<='9') || (line[i]>='a' && line[i]<='f'))) return false;
      UString member; AString normalized;
      if (!Utf8ToUnicode(line.c_str()+65,member) || !NormalizeMemberPath(member,normalized) || line.substr(65)!=normalized.Ptr()) return false;
      if(++_recordCount>100000) return false;
      std::string path=line.substr(65), digest=line.substr(0,64);
      if (_records.count(path) && _records[path]!=digest) return false;
      _records[path]=digest; pos=end+1;
    } return true;
  }
  bool SourceUnchanged() { if(_source<0)return true; struct stat now; return !fstat(_source,&now) && SameStat(_sourceStat,now); }
  // 0 missing, 1 verified completed output, -1 unrelated/mutated/error.
  int Verify(const char *path, const WfmEngineOptions *o) {
    int fd=OpenMember(path);
    if(fd<0) { if(errno==ENOENT)return 0; return -1; }
    std::map<std::string,std::string>::const_iterator it=_records.find(path);
    // Unrecorded files are unrelated: preserve them without an expensive read.
    if(it==_records.end()) { close(fd); return -1; }
    if(o && o->entryEvent)o->entryEvent(o->entryContext,path,WFM_ENTRY_VERIFY_STARTED);
    std::string digest; bool ok=Hash(fd,digest); close(fd);
    ok = ok && it->second==digest;
    if(o && o->entryEvent)o->entryEvent(o->entryContext,path,ok?WFM_ENTRY_VERIFIED:WFM_ENTRY_VERIFY_FAILED);
    if(ok) _completed.insert(path);
    return ok ? 1:-1;
  }
  bool Record(const char *path, const std::string &digest) {
    selected.insert(path);
    _completed.insert(path);
    if (_recordsFd<0) { _records[path]=digest; return true; }
    if (_recordCount >= 100000 || (_records.count(path) && _records[path] != digest)) return false;
    std::string line=digest+" "+path+"\n";
    if (line.size()>16*1024*1024-_journalBytes) return false;
    if (WriteAll(_recordsFd,(const Byte *)line.data(),line.size()) || fsync(_recordsFd)) return false;
    _journalBytes+=line.size(); ++_recordCount; _records[path]=digest;
    return true;
  }
};
