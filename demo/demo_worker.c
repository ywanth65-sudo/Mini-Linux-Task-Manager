#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

int main(int argc, char **argv) {
  if (argc != 2)
    goto usage;
  printf("demo_worker %s  PID %d\n", argv[1], getpid());
  fflush(stdout);
  if (!strcmp(argv[1], "cpu")) {
    volatile unsigned x = 1;
    for (;;) {
      for (unsigned i = 0; i < 10000000; i++)
        x = x * 1664525u + 1013904223u;
      nanosleep(&(struct timespec){0, 1000000}, NULL);
    }
  }
  if (!strcmp(argv[1], "mem")) {
    size_t size = 100u * 1024 * 1024;
    volatile unsigned char *buf = malloc(size);
    if (!buf)
      return 1;
    for (size_t i = 0; i < size; i += 4096)
      buf[i] = 1;
    sleep(300);
    free((void *)buf);
    return 0;
  }
  if (!strcmp(argv[1], "sleep")) {
    sleep(300);
    return 0;
  }
  if (!strcmp(argv[1], "zombie")) {
    pid_t child = fork();
    if (child < 0) {
      perror("fork");
      return 1;
    }
    if (!child)
      _exit(0);
    printf("Child %d will be reaped in 30 seconds\n", child);
    fflush(stdout);
    sleep(30);
    while (waitpid(child, NULL, 0) < 0)
      if (errno != EINTR)
        return 1;
    return 0;
  }
usage:
  fprintf(stderr, "Usage: ./demo_worker cpu|mem|sleep|zombie\n");
  return 2;
}
