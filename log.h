#ifndef __LOG_H_
#define __LOG_H_

#ifndef DEBUG
#define LOG_STATE 0
#else
#define LOG_STATE 1
#endif

#include <stdlib.h>
#include <stdio.h>
#include <libgen.h>

#define LOG_MSG(format, ...) \
  do { \
    if (LOG_STATE) \
      fprintf(stderr, "%s:%d:%s(): " format "\n", \
          basename(__FILE__), __LINE__, __func__, ##__VA_ARGS__); \
  } while (0);

#define LOG_AND_EXIT(format, ...) \
  do { \
    LOG_MSG(format, ...); \
    exit(EXIT_FAILURE); \
  } while (0);

#endif

