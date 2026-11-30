#pragma once
#include <stdint.h>

typedef int pid_t;
typedef unsigned int uid_t;
typedef unsigned int gid_t;
typedef long ssize_t;
typedef long off_t;
typedef long long off64_t;
typedef unsigned long ino_t;
typedef unsigned int mode_t;
typedef unsigned int nlink_t;
typedef long blksize_t;
typedef long blkcnt_t;
typedef long time_t;
typedef long clock_t;
typedef int clockid_t;
typedef unsigned long dev_t;
typedef unsigned int socklen_t;

/* pthread types (expected by orbis/_types/pthread.h) */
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
