#include "list.h"

void *list_append(list **begin, list **end, size_t size) {
  struct list *new = malloc(sizeof(list));
  new->v = malloc(size);
  new->n = NULL;
  if (*begin == NULL) {
    *begin = new;
    *end = new;
    new->p = NULL;
  } else {
    (*end)->n = new;
    new->p = *end;
    *end = new;
  }
  return new->v;
}


void list_delete(list **begin, list **end, list *item) {
  free(item->v);
  if (item->p != NULL) {
    item->p->n = item->n;
  } else {
    *begin = item->n;
  }
  if (item->n != NULL) {
    item->n->p = item->p;
  } else {
    *end = item->p;
  }
  free(item);
}


int list_delete_object(list **begin, list **end, void *object) {
  for (list *i = *begin; i != NULL; i = i->n) {
    if (i->v == object) {
      list_delete(begin, end, i);
      return 0;
    }
  }
  return -1;
}


void *list_insert(list **begin, list **end, list *pos, size_t size) {
  if (*begin == NULL) {
    return list_append(begin, end, size);
  }

  struct list *new = malloc(sizeof(list));
  new->v = malloc(size);

  new->n = pos->n;
  new->p = pos;

  pos->n = new;
  new->n->p = new;

  if (*end == pos) {
    *end = new;
  }

  return new->v;
}

