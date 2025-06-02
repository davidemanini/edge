
//#include <bits/getopt_core.h>
#include <unistd.h>
#include <getopt.h>
#include <stdlib.h>
#include <stdio.h>

#include "options.h"



int parse_options(int argc, char **argv, options *options){

  char optstring[]="fl:c";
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
    case 'h':
      usage(argc, argv, EXIT_SUCCESS); 
    default:
      return -1;
    }
  }
  return 0;
}

void usage(int argc, char **argv, int retval){
  printf("Usage: %s [-h] [-c] [-l LOG_LEVEL]\n", argv[0]);
  exit(retval);
}
