#pragma once
#include <sys/types.h>
struct timeval {
    time_t tv_sec;
    long tv_usec;
};
struct timespec {
    time_t tv_sec;
    long tv_nsec;
};
int gettimeofday(struct timeval *tv, void *tz);
int clock_gettime(int clk_id, struct timespec *tp);
#define CLOCK_REALTIME  0
#define CLOCK_MONOTONIC 4
