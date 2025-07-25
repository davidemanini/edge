#ifndef LIST_H
#define LIST_H


#include <stdlib.h>


struct list;

typedef struct list {
  struct list *n;
  struct list *p;
  void *v;
} list;


void *list_append(list **begin, list **end, size_t size);

void *list_insert(list **begin, list **end, list *pos, size_t size);

void list_delete(list **begin, list **end, list *item);

int list_delete_object(list **begin, list **end, void *object);


#endif
