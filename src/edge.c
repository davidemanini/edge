#include "edge-scroll.h"

#include <assert.h>
#include <stdio.h>

static void layer_surface_configure(void *data,
                                    struct zwlr_layer_surface_v1 *surface,
                                    uint32_t serial, uint32_t w, uint32_t h) {
  edge *e = data;

  // What to do otherwise?
  assert(e->width == w);
  assert(e->height == h);
  zwlr_layer_surface_v1_ack_configure(e->layer_surface, serial);
}

static void layer_surface_closed(void *data,
                                 struct zwlr_layer_surface_v1 *surface) {
  // Not clear when a layer_surface would be closed.
  printf("surface_destroy\n");
}

struct zwlr_layer_surface_v1_listener layer_surface_listener = {
    .configure = layer_surface_configure,
    .closed = layer_surface_closed,
};

static void surface_frame_callback(void *data, struct wl_callback *cb,
                                   uint32_t time) {
  edge *e = data;
  wl_callback_destroy(cb);
  e->frame_callback = NULL;
}

static struct wl_callback_listener frame_listener = {
    .done = surface_frame_callback};

static void wl_buffer_release(void *data, struct wl_buffer *wl_buffer) {
  edge *e = data;
  status *s = e->state;
  destroy_wl_buffer(&s->shm_m, wl_buffer);
  e->wl_b = NULL;
  print_log(LOG_DEBUG, "Buffer released\n");
}

static const struct wl_buffer_listener wl_buffer_listener = {
    .release = wl_buffer_release,
};

int init_edge(status *state, monitor *m, edge *e, uint32_t anchor) {
  assert(!e->initialized);
  e->state = state;
  e->monitor = m;
  e->layer = ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY;
  e->surface = wl_compositor_create_surface(state->compositor);
  assert(e->surface);

  char *namespace = "wlroots";
  e->layer_surface = zwlr_layer_shell_v1_get_layer_surface(
      state->layer_shell, e->surface, m->output, e->layer, namespace);
  assert(e->layer_surface);

  e->anchor = anchor;
  print_log(LOG_DEBUG, "inside init_edge %d %d, e=%d\n", m->logical.width,
            m->logical.height, e);

  if ((anchor & LAYER_SHELL_HORIZONTAL)) {
    e->width = m->logical.width - 2;
    e->height = 1;
  } else {
    e->width = 1;
    e->height = m->logical.height - 2;
  }
  zwlr_layer_surface_v1_set_size(e->layer_surface, e->width, e->height);
  zwlr_layer_surface_v1_set_anchor(e->layer_surface, e->anchor);

  zwlr_layer_surface_v1_set_exclusive_zone(e->layer_surface, -1);
  //  zwlr_layer_surface_v1_set_margin(e->layer_surface, 0, 0, 0, 0);

  zwlr_layer_surface_v1_set_keyboard_interactivity(
      e->layer_surface, ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE);

  zwlr_layer_surface_v1_add_listener(e->layer_surface, &layer_surface_listener,
                                     e);
  wl_surface_commit(e->surface);

  wl_display_roundtrip(state->display);

  e->wl_b = create_wl_buffer(&state->shm_m, e->width, e->height,
                             WL_SHM_FORMAT_ARGB8888, NULL);
  wl_buffer_add_listener(e->wl_b, &wl_buffer_listener, e);

  // wl_display_roundtrip(state->display);
  e->frame_callback = wl_surface_frame(e->surface);
  wl_callback_add_listener(e->frame_callback, &frame_listener, e);

  wl_surface_attach(e->surface, e->wl_b, 0, 0);
  wl_surface_damage_buffer(e->surface, 0, 0, UINT32_MAX, UINT32_MAX);
  wl_surface_commit(e->surface);

  e->initialized = true;
  return 0;
}

void destroy_edge(edge *e) {
  assert(e);
  assert(e->initialized);
  e->initialized = false;
  status *s = e->state;
  //  wl_callback_destroy(e->frame_callback);
  if (e->wl_b != NULL) {
    destroy_wl_buffer(&s->shm_m, e->wl_b);
  }
  zwlr_layer_surface_v1_destroy(e->layer_surface);
  wl_surface_destroy(e->surface);

  list_delete_object(&s->e_begin, &s->e_end, e);

  monitor *m = e->monitor;
  if (m->initialized) {
    destroy_monitor(m);
  }
}
