/* SPDX-License-Identifier: BSD-3-Clause */
/* Before every source (the Makefile's -include): the game has a variable named link (src/ram.h), and newlib's
   headers, stdio.h's own among them on KallistiOS, declare the C library's link(): the game's goes by another name */
#include <unistd.h>
#define link game_link
