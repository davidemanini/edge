#include "log.h"
#include <stdarg.h>
#include <stdio.h>

static enum log_level log_importance;

static FILE *output;

static const char *verbosity_headers[] = {
    [LOG_SILENT] = "",
    [LOG_ERROR] = "[ERROR]",
    [LOG_INFO] = "[INFO]",
    [LOG_DEBUG] = "[DEBUG]",
};

int log_init(enum log_level l) {
  output = stderr;
  set_log_level(l);
  return 0;
}

int get_log_level() { return log_importance; }

void set_log_level(enum log_level l) { log_importance = l; }

void print_log(enum log_level l, char *format, ...) {
  if (l <= log_importance) {
    fprintf(output, "%s ", verbosity_headers[l]);
    va_list args;
    va_start(args, format);
    vfprintf(output, format, args);
    va_end(args);
  }
}
