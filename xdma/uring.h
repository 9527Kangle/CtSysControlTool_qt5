#ifndef URING_H
#define URING_H


#define _GNU_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <assert.h>

#include <stdint.h>
#include <pthread.h>
#include <unistd.h> /* for syscall() */
#include <sys/syscall.h> /* for __NR_* definitions */
#include <liburing.h>
#include <fcntl.h>
#include <string.h>
#include <inttypes.h>

#include "uring_public.h"

typedef struct uring_type
{
    struct io_uring uRing;
    //struct iovec *iovecs;
    int Uringfd;
    uint64_t CurOffSet;
    uint16_t CurDepth;
}uring_info_t,*p_uring_info_t;


#endif // URING_H
