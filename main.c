#include "tpool.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

void thread(void *arg) {
  char *ptr = (char *)arg;
  printf("hello world! %s\n", ptr);
}

int main(int argc, char *argv[]) {
  tpool_t *pool;
  int i;

  pool = tpool_init(10, 200, 1);

  for (i = 0; i < 300; i++) {
    tpool_add_work(pool, thread, "test!");
  }
  sleep(3);
  tpool_destroy(pool, 1);

  return EXIT_SUCCESS;
}
