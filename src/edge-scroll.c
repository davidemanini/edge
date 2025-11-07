#include "edge-scroll.h"

#include <assert.h>
#include <bits/time.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "ipc-client.h"
#include "src/log.h"
#include "wlr-virtual-pointer-unstable-v1-client-protocol.h"

static void wl_pointer_enter(void *data, struct wl_pointer *wl_pointer,
                             uint32_t serial, struct wl_surface *surface,
                             wl_fixed_t surface_x, wl_fixed_t surface_y) {
  status *s = data;
  edge *e;
  list *l;
  for (l = s->e_begin; l != NULL; l = l->n) {
    e = l->v;
    if (e->surface == surface) {
      s->current_edge = e;
      break;
    }
  }
  assert(l != NULL);

  monitor *m = e->monitor;
  print_log(LOG_DEBUG, "Hit edge %d on monitor %s\n", e, m->name);

  s->double_hit = 0;
}

static void wl_pointer_leave(void *data, struct wl_pointer *wl_pointer,
                             uint32_t serial, struct wl_surface *surface) {
  status *s = data;
  s->current_edge = NULL;
  s->double_hit = -1;
}

static inline double timespec_diff(struct timespec t1, struct timespec t2) {
  return t1.tv_sec - t2.tv_sec + 1.0e-9 * (t1.tv_nsec - t2.tv_nsec);
}

static void wl_pointer_motion(void *data, struct wl_pointer *wl_pointer,
                              uint32_t time, wl_fixed_t surface_x,
                              wl_fixed_t surface_y) {
  status *s = data;
  int x, y;

  char *directions[] = {"prev", "next"};
  int dir;
  edge *e = s->current_edge;
  monitor *m = e->monitor;
  char command[256];
  uint32_t len;
  char *reply;
  struct timespec tnow;
  double tdiff;

  if (s->double_hit > 0) {
    print_log(LOG_DEBUG, "We have already hit this edge %d times\n",
              s->double_hit);
    s->double_hit++;
    return;
  }
  if (s->double_hit == -1) {
    print_log(LOG_ERROR,
              "Received a motion event, but the pointer never entered\n");
    return;
  }

  clock_gettime(CLOCK_MONOTONIC, &tnow);
  tdiff = timespec_diff(tnow, s->hit_time);

  if (tdiff < .05) {
    print_log(LOG_DEBUG, "Double hit. Skip edge scroll\n");
    s->hit_time = tnow;
    return;
  }

  x = wl_fixed_to_int(surface_x);
  y = wl_fixed_to_int(surface_y);

  switch (e->anchor) {
  case ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP:
    y = m->logical.height - 2;
    dir = 0;
    break;
  case ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM:
    y = 2;
    dir = 1;
    break;
  case ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT:
    x = m->logical.width - 2;
    dir = 0;
    break;
  case ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT:
    x = 2;
    dir = 1;
    break;
  }
  dir ^= s->reverse;

  //  zwlr_virtual_pointer_v1_motion_absolute(m->virtual_pointer, 0, x, y,
  //                                        m->logical.width,
  //                                        m->logical.height);
  zwlr_virtual_pointer_v1_motion_absolute(
      s->virtual_pointer, 0, x + m->logical.x - s->geometry.x,
      y + m->logical.y - s->geometry.y, s->geometry.width, s->geometry.height);

  wl_display_roundtrip(s->display);

  sprintf(command, "workspace %s_on_output", directions[dir]);
  len = strlen(command);

  print_log(LOG_DEBUG, "Run command `%s\'\n", command);

  reply = ipc_single_command(s->sway_ipc_fd, IPC_COMMAND, command, &len);
  print_log(LOG_DEBUG, "Command reply `%s\'\n", reply);

  free(reply);

  s->double_hit++;
  s->hit_time = tnow;
}

static void wl_pointer_button(void *data, struct wl_pointer *wl_pointer,
                              uint32_t serial, uint32_t time, uint32_t button,
                              uint32_t state) {}

static void wl_pointer_axis(void *data, struct wl_pointer *wl_pointer,
                            uint32_t time, uint32_t axis, wl_fixed_t value) {}

static void wl_pointer_frame(void *data, struct wl_pointer *wl_pointer) {}

static void wl_pointer_axis_source(void *data, struct wl_pointer *wl_pointer,
                                   uint32_t axis_source) {}

static void wl_pointer_axis_stop(void *data, struct wl_pointer *wl_pointer,
                                 uint32_t time, uint32_t axis) {}

static void wl_pointer_axis_discrete(void *data, struct wl_pointer *wl_pointer,
                                     uint32_t axis, int32_t discrete) {}

struct wl_pointer_listener pointer_listener = {
    .enter = wl_pointer_enter,
    .leave = wl_pointer_leave,
    .motion = wl_pointer_motion,
    .button = wl_pointer_button,
    .axis = wl_pointer_axis,
    .frame = wl_pointer_frame,
    .axis_source = wl_pointer_axis_source,
    .axis_stop = wl_pointer_axis_stop,
    .axis_discrete = wl_pointer_axis_discrete,
};

static void seat_handle_capabilities(void *data, struct wl_seat *wl_seat,
                                     enum wl_seat_capability caps) {
  status *state = data;
  if ((caps & WL_SEAT_CAPABILITY_POINTER)) {
    state->pointer = wl_seat_get_pointer(wl_seat);
    wl_pointer_add_listener(state->pointer, &pointer_listener, state);
  }
}

static void seat_handle_name(void *data, struct wl_seat *wl_seat,
                             const char *name) {
  // Who cares
}

const struct wl_seat_listener seat_listener = {
    .capabilities = seat_handle_capabilities,
    .name = seat_handle_name,
};

static void handle_global(void *data, struct wl_registry *registry,
                          uint32_t name, const char *interface,
                          uint32_t version) {
  status *state = data;
  if (strcmp(interface, wl_compositor_interface.name) == 0) {
    print_log(LOG_DEBUG, "We have a compositor!\n");
    state->compositor =
        wl_registry_bind(registry, name, &wl_compositor_interface, 4);
  } else if (strcmp(interface, wl_shm_interface.name) == 0) {
    state->shm = wl_registry_bind(registry, name, &wl_shm_interface, 1);
    init_shm_manager(&state->shm_m, state->shm);
  } else if (strcmp(interface, wl_output_interface.name) == 0) {
    print_log(LOG_DEBUG, "We have outputs!\n");
    monitor *m = list_append(&state->m_begin, &state->m_end, sizeof(monitor));
    init_monitor(state, m, registry, name, version);
    state->update_event = true;
  } else if (strcmp(interface, wl_seat_interface.name) == 0) {
    print_log(LOG_DEBUG, "We have a seat!\n");
    state->seat = wl_registry_bind(registry, name, &wl_seat_interface, 4);

    wl_seat_add_listener(state->seat, &seat_listener, state);
  } else if (strcmp(interface,
                    zwlr_virtual_pointer_manager_v1_interface.name) == 0) {
    print_log(LOG_DEBUG, "We have Virtual Pointer!\n");
    state->virtual_pointer_manager = wl_registry_bind(
        registry, name, &zwlr_virtual_pointer_manager_v1_interface, 2);
  } else if (strcmp(interface, zwlr_layer_shell_v1_interface.name) == 0) {
    print_log(LOG_DEBUG, "We have layer_shell!\n");
    state->layer_shell =
        wl_registry_bind(registry, name, &zwlr_layer_shell_v1_interface,
                         version < 4 ? version : 4);
  } else if (strcmp(interface, zxdg_output_manager_v1_interface.name) == 0) {
    state->output_manager =
        wl_registry_bind(registry, name, &zxdg_output_manager_v1_interface, 3);
  }
}

static void handle_global_remove(void *data, struct wl_registry *registry,
                                 uint32_t name) {
  status *s = data;
  monitor *m;
  for (list *l = s->m_begin; l != NULL; l = l->n) {
    m = l->v;
    if (m->registry_name == name) {
      m->monitor_disconnected = true;
      m->update_any_event = true;
      s->update_event = true;
      destroy_monitor(m);
      return;
    }
  }
}

static const struct wl_registry_listener registry_listener = {
    .global = handle_global,
    .global_remove = handle_global_remove,
};

int init_status(status *s, options opt) {

  char *socket_path = get_socketpath();

  s->sway_ipc_fd = ipc_open_socket(socket_path);

  free(socket_path);
  if (s->sway_ipc_fd < 0) {
    print_log(LOG_ERROR, "Cannot open Sway IPC\n");
    return -1;
  }

  s->current_edge = NULL;
  s->registry = wl_display_get_registry(s->display);
  s->reverse = opt.reverse;
  s->layer_shell = NULL;
  s->edge_orientation = opt.edge_orientation;
  s->compositor = NULL;
  s->shm = NULL;
  //  s->shm_m;
  s->virtual_pointer_manager = NULL;
  s->virtual_pointer = NULL;

  s->m_begin = NULL;
  s->m_end = NULL;

  s->e_begin = NULL;
  s->e_end = NULL;

  clock_gettime(CLOCK_MONOTONIC, &s->hit_time);

  wl_registry_add_listener(s->registry, &registry_listener, s);
  wl_display_roundtrip(s->display);

  if (s->compositor == NULL) {
    print_log(LOG_ERROR, "wl_compositor not available\n");
    return 1;
  }
  if (s->shm == NULL) {
    print_log(LOG_ERROR, "wl_shm not available\n");
    return 1;
  }
  if (s->layer_shell == NULL) {
    print_log(LOG_ERROR, "layer_shell not available\n");
    return 1;
  }
  if (s->virtual_pointer_manager == NULL) {
    print_log(LOG_ERROR, "virtual_pointer not available\n");
    return 1;
  }

  s->virtual_pointer = zwlr_virtual_pointer_manager_v1_create_virtual_pointer(
      s->virtual_pointer_manager, s->seat);

  // To retrive output information
  wl_display_roundtrip(s->display);

  return 0;
}
