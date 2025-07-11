
//#include <bits/getopt_core.h>
#include <unistd.h>
#include <getopt.h>
#include <stdlib.h>
#include <stdio.h>

#include "options.h"



int parse_options(int argc, char **argv, options *options){

  char optstring[]="hl:cVHR";
  char **arg=argv;

  int opt;

  while ((opt = getopt(argc, arg, optstring)) != -1) {
    switch (opt){
    case 'l':
      options->log_level=atoi(optarg);
      break;
    case 'c':
      options->color_edges = true;
      break;
    case 'V':
      options->edge_orientation=EDGE_VERTICAL;
      break;
    case 'H':
      options->edge_orientation=EDGE_HORIZONTAL;
      break;
    case 'R':
      options->reverse = true;
      break;
    case 'h':
      usage(argc, argv, EXIT_SUCCESS);
    default:
      return -1;
    }
  }
  return 0;
}

void usage(int argc, char **argv, int retval){
  printf("Usage: %s [-h] [-c] [-V|-H] [-R] [-l LOG_LEVEL]\n", argv[0]);
  exit(retval);
}
