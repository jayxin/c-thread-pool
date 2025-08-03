#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "tpool.h"
#include "log.h"

/* 工作线程入口函数 */
void *tpool_thread(void *tpool);

/* 线程初始化 */
tpool_t *tpool_init(int num_worker_threads, int max_queue_size, int
    do_not_block_when_full) {
  int i, status;
  tpool_t *pool;

  LOG_MSG("init pool begin ...");

  /* 创建线程池结构体 */
  pool = (struct tpool *)malloc(sizeof(struct tpool));
  if (!pool) {
    LOG_MSG("Unable to malloc() thread pool!");
    return NULL;
  }

  pool->num_threads = num_worker_threads; // 工作线程个数
  pool->max_queue_size = max_queue_size; // 任务链表最大长度
  pool->do_not_block_when_full = do_not_block_when_full; // 任务链表满时是否等待

  /* 分配线程池的线程信息存放内存 */
  pool->threads = (pthread_t *)malloc(sizeof(pthread_t) * num_worker_threads);
  if (!(pool->threads)) {
    LOG_MSG("Unable to malloc() thread info array!");
    free(pool);
    return NULL;
  }

  /* 初始化任务链表 */
  pool->cur_queue_size = 0;
  pool->queue_head = NULL;
  pool->queue_tail = NULL;
  pool->queue_closed = 0;
  pool->shutdown = 0;

  // 初始化互斥变量, 条件变量, 用于线程之间的同步
  status = pthread_mutex_init(&(pool->queue_lock), NULL);
  if (status != 0) {
    LOG_MSG("pthread_mutex_init %s", strerror(status));
    return NULL;
  }

  status = pthread_cond_init(&(pool->queue_not_empty), NULL);
  if (status != 0) {
    LOG_MSG("pthread_cond_init %s", strerror(status));
    return NULL;
  }

  status = pthread_cond_init(&(pool->queue_not_full), NULL);
  if (status != 0) {
    LOG_MSG("pthread_cond_init %s", strerror(status));
    return NULL;
  }

  status = pthread_cond_init(&(pool->queue_empty), NULL);
  if (status != 0) {
    LOG_MSG("pthread_cond_init %s", strerror(status));
    return NULL;
  }

  /* 创建所有线程 */
  for (i = 0; i != num_worker_threads; i++) {
    status = pthread_create(&(pool->threads[i]), NULL, tpool_thread, (void *)pool);
    if (status != 0) {
      LOG_MSG("pthread_create %s", strerror(status));
      return NULL;
    }
    LOG_MSG("init pthread %d!", i);
  }

  LOG_MSG("init pool end!");

  return pool;
}

/* 添加一个任务 */
int tpool_add_work(tpool_t *pool, void (*routine)(void *), void *arg) {
  int status;
  tpool_work_t *workp; /* 当前任务 */

  status = pthread_mutex_lock(&pool->queue_lock);
  if (status != 0) {
    LOG_MSG("pthread mutex lock failure");
    return -1;
  }

  /* 采取独占的形式访问任务队列 */
  if ((pool->cur_queue_size == pool->max_queue_size) &&
      (pool->do_not_block_when_full)) {
    status = pthread_mutex_unlock(&pool->queue_lock);
    if (status != 0) {
      LOG_MSG("pthread mutex unlock failure");
      return -1;
    }
    return -1;
  }

  /* 任务队列已满, 等待任务队列释放空间 */
  while ((pool->cur_queue_size == pool->max_queue_size) &&
      (!(pool->shutdown || pool->queue_closed))) {
    status = pthread_cond_wait(&(pool->queue_not_full), &(pool->queue_lock));
    if (status != 0) {
      LOG_MSG("pthread cond wait failure");
      return -1;
    }
  }

  /* 线程池或者任务队列即将被关闭(销毁) */
  if (pool->shutdown || pool->queue_closed) {
    /* 释放对任务队列的独占 */
    status = pthread_mutex_unlock(&pool->queue_lock);
    if (status != 0) {
      LOG_MSG("pthread mutex unlock failure");
      return -1;
    }
    return -1;
  }

  /* 分配和填充任务结构体 */
  workp = (tpool_work_t *)malloc(sizeof(tpool_work_t));
  if (!workp) {
    LOG_MSG("unable to create work struct");
    return -1;
  }
  workp->handler_routine = routine;
  workp->arg = arg;
  workp->next = NULL;

  /* 将任务加入任务队列 */
  if (pool->cur_queue_size == 0) { /* 队列为空 */
    pool->queue_tail = pool->queue_head = workp;

    /* 满足条件, 队列非空, 进行广播 */
    status = pthread_cond_broadcast(&(pool->queue_not_empty));
    if (status != 0) {
      LOG_MSG("pthread broadcast error");
      return -1;
    }
  } else { /* 队列非空 */
    pool->queue_tail->next = workp;
    pool->queue_tail = workp;
  }
  pool->cur_queue_size++;

  /* 释放对任务队列的独占 */
  status = pthread_mutex_unlock(&pool->queue_lock);
  if (status != 0) {
    LOG_MSG("pthread mutex lock failure");
    return -1;
  }

  return 0;
}

/* 销毁线程池 */
int tpool_destroy(tpool_t *pool, int finish) {
  int i, status;
  tpool_work_t *cur; /* 当前工作线程 */

  LOG_MSG("destroy pool begin!\n");

  /* 释放对任务链表的独占 */
  status = pthread_mutex_lock(&(pool->queue_lock));
  if (status != 0) {
    LOG_MSG("pthread mutex lock failure\n");
    return -1;
  }

  /* 线程退出标记 */
  if (pool->queue_closed || pool->shutdown) {
    status = pthread_mutex_unlock(&(pool->queue_lock));
    if (status != 0) {
      LOG_MSG("pthread mutex unlock failure");
      return -1;
    }
    return 0;
  }

  /* 关闭任务队列, 禁止新任务加入任务队列 */
  pool->queue_closed = 1;
  if (finish) {
    /* 等待任务队列为空 */
    while (pool->cur_queue_size != 0) {
      status = pthread_cond_wait(&(pool->queue_empty), &(pool->queue_lock));
      if (status != 0) {
        LOG_MSG("pthread cond wait %d", status);
        return -1;
      }
    }
  }

  /* 设置线程池销毁标记 */
  pool->shutdown = 1;
  status = pthread_mutex_unlock(&(pool->queue_lock));
  if (status != 0) {
    LOG_MSG("pthread mutex unlock failure");
    return -1;
  }

  /* 等待所有已建立的线程退出 */
  status = pthread_cond_broadcast(&(pool->queue_not_empty));
  if (status != 0) {
    LOG_MSG("pthread cond broadcast %d", status);
    return -1;
  }

  status = pthread_cond_broadcast(&(pool->queue_not_full));
  if (status != 0) {
    LOG_MSG("pthread cond broadcast %d\n", status);
    return -1;
  }

  for (i = 0; i < pool->num_threads; i++) {
    status = pthread_join(pool->threads[i], NULL);
    if (status != 0) {
      LOG_MSG("pthread_join %d\n", status);
      return -1;
    }
  }

  /* 释放线程池所占的内存空间 */
  free(pool->threads);
  while (pool->queue_head != NULL) {
    cur = pool->queue_head;
    pool->queue_head = pool->queue_head->next;
    free(cur);
  }
  free(pool);

  LOG_MSG("destroy pool end!");

  return 0;
}

/* 工作线程入口函数 */
void *tpool_thread(void *tpool) {
  tpool_work_t *workp;
  tpool_t *pool = (struct tpool *)tpool;

  for (;;) {
    pthread_mutex_lock(&(pool->queue_lock));

    /* 任务队列为空且线程池未关闭, 则等待任务到来 */
    while ((pool->cur_queue_size == 0) && (!pool->shutdown)) {
      pthread_cond_wait(&(pool->queue_not_empty), &(pool->queue_lock));
    }

    /* 若线程池关闭, 则结束当前线程 */
    if (pool->shutdown) {
      pthread_mutex_unlock(&(pool->queue_lock));
      pthread_exit(NULL);
    }

    /* 任务队列非空, 从任务队列取出任务 */
    workp = pool->queue_head;
    pool->cur_queue_size--;
    if (pool->cur_queue_size == 0) {
      pool->queue_head = pool->queue_tail = NULL;
    } else {
      pool->queue_head = workp->next;
    }

    /* 任务队列未满 */
    if ((!pool->do_not_block_when_full) && \
        (pool->cur_queue_size == (pool->max_queue_size - 1))) {
      pthread_cond_broadcast(&(pool->queue_not_full));
    }

    /* 任务队列为空 */
    if (pool->cur_queue_size == 0) {
      pthread_cond_signal(&(pool->queue_empty));
    }
    pthread_mutex_unlock(&(pool->queue_lock));

    (*(workp->handler_routine))(workp->arg);
    free(workp);
  }

  return NULL;
}
