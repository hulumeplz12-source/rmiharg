#pragma once
typedef struct { unsigned long long __p[4]; } pthread_mutex_t;
typedef struct { unsigned long long __p[1]; } pthread_mutexattr_t;
typedef struct { unsigned long long __p[6]; } pthread_cond_t;
typedef struct { unsigned long long __p[1]; } pthread_condattr_t;
typedef struct { unsigned long long __p[4]; } pthread_rwlock_t;
typedef struct { unsigned long long __p[1]; } pthread_rwlockattr_t;
typedef struct { unsigned long long __p[4]; } pthread_attr_t;
typedef struct { unsigned long long __p[4]; } pthread_barrier_t;
typedef struct { unsigned long long __p[1]; } pthread_barrierattr_t;
typedef unsigned long pthread_t;
typedef unsigned int  pthread_key_t;
typedef int           pthread_once_t;
#define PTHREAD_ONCE_INIT 0
#define PTHREAD_MUTEX_INITIALIZER { {0,0,0,0} }
int pthread_create(pthread_t *t, const pthread_attr_t *a, void *(*fn)(void*), void *arg);
int pthread_join(pthread_t t, void **ret);
int pthread_detach(pthread_t t);
int pthread_mutex_init(pthread_mutex_t *m, const pthread_mutexattr_t *a);
int pthread_mutex_destroy(pthread_mutex_t *m);
int pthread_mutex_lock(pthread_mutex_t *m);
int pthread_mutex_unlock(pthread_mutex_t *m);
int pthread_mutex_trylock(pthread_mutex_t *m);
int pthread_cond_init(pthread_cond_t *c, const pthread_condattr_t *a);
int pthread_cond_destroy(pthread_cond_t *c);
int pthread_cond_wait(pthread_cond_t *c, pthread_mutex_t *m);
int pthread_cond_signal(pthread_cond_t *c);
int pthread_cond_broadcast(pthread_cond_t *c);
int pthread_once(pthread_once_t *o, void (*fn)(void));
int pthread_key_create(pthread_key_t *k, void (*destructor)(void*));
int pthread_key_delete(pthread_key_t k);
void *pthread_getspecific(pthread_key_t k);
int pthread_setspecific(pthread_key_t k, const void *v);
int pthread_attr_init(pthread_attr_t *a);
int pthread_attr_destroy(pthread_attr_t *a);
int pthread_attr_setstacksize(pthread_attr_t *a, size_t stacksize);
pthread_t pthread_self(void);
int pthread_equal(pthread_t a, pthread_t b);
