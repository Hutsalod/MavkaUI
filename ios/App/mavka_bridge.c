#include <stdio.h>
#include <string.h>
#include "mavka_bridge.h"
#include "include/mavka/main.h"
#include "include/mavka/prystriy.h"

int mavka_run_file(const char *path) {
  ю8 аргументи[2];
  const char *argv0 = "mavka";
  аргументи[0].розмір = strlen(argv0);
  аргументи[0].дані = (п8 *)argv0;
  аргументи[1].розмір = strlen(path);
  аргументи[1].дані = (п8 *)path;
  int r = (int)почати_мавку_ю8_ю8(2, аргументи);
  fflush(stdout);
  fflush(stderr);
  return r;
}
