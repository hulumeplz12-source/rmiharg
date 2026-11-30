#pragma once
#include <sys/types.h>
#define NULL ((void*)0)
#define STDIN_FILENO  0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
#define F_OK 0
#define X_OK 1
#define W_OK 2
#define R_OK 4
unsigned int sleep(unsigned int seconds);
int usleep(unsigned int usec);
ssize_t read(int fd, void *buf, size_t n);
ssize_t write(int fd, const void *buf, size_t n);
int close(int fd);
pid_t getpid(void);
uid_t getuid(void);
int access(const char *path, int mode);
int unlink(const char *path);
int chdir(const char *path);
char *getcwd(char *buf, size_t n);
