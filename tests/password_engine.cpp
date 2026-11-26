#include "../CPP/7zip/Bundles/WfmHelper/WfmEngine.h"
#include <cstdio>
#include <string>
#include <iostream>
#include <pthread.h>
struct Work { const char *source, *destination, *password; int result; char message[256]; };
static void *smallStack(void *p) {
  Work *w = (Work *)p;
  w->result = WfmEngineExtract(w->source, w->destination, w->password, false, NULL, w->message, sizeof(w->message));
  return NULL;
}
int main(int argc, char **argv) {
  if (argc != 4) return 2;
  std::string password; std::getline(std::cin, password);
  if (argv[3][0] == '2') {
    Work work = {argv[1], argv[2], password.c_str(), -1, {}};
    pthread_attr_t attr; pthread_t thread;
    if (pthread_attr_init(&attr)) return 2;
    int error = pthread_attr_setstacksize(&attr, 65536);
    if (!error) error = pthread_create(&thread, &attr, smallStack, &work);
    pthread_attr_destroy(&attr);
    if (error || pthread_join(thread, NULL)) return 2;
    printf("%d\n%s\n", work.result, work.message);
    return 0;
  }
  char message[256] = {};
  // Exercise both the default continuation API and ordinary extraction API.
  WfmEngineOptions options = {};
  int result = argv[3][0] == '1' ?
      WfmEngineExtract(argv[1], argv[2], password.c_str(), false, NULL, message, sizeof(message)) :
      WfmEngineExtractWithOptions(argv[1], argv[2], password.c_str(), false, NULL, &options, message, sizeof(message));
  printf("%d\n%s\n", result, message);
  return 0;
}
