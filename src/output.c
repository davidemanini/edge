#include "edge-scroll.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "log.h"

static inline int min(int i1, int i2) { return i1 < i2 ? i1 : i2; }

static inline int max(int i1, int i2) { return -min(-i1, -i2); }

static inline rect rect_max(rect r1, rect r2) {
  rect r3 = {
      .x = min(r1.x, r2.x),
      .y = min(r1.y, r2.y),
  };
  r3.width = max(r1.x + r1.width, r2.x + r2.width) - r3.x;
  r3.height = max(r1.y + r1.height, r2.y + r2.height) - r3.y;

  return r3;
}

static inline void update_global_geometry(status *s) {
  bool found_valid_monitor = false;
  for (list *i = s->m_begin; i != NULL; i = i->n) {
    monitor *m = i->v;
    if (m->logical_is_valid) {
      if (found_valid_monitor)
        s->geometry = rect_max(s->geometry, m->logical);
      else {
        s->geometry = m->logical;
        found_valid_monitor = true;
      }
    }
  }
  assert(found_valid_monitor);
}

static void zxdg_output_logical_position(void *data,
                                         struct zxdg_output_v1 *zxdg_output_v1,
                                         int32_t x, int32_t y) {

  monitor *m = data;
  status *s = m->state;

  if (m->logical_is_valid) {
    m->logical_is_valid = false;
    m->logical_new.x = x;
    m->logical_new.y = y;
    m->update_logical_size = true;
  } else if (m->update_logical_size) {
    m->update_logical_size = false;
    m->logical_is_valid = true;
    m->logical.width = m->logical_new.width;
    m->logical.height = m->logical_new.height;
    m->logical.x = x;
    m->logical.y = y;
    update_global_geometry(s);
  } else {
    m->update_logical_position = true;
    m->logical_new.x = x;
    m->logical_new.y = y;
  }
}

static void zxdg_output_logical_size(void *data,
                                     struct zxdg_output_v1 *zxdg_output_v1,
                                     int32_t width, int32_t height) {
  monitor *m = data;
  status *s = m->state;

  if (m->logical_is_valid) {
    m->logical_is_valid = false;
    m->logical_new.width = width;
    m->logical_new.height = height;
    m->update_logical_size = true;
  } else if (m->update_logical_position) {
    m->update_logical_position = false;
    m->logical_is_valid = true;
    m->logical.width = width;
    m->logical.height = height;
    m->logical.x = m->logical_new.x;
    m->logical.y = m->logical_new.y;
    update_global_geometry(s);
  } else {
    m->update_logical_position = true;
    m->logical_new.width = width;
    m->logical_new.height = height;
  }
}

static void zxdg_output_name(void *data, struct zxdg_output_v1 *zxdg_output_v1,
                             const char *name) {
  monitor *m = data;
  if (!m->name) {
    m->name = malloc(strlen(name) + 1);
    strcpy(m->name, name);
  }
}

static void zxdg_output_description(void *data,
                                    struct zxdg_output_v1 *zxdg_output_v1,
                                    const char *description) {}

static void zxdg_output_done(void *data,
                             struct zxdg_output_v1 *zxdg_output_v1) {}

const struct zxdg_output_v1_listener xdg_output_listener = {
    .logical_position = zxdg_output_logical_position,
    .logical_size = zxdg_output_logical_size,
    .name = zxdg_output_name,
    .description = zxdg_output_description,
    .done = zxdg_output_done,
};

static void output_handle_geometry(void *data, struct wl_output *wl_output,
                                   int32_t x, int32_t y, int32_t physical_width,
                                   int32_t physical_height, int32_t subpixel,
                                   const char *make, const char *model,
                                   int32_t transform) {
  print_log(LOG_DEBUG,
            "Found output. Make: %s, model: %s, geometry: %dx%d+%d+%d\n", make,
            model, physical_width, physical_height, x, y);
}

void output_handle_mode(void *data, struct wl_output *wl_output, uint32_t flags,
                        int32_t width, int32_t height, int32_t refresh) {}

void output_handle_done(void *data, struct wl_output *wl_output) {
  monitor *m = data;
  status *s = m->state;

  // We assume that the logical geometry is valid
  //  assert(m->logical_is_valid);
  if (!m->logical_is_valid) {
    return;
  }

  if (m->new_monitor) {
    m->e1 = list_append(&s->e_begin, &s->e_end, sizeof(edge));
    m->e2 = list_append(&s->e_begin, &s->e_end, sizeof(edge));
    m->e1->initialized = false;
    m->e2->initialized = false;

    if (s->edge_orientation == EDGE_HORIZONTAL) {
      if (init_edge(s, m, m->e1, ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP) < 0) {
        print_log(LOG_ERROR, "Fail to allocate edges\n");
        return;
      }
      if (init_edge(s, m, m->e2, ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM) < 0) {
        print_log(LOG_ERROR, "Fail to allocate edges\n");
        return;
      }

    } else {
      if (init_edge(s, m, m->e1, ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT) < 0) {
        print_log(LOG_ERROR, "Fail to allocate edges\n");
        return;
      }
      if (init_edge(s, m, m->e2, ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT) < 0) {
        print_log(LOG_ERROR, "Fail to allocate edges\n");
        return;
      }
    }

    m->new_monitor = false;
  }
  m->done_event = true;
}
void output_handle_scale(void *data, struct wl_output *wl_output,
                         int32_t factor) {}

void output_handle_name(void *data, struct wl_output *wl_output,
                        const char *name) {
  printf("Output name %s", name);
}
void output_handle_description(void *data, struct wl_output *wl_output,
                               const char *description) {
  printf("Output descrtiption %s", description);
}

const struct wl_output_listener output_listener = {
    .geometry = output_handle_geometry,
    .mode = output_handle_mode,
    .done = output_handle_done,
    .name = output_handle_name,
    .description = output_handle_description,
    .scale = output_handle_scale};

void init_monitor(status *s, monitor *m, struct wl_registry *registry,
                  uint32_t name, uint32_t version) {
  m->state = s;
  m->registry_name = name;
  m->name = NULL;
  m->new_monitor = true;
  m->monitor_disconnected = false;

  m->logical_is_valid = false;
  m->e1 = NULL;
  m->e2 = NULL;
  m->update_logical_size = false;
  m->update_logical_position = false;
  m->update_any_event = true;

  m->output = wl_registry_bind(registry, name, &wl_output_interface, 4);
  m->xdg_output =
      zxdg_output_manager_v1_get_xdg_output(s->output_manager, m->output);
  wl_output_add_listener(m->output, &output_listener, m);
  zxdg_output_v1_add_listener(m->xdg_output, &xdg_output_listener, m);

  m->initialized = true;
}

void destroy_monitor(monitor *m) {
  assert(m);
  assert(m->initialized);
  m->initialized = false;

  if (m->e1->initialized) {
    destroy_edge(m->e1);
  }
  if (m->e2->initialized) {
    destroy_edge(m->e2);
  }

  if (m->xdg_output) {
    zxdg_output_v1_destroy(m->xdg_output);
    m->xdg_output = NULL;
  }

  if (m->output) {
    wl_output_destroy(m->output);
    m->output = NULL;
  }

  free(m->name);

  status *s = m->state;
  list_delete_object(&s->m_begin, &s->m_end, m);
  update_global_geometry(s);
}
