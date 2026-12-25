#ifndef THREADS_H
#define THREADS_H

#ifdef __wasm__
typedef int pthread_t;
typedef int pthread_mutex_t;
#define PTHREAD_MUTEX_INITIALIZER 0
static inline int pthread_mutex_init(pthread_mutex_t *m, void *a) { (void)a; *m = 0; return 0; }
static inline int pthread_mutex_lock(pthread_mutex_t *m) { (void)m; return 0; }
static inline int pthread_mutex_unlock(pthread_mutex_t *m) { (void)m; return 0; }
static inline int pthread_create(pthread_t *t, void *a, void *(*f)(void *), void *x) { (void)a; *t = 0; f(x); return 0; }
static inline int pthread_join(pthread_t t, void **r) { (void)t; (void)r; return 0; }
#else
#include <pthread.h>
#endif

#endif
