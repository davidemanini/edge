

#ifndef OPTIONS_H
#define OPTIONS_H

#include <stdbool.h>

#include "log.h"


typedef struct{
  enum log_level log_level;
  bool color_edges;
}options;


int parse_options(int argc, char **argv, options *options);

void usage(int argc, char **argv, int exitval);

#endif
