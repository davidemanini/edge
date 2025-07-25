#ifndef SHM_COMMON_H
#define SHM_COMMON_H

#include <wayland-client-core.h>
#include <wayland-client-protocol.h>

#include "list.h"


typedef struct {
  int w, h, stride, depth;
  int offset, size;
  struct wl_buffer *wl_b;
} buffer_memory;

typedef struct {
  struct wl_shm *shm;
  struct wl_shm_pool *pool;
  int fd;
  int allocated_memory;
  void *m;
  list *b_begin, *b_end;
} shm_manager;

int init_shm_manager(shm_manager *m, struct wl_shm *shm);

int destroy_shm_manager(shm_manager *m);

struct wl_buffer *create_wl_buffer(shm_manager *m, int width, int height,
                                   enum wl_shm_format format, void **b);

int destroy_wl_buffer(shm_manager *m, struct wl_buffer *wl_b);

void *get_buffer(shm_manager *m, struct wl_buffer *wl_b);

#endif
