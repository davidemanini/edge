#include <stdint.h>
#include <wayland-client-core.h>
#include <wayland-client-protocol.h>
//#define _POSIX_C_SOURCE 200112L
#include <linux/input-event-codes.h>
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <wayland-client.h>
#include <wayland-cursor.h>
#include <wayland-egl.h>
#include <wayland-util.h>
#include "log.h"
#include "list.h"
#include "wlr-layer-shell-unstable-v1-client-protocol.h"
#include "wlr-virtual-pointer-unstable-v1-client-protocol.h"
#include "xdg-output-unstable-v1-client-protocol.h"
#include "options.h"
#include "ipc-client.h"
#include "shm_common.h"

#define LAYER_SHELL_HORIZONTAL (ZWLR_LAYER_SHELL_V1_LAYER_TOP | ZWLR_LAYER_SHELL_V1_LAYER_BOTTOM)
#define LAYER_SHELL_VERTICAL (ZWLR_LAYER_SHELL_V1_LAYER_LEFT | ZWLR_LAYER_SHELL_V1_LAYER_RIGHT)

#define LAYER_SHELL_TOPLEFT (ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP | ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT)
#define LAYER_SHELL_BOTTOMRIGHT (ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM | ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT)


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
  uint32_t width, height;
} output_info;

void output_info_free(output_info *i) {

}


typedef struct {
  uint32_t registry_name;
  struct wl_output *output;
  struct zxdg_output_v1 *xdg_output;
  struct zwlr_virtual_pointer_v1 *virtual_pointer;


  rect logical;
  rect logical_new;
  bool update_logical_size;
  bool update_logical_position;
  int initialized_logical;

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

  int update_event;
  
  int double_hit;
  bool reverse;

  int sway_ipc_fd;

  struct zwlr_virtual_pointer_manager_v1 *virtual_pointer_manager;
  struct zxdg_output_manager_v1 *output_manager;

  int edge_orientation;
} status;


static void layer_surface_configure(void *data,
		struct zwlr_layer_surface_v1 *surface,
		uint32_t serial, uint32_t w, uint32_t h) {
  edge *e = data;

  // What to do otherwise?
  assert(e->width == w);
  assert(e->height== h);
  zwlr_layer_surface_v1_ack_configure(e->layer_surface, serial);
}

static void layer_surface_closed(void *data,
		struct zwlr_layer_surface_v1 *surface) {
  // TO BE IMPLEMENTED
  printf("surface_destroy\n");
}

struct zwlr_layer_surface_v1_listener layer_surface_listener = {
	.configure = layer_surface_configure,
	.closed = layer_surface_closed,
};

static void destroy_monitor(monitor *m);




static void surface_frame_callback(
		void *data, struct wl_callback *cb, uint32_t time) {
  edge *e=data;
  wl_callback_destroy(cb);
  e->frame_callback = NULL;

}

static struct wl_callback_listener frame_listener = {
	.done = surface_frame_callback
};

static inline uint8_t f2i(float f) {
  return (uint8_t) (f*255.);
}




static void
wl_buffer_release(void *data, struct wl_buffer *wl_buffer)
{
  edge *e = data;
  status *s = e->state;
  destroy_wl_buffer(&s->shm_m, wl_buffer);
  e->wl_b = NULL;
  print_log(LOG_DEBUG, "Buffer released\n");

}

static const struct wl_buffer_listener wl_buffer_listener = {
    .release = wl_buffer_release,
};

static int init_edge(status *state, monitor *m, edge *e, uint32_t anchor){
  assert(!e->initialized);
  e->state = state;
  e->monitor = m;
  e->layer = ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY;
  e->surface = wl_compositor_create_surface(state->compositor);
  assert(e->surface);

  char *namespace = "wlroots";
  e->layer_surface =
    zwlr_layer_shell_v1_get_layer_surface(state->layer_shell,
                                         e->surface, m->output,
                                         e->layer, namespace);
  assert(e->layer_surface);

  e->anchor = anchor;
  print_log(LOG_DEBUG, "inside init_edge %d %d, e=%d\n", m->logical.width, m->logical.height, e);

  if((anchor & LAYER_SHELL_HORIZONTAL)){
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

  zwlr_layer_surface_v1_set_keyboard_interactivity(e->layer_surface, ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE);

  zwlr_layer_surface_v1_add_listener(e->layer_surface,
                                     &layer_surface_listener, e);
  wl_surface_commit(e->surface);

  wl_display_roundtrip(state->display);

  e->wl_b = create_wl_buffer(&state->shm_m, e->width, e->height, WL_SHM_FORMAT_ARGB8888, NULL);
  wl_buffer_add_listener(e->wl_b, &wl_buffer_listener, e);
  //  wl_surface_attach(e->surface, e->wl_b, 0, 0);

  //wl_display_roundtrip(state->display);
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


static void zxdg_output_logical_position(void *data, struct zxdg_output_v1 *zxdg_output_v1, int32_t x, int32_t y) {  }

static void zxdg_output_logical_size(void *data, struct zxdg_output_v1 *zxdg_output_v1, int32_t width, int32_t height) {
  monitor *m = data;
  if(!m->initialized_logical){
    m->update_logical_size = true;
    m->initialized_logical = true;
    m->logical.width = width;
    m->logical.height = height;
    return;
  }
  m->logical_new.width = width;
  m->logical_new.height = height;
  if (m->logical.width != width || m->logical.height) {
    m->update_logical_size = true;
  }
}

static void zxdg_output_name(void *data, struct zxdg_output_v1 *zxdg_output_v1, const char *name) {
  monitor *m = data;
  if (!m->name) {
    m->name = malloc(strlen(name) + 1);
    strcpy(m->name, name);
  }
}

static void zxdg_output_description(void *data, struct zxdg_output_v1 *zxdg_output_v1, const char *description) {  }

static void zxdg_output_done(void *data, struct zxdg_output_v1 *zxdg_output_v1) {  }

const struct zxdg_output_v1_listener xdg_output_listener = {
  .logical_position = zxdg_output_logical_position,
  .logical_size = zxdg_output_logical_size,
  .name = zxdg_output_name,
  .description = zxdg_output_description,
  .done = zxdg_output_done,
};









//int edge_num(status *state, wl_surface *sur){
//for(int i=0; i<4; ++i){
//  if(state->e[i]->


static void wl_pointer_enter(void *data, struct wl_pointer *wl_pointer,
		uint32_t serial, struct wl_surface *surface,
		wl_fixed_t surface_x, wl_fixed_t surface_y) {
  status *s = data;
  edge *e;
  list *l;
  for (l = s->e_begin; l != NULL; l = l->n) {
    e = l->v;
    if(e->surface == surface){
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

static void wl_pointer_motion(void *data, struct wl_pointer *wl_pointer,
		uint32_t time, wl_fixed_t surface_x, wl_fixed_t surface_y) {
  status *s = data;
  int x,y;

  char *directions[] = {"prev", "next"};
  int dir;
  edge *e = s->current_edge;
  monitor *m = e->monitor;
  char command[256];
  uint32_t len;
  char *reply;


  if (s->double_hit > 0) {
    print_log(LOG_DEBUG, "We have already hit this edge %d times\n", s->double_hit);
    s->double_hit++;
    return;
  }
  if (s->double_hit == -1) {
    print_log(LOG_ERROR, "Received a motion event, but the pointer never entered\n");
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
  dir^=s->reverse;

  zwlr_virtual_pointer_v1_motion_absolute(m->virtual_pointer, 0,
					  x, y,
					  m->logical.width, m->logical.height);

  wl_display_roundtrip(s->display);

  sprintf(command, "workspace %s_on_output", directions[dir]);
  len = strlen(command);

  print_log(LOG_DEBUG, "Run command `%s\'\n", command);

  reply = ipc_single_command(s->sway_ipc_fd, IPC_COMMAND,
			     command, &len);
  print_log(LOG_DEBUG, "Command reply `%s\'\n", reply);

  free(reply);
  
  s->double_hit++;
}

static void wl_pointer_button(void *data, struct wl_pointer *wl_pointer,
		uint32_t serial, uint32_t time, uint32_t button, uint32_t state) {
  // Who cares
}

static void wl_pointer_axis(void *data, struct wl_pointer *wl_pointer,
		uint32_t time, uint32_t axis, wl_fixed_t value) {
	// Who cares
}

static void wl_pointer_frame(void *data, struct wl_pointer *wl_pointer) {
	// Who cares
}

static void wl_pointer_axis_source(void *data, struct wl_pointer *wl_pointer,
		uint32_t axis_source) {
	// Who cares
}

static void wl_pointer_axis_stop(void *data, struct wl_pointer *wl_pointer,
		uint32_t time, uint32_t axis) {
	// Who cares
}

static void wl_pointer_axis_discrete(void *data, struct wl_pointer *wl_pointer,
		uint32_t axis, int32_t discrete) {
	// Who cares
}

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





static void output_handle_geometry(void *data,
			 struct wl_output *wl_output,
			 int32_t x,
			 int32_t y,
			 int32_t physical_width,
			 int32_t physical_height,
			 int32_t subpixel,
			 const char *make,
			 const char *model,
				   int32_t transform){
  print_log(LOG_DEBUG,
	    "Found output. Make: %s, model: %s, geometry: %dx%d+%d+%d\n",
	    make, model, physical_width, physical_height, x, y);
  }




void output_handle_mode(void *data,
		     struct wl_output *wl_output,
		     uint32_t flags,
		     int32_t width,
		     int32_t height,
		       int32_t refresh){ }
  
void output_handle_done(void *data,
		       struct wl_output *wl_output){
  monitor *m = data;
  status *s = m->state;

  // We wait until the compositior send xdg-output events

  if(!m->initialized_logical) {
    return;
  }

  if(m->new_monitor) { 
    m->e1 = list_append(&s->e_begin, &s->e_end, sizeof(edge));
    m->e2 = list_append(&s->e_begin, &s->e_end, sizeof(edge));
    
    if (s->edge_orientation == EDGE_HORIZONTAL){
      if(init_edge(s, m, m->e1, ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP) < 0){
	print_log(LOG_ERROR, "Fail to allocate edges\n");
	return;
      }
      if(init_edge(s, m, m->e2, ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM) < 0){
	print_log(LOG_ERROR, "Fail to allocate edges\n");
	return;
      }

    } else {
      if(init_edge(s, m, m->e1, ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT) < 0){
	print_log(LOG_ERROR, "Fail to allocate edges\n");
	return;
      }
      if(init_edge(s, m, m->e2, ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT) < 0){
	print_log(LOG_ERROR, "Fail to allocate edges\n");
	return;
      }
    }
    
    m->new_monitor = false;
  }
  m->done_event = true;

  /*
    The core assumption is that each time an event is sent to SOME
    output, then the compositor sends events to ALL outputs.
    Therefore, we wait the last output to receive a done event.
  */
  /*
  for (int i = 0; i<s->monitor_len; ++i) {
    if ( ! s->m[i].done_event || ! s->m[i].initialized_logical ) {
      return;
    }
  }
  */
  // Do things
  
}
void output_handle_scale(void *data,
			struct wl_output *wl_output,
			int32_t factor){ }

void output_handle_name(void *data,
		       struct wl_output *wl_output,
		       const char *name) {
  printf("Output name %s", name);

}
void output_handle_description(void *data,
			      struct wl_output *wl_output,
			      const char *description){
  printf("Output descrtiption %s", description);
}

const struct wl_output_listener output_listener = {
  .geometry = output_handle_geometry,
  .mode = output_handle_mode,
  .done = output_handle_done,
  .name = output_handle_name,
  .description = output_handle_description,
  .scale = output_handle_scale
};


static void init_monitor(status *s, monitor *m, struct wl_registry *registry,
			 uint32_t name, uint32_t version) {
  m->state = s;
  m->registry_name = name;
  m->name = NULL;
  m->new_monitor = true;
  m->monitor_disconnected = false;

  m->initialized_logical = false;
  m->e1 = NULL;
  m->e2 = NULL;
  m->update_logical_size = false;
  m->update_logical_position = false;
  m->update_any_event = true;
  
  m->output = wl_registry_bind(registry, name, &wl_output_interface, 4);
  m->xdg_output = zxdg_output_manager_v1_get_xdg_output(s->output_manager, m->output);
  wl_output_add_listener(m->output, &output_listener, m);
  zxdg_output_v1_add_listener(m->xdg_output, &xdg_output_listener, m);
  m->virtual_pointer
    = zwlr_virtual_pointer_manager_v1_create_virtual_pointer_with_output(
      s->virtual_pointer_manager, s->seat, m->output);

  m->initialized = true;
}


static void destroy_monitor(monitor *m) {
  assert(m);
  assert(m->initialized);
  m->initialized = false;

  if (m->e1->initialized) {
    destroy_edge(m->e1);
  }
  if (m->e2->initialized) {
    destroy_edge(m->e2);
  }

  if (m->virtual_pointer) {
    zwlr_virtual_pointer_v1_destroy(m->virtual_pointer);
    m->virtual_pointer = NULL;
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
}



static void handle_global(void *data, struct wl_registry *registry,
		uint32_t name, const char *interface, uint32_t version) {
  status *state = data;
  if (strcmp(interface, wl_compositor_interface.name) == 0) {
    print_log(LOG_DEBUG, "We have a compositor!\n");
    state->compositor
      = wl_registry_bind(registry, name, &wl_compositor_interface, 4);
  }
  else if (strcmp(interface, wl_shm_interface.name) == 0) {
    state->shm
      = wl_registry_bind(registry, name, &wl_shm_interface, 1);
    init_shm_manager(&state->shm_m, state->shm);
  }
  else if (strcmp(interface, wl_output_interface.name) == 0) {
    print_log(LOG_DEBUG, "We have outputs!\n");
    monitor *m = list_append(&state->m_begin, &state->m_end, sizeof(monitor));
    init_monitor(state, m, registry, name, version);
    state->update_event = true;
  }
  else if (strcmp(interface, wl_seat_interface.name) == 0) {
    print_log(LOG_DEBUG, "We have a seat!\n");
    state->seat
      = wl_registry_bind(registry, name, &wl_seat_interface, 4);

    wl_seat_add_listener(state->seat, &seat_listener, state);
  }
  else if (strcmp(interface, zwlr_virtual_pointer_manager_v1_interface.name) == 0) {
    print_log(LOG_DEBUG, "We have Virtual Pointer!\n");
    state->virtual_pointer_manager
      = wl_registry_bind(registry, name, &zwlr_virtual_pointer_manager_v1_interface, 2);
  }
  /*
  else if (strcmp(interface, zwlr_output_manager_v1_interface.name) == 0) {
    print_log(LOG_DEBUG, "We have XDG output!\n");
    state->output_manager
      = wl_registry_bind(registry, name, &zwlr_output_manager_v1_interface, 1);
  }
  */
  else if (strcmp(interface, zwlr_layer_shell_v1_interface.name) == 0) {
    print_log(LOG_DEBUG, "We have layer_shell!\n");
    state->layer_shell = wl_registry_bind(registry, name,
					  &zwlr_layer_shell_v1_interface, version < 4 ? version : 4);
  }
  else if (strcmp(interface, zxdg_output_manager_v1_interface.name) == 0) {
    state->output_manager
      = wl_registry_bind(registry, name, &zxdg_output_manager_v1_interface, 3);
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


int init_status(status *s, options opt){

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

  s->m_begin = NULL;
  s->m_end = NULL;

  s->e_begin = NULL;
  s->e_end = NULL;

  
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

  // To retrive output information
  wl_display_roundtrip(s->display);

	
  return 0;

}



       
int main(int argc, char **argv) {
  options options = {
    .log_level = LOG_DEBUG,
    .edge_orientation = EDGE_HORIZONTAL,
    .reverse = false,
  };

	if(parse_options(argc, argv, &options) == -1){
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
