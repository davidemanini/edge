#include <stdio.h>
#include <stdlib.h>

#include "edge-scroll.h"
#include "log.h"
#include "options.h"

int main(int argc, char **argv) {
  options options = {
      .log_level = LOG_DEBUG,
      .edge_orientation = EDGE_HORIZONTAL,
      .reverse = false,
  };

  if (parse_options(argc, argv, &options) == -1) {
    fprintf(stderr, "Error parsing options.\n");
    usage(argc, argv, EXIT_FAILURE);
  }
  log_init(options.log_level);

  status state;

  state.display = wl_display_connect(NULL);
  if (state.display == NULL) {
    print_log(LOG_ERROR, "Failed to create display\n");
    return 1;
  }

  if (init_status(&state, options) != 0) {
    print_log(LOG_ERROR, "Failed to initialize\n");
    return 1;
  }

  while (wl_display_dispatch(state.display) != -1) {
    // This space intentionally left blank
  }

  return 0;
}
