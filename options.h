

#ifndef OPTIONS_H
#define OPTIONS_H


#include "log.h"


typedef struct{
  enum log_level log_level;

}options;


int parse_options(int argc, char **argv, options *options);

void usage(int argc, char **argv, int exitval);

#endif
