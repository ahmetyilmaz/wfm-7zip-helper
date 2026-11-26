#ifndef WFM_OPTIONS_H
#define WFM_OPTIONS_H
#include <stddef.h>
struct WfmExtractOptions { bool overwrite; bool continueExtraction; unsigned int decoderThreads; };
void WfmOptionsDefaults(WfmExtractOptions *options);
int WfmOptionsParse(const unsigned char *data, size_t size, WfmExtractOptions *options);
#endif
