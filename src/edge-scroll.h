#ifndef EDGE_SCROLL_H
#define EDGE_SCROLL_H

#include <time.h>
#include <wayland-client-core.h>
#include <wayland-client-protocol.h>
#include <wayland-client.h>

#include "list.h"
#include "options.h"
#include "shm_common.h"

#include "wlr-layer-shell-unstable-v1-client-protocol.h"
#include "wlr-virtual-pointer-unstable-v1-client-protocol.h"
#include "xdg-output-unstable-v1-client-protocol.h"

#define LAYER_SHELL_HORIZONTAL                                                 \
  (ZWLR_LAYER_SHELL_V1_LAYER_TOP | ZWLR_LAYER_SHELL_V1_LAYER_BOTTOM)
#define LAYER_SHELL_VERTICAL                                                   \
  (ZWLR_LAYER_SHELL_V1_LAYER_LEFT | ZWLR_LAYER_SHELL_V1_LAYER_RIGHT)

#define LAYER_SHELL_TOPLEFT                                                    \
  (ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP | ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT)
#define LAYER_SHELL_BOTTOMRIGHT                                                \
  (ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM | ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT)

typedef struct {
  int x, y;
  int width, height;
} rect;

typedef struct {
  struct zwlr_layer_surface_v1 *layer_surface;
  struct wl_surface *surface;
  struct wl_buffer *wl_b;
  struct wl_callback *frame_callback;
  uint32_t layer;
  uint32_t anchor;
  uint32_t width, height;

  bool initialized;

  void *state;
  void *monitor;
} edge;

typedef struct {
  uint32_t registry_name;
  struct wl_output *output;
  struct zxdg_output_v1 *xdg_output;

  rect logical;
  rect logical_new;
  bool update_logical_size;
  bool update_logical_position;
  bool logical_is_valid;

  edge *e1;
  edge *e2;

  int monitor_disconnected;
  int new_monitor;

  bool update_any_event;
  bool done_event;

  bool initialized;

  void *state;

  char *name;
} monitor;

typedef struct {
  struct wl_display *display;
  struct wl_compositor *compositor;
  struct wl_seat *seat;
  struct wl_shm *shm;
  shm_manager shm_m;
  struct wl_pointer *pointer;
  struct wl_registry *registry;
  struct zwlr_layer_shell_v1 *layer_shell;
  char *namespace;

  list *e_begin;
  list *e_end;
  edge *current_edge;

  list *m_begin;
  list *m_end;
  monitor *current_monitor;

  rect geometry;

  int update_event;

  int double_hit;
  struct timespec hit_time;
  bool reverse;

  int sway_ipc_fd;

  struct zwlr_virtual_pointer_manager_v1 *virtual_pointer_manager;
  struct zwlr_virtual_pointer_v1 *virtual_pointer;
  struct zxdg_output_manager_v1 *output_manager;

  int edge_orientation;
} status;

int init_edge(status *state, monitor *m, edge *e, uint32_t anchor);

void destroy_edge(edge *e);

void init_monitor(status *s, monitor *m, struct wl_registry *registry,
                  uint32_t name, uint32_t version);

void destroy_monitor(monitor *m);

int init_status(status *s, options opt);

#endif /* EDGE_SCROLL_H */
