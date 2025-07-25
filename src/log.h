#ifndef LOG_H
#define LOG_H

enum log_level {
  LOG_SILENT = 0,
  LOG_ERROR = 1,
  LOG_INFO = 2,
  LOG_DEBUG = 3,
};

int log_init(enum log_level l);

int get_log_level();

void set_log_level(enum log_level l);

void print_log(enum log_level l, char *format, ...);

#endif
