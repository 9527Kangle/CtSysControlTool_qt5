#ifndef __TK_AIO_OPS_H_
#define __TK_AIO_OPS_H_

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>

#include <stdint.h>
#include <pthread.h>
#include <unistd.h> /* for syscall() */ 
#include <sys/syscall.h> /* for __NR_* definitions */ 
#include <libaio.h> 
#include <fcntl.h> /* O_RDWR */ 
#include <string.h> /* memset() */ 
#include <inttypes.h>

// libaio 的一层封装，更加方便操作和管理。
#define IO_DEPTH 256
#define NORMAL_PAGE_SIZE (512*1024)
#ifdef  __cplusplus
extern "C" {
#endif
typedef struct aio_type
{
	char file_name[128]; 
    int ch_id;
    char* dir_path;
    uint32_t io_depth;
    uint32_t page_size;
    size_t min_nr;
    size_t max_nr;
    size_t reap_counter;
    struct iocb cb; 
	struct iocb **cbsp;
	struct iocb *cbs[IO_DEPTH];
	struct io_event events[IO_DEPTH];
    io_context_t ctx;
    int fds[128]; // 最大128个文件
    int fd;
    uint64_t cur_depth;
    uint64_t sup_depth;
}tk_aio_t,*p_tk_aio_t;

tk_aio_t* tk_aio_init(uint32_t iodepth,char* dir,int ch_id);
int tk_aio_write_file_data(tk_aio_t *phandle, size_t filesize, void *data);
int tk_aio_get_now_depth(tk_aio_t* phandle,char* filename,size_t filesize);
int tk_aio_destroy(tk_aio_t *phandle);
int tk_aio_file_create(tk_aio_t *phandle, char *filename, size_t filesize);
void Close_File(tk_aio_t *phandle);
uint64_t tk_aio_get_size(tk_aio_t *phandle);


#ifdef  __cplusplus
}
#endif  /* end of __cplusplus */
#endif // header,this file
