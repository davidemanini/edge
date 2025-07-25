#include "shm_common.h"

#include <stdio.h>

#define __USE_GNU

#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/shm.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#include <wayland-client-protocol.h>

#include "list.h"


static void randname(char *buf) {
  struct timespec ts;
  clock_gettime(CLOCK_REALTIME, &ts);
  long r = ts.tv_nsec;
  for (int i = 0; i < 6; ++i) {
    buf[i] = 'A' + (r & 15) + (r & 16) * 2;
    r >>= 5;
  }
}

static int create_shm_file(void) {
  int retries = 100;
  do {
    char name[] = "/wl_shm-XXXXXX";
    randname(name + sizeof(name) - 7);
    --retries;
    int fd = shm_open(name, O_RDWR | O_CREAT | O_EXCL, 0600);
    if (fd >= 0) {
      shm_unlink(name);
      return fd;
    }
  } while (retries > 0 && errno == EEXIST);
  return -1;
}

int init_shm_manager(shm_manager *m, struct wl_shm *shm) {
  m->shm = shm;
  m->b_begin = NULL;
  m->b_end = NULL;
  m->fd = create_shm_file();
  assert(m->fd >= 0);

  // Start with 1MB of memory
  m->allocated_memory = 1024 * 1024;
  ftruncate(m->fd, m->allocated_memory);
  m->m = mmap(NULL, m->allocated_memory, PROT_READ | PROT_WRITE, MAP_SHARED,
              m->fd, 0);

  assert(m->m != MAP_FAILED);

  m->pool = wl_shm_create_pool(shm, m->fd, m->allocated_memory);

  assert(m->pool);

  return 0;
}

int destroy_shm_manager(shm_manager *m) {
  assert(m->b_begin == NULL);

  wl_shm_pool_destroy(m->pool);
  munmap(m->m, m->allocated_memory);
  close(m->fd);

  return 0;
}

int destroy_wl_buffer(shm_manager *m, struct wl_buffer *wl_b) {
  for (list *i = m->b_begin; i != m->b_end; i = i->n) {
    buffer_memory *b = i->v;
    if (b->wl_b == wl_b) {
      wl_buffer_destroy(wl_b);
      list_delete(&m->b_begin, &m->b_end, i);
      return 0;
    }
  }

  return -1;
}

void *get_buffer(shm_manager *m, struct wl_buffer *wl_b) {
  for (list *i = m->b_begin; i != NULL; i = i->n) {
    buffer_memory *b = i->v;
    if (b->wl_b == wl_b) {
      return m->m + b->offset;
    }
  }
  return NULL;
}

struct wl_buffer *create_wl_buffer(shm_manager *m, int width, int height,
                                   enum wl_shm_format format, void **buf) {

  // WE ASSUME THAT THE PIXEL FORMAT IS 32 BITS!!!

  int depth = 4;

  int stride = width * depth;

  int size = stride * height * 2;

  int offset = 0;

  buffer_memory *b = NULL;

  list *i;
  for (i = m->b_begin; i != m->b_end; i = i->n) {
    buffer_memory *b_old = i->v;
    if (size + offset <= b_old->offset) {
      b = list_insert(&m->b_begin, &m->b_end, i->p, sizeof *b);
      break;
    }
    offset = b_old->offset + b_old->size;
  }

  if (b == NULL) {
    if (offset + size > m->allocated_memory) {
      int old_size = m->allocated_memory;

      // Allocates multiple of MBs

      m->allocated_memory = (((offset + size) >> 20) + 1) << 20;
      m->m = mremap(m->m, old_size, m->allocated_memory, MREMAP_MAYMOVE);
      wl_shm_pool_resize(m->pool, m->allocated_memory);
    }
    b = list_append(&m->b_begin, &m->b_end, sizeof *b);
  }

  b->w = width;
  b->h = height;
  b->stride = stride;
  b->depth = depth;

  b->offset = offset;
  b->size = size;

  b->wl_b = wl_shm_pool_create_buffer(m->pool, b->offset, b->w, b->h, b->stride,
                                      format);

  if (buf != NULL) {
    *buf = m->m + offset;
  }
  return b->wl_b;
}
