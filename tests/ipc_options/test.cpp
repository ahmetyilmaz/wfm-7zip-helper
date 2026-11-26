#include "WfmOptions.h"
#include <cassert>
#include <cstdlib>
#include "WfmThreads.h"

int main() {
  WfmExtractOptions o;
  unsetenv("WFM_CONTINUE"); unsetenv("WFM_THREADS");
  WfmOptionsDefaults(&o);
  long cpus = sysconf(_SC_NPROCESSORS_ONLN);
  unsigned expected = cpus < 1 ? 1 : cpus > 32 ? 32 : (unsigned)cpus;
  assert(o.continueExtraction && o.decoderThreads == expected && !o.overwrite);
  const unsigned char maxThreads[] = {0,0,0,3,0,0,0,4,0,0,0,32};
  assert(WfmOptionsParse(maxThreads, sizeof(maxThreads), &o)==0 && o.decoderThreads==32);
  setenv("WFM_CONTINUE", "1", 1); setenv("WFM_THREADS", "4", 1);
  WfmOptionsDefaults(&o);
  assert(o.continueExtraction && o.decoderThreads == 4 && !o.overwrite);
  const unsigned char fields[] = {0,0,0,2,0,0,0,1,0, 0,0,0,3,0,0,0,4,0,0,0,2, 0,0,0,99,0,0,0,1,42};
  assert(WfmOptionsParse(fields, sizeof(fields), &o) == 0);
  assert(!o.continueExtraction && o.decoderThreads == 2);
  const unsigned char invalid[] = {0,0,0,3,0,0,0,4,0,0,0,33};
  assert(WfmOptionsParse(invalid, sizeof(invalid), &o) != 0);
  assert(WfmOptionsParse(fields, 7, &o) != 0);
  const unsigned char badBool[] = {0,0,0,2,0,0,0,1,2};
  const unsigned char badLen[] = {0,0,0,3,0,0,0,1,1};
  const unsigned char shortValue[] = {0,0,0,99,0,0,0,2,1};
  const unsigned char overwrite[] = {0,0,0,1,0,0,0,1,1};
  assert(WfmOptionsParse(badBool, sizeof(badBool), &o) != 0);
  assert(WfmOptionsParse(badLen, sizeof(badLen), &o) != 0);
  assert(WfmOptionsParse(shortValue, sizeof(shortValue), &o) != 0);
  assert(WfmOptionsParse(overwrite, sizeof(overwrite), &o) == 0 && o.overwrite);
  setenv("WFM_THREADS", "4x", 1); setenv("WFM_CONTINUE", "true", 1);
  WfmOptionsDefaults(&o);
  assert(o.continueExtraction && o.decoderThreads == WfmDefaultThreads());
  setenv("WFM_CONTINUE", "0", 1); WfmOptionsDefaults(&o); assert(!o.continueExtraction);
  return 0;
}
