#ifndef _TPOOL_H_
#define _TPOOL_H_

#include <stdio.h>
#include <pthread.h>

/* 任务 */
typedef struct tpool_work {
  void (*handler_routine)(void *); /* 任务函数指针 */
  void *arg; /* 任务函数参数 */
  struct tpool_work *next;
} tpool_work_t;

/* 线程池 */
typedef struct tpool {
  int num_threads;    /* 最大线程数 */
  int max_queue_size; /* 最大任务数 */

  int do_not_block_when_full; /* 任务队列满时是否阻塞 */

  pthread_t *threads; /* 线程信息 */

  int cur_queue_size;
  tpool_work_t *queue_head; /* 任务队列头 */
  tpool_work_t *queue_tail; /* 任务队列尾 */

  pthread_mutex_t queue_lock; /* 任务队列互斥量 */

  pthread_cond_t queue_not_full;  /* 任务队列条件变量-未满 */
  pthread_cond_t queue_not_empty; /* 任务队列条件变量-非空 */
  pthread_cond_t queue_empty;     /* 任务队列条件变量-空 */

  int queue_closed; /* 任务队列是否关闭 */
  int shutdown;     /* 线程池是否关闭 */
} tpool_t;

/* 初始化线程池 */
tpool_t *tpool_init(int num_worker_threads, int max_queue_size, int
    do_not_block_when_full);

/* 添加一个任务 */
int tpool_add_work(tpool_t *pool, void (*routine)(void *), void *arg);

/* 销毁线程池 */
int tpool_destroy(tpool_t *pool, int finish);

#endif
