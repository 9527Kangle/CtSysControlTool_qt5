#include "waio.h"
#include <sys/stat.h>
tk_aio_t *tk_aio_init(uint32_t iodepth, char *dir, int ch_id)
{
    if (dir == NULL) // isnot exist
    {
        dir = ".";
    }
    tk_aio_t *phandle = NULL;
    int ret;
    phandle = (tk_aio_t *)malloc(sizeof(tk_aio_t));
    if (phandle == NULL)
        goto err;
    phandle->page_size = 512 * 1024; // 一次提交的大小
    phandle->ctx = 0;
    phandle->io_depth = iodepth;
    phandle->dir_path = dir;
    phandle->max_nr = 256;
    phandle->min_nr = 1;
    phandle->ch_id = ch_id;
    phandle->cur_depth = 0;
    phandle->fd = -1;

    ret = io_setup(iodepth, &(phandle->ctx));
    if (ret < 0)
    {
        perror("io_setup error");
        goto err;
    } /* setup I/O control block */
    memset(&(phandle->cb), 0, sizeof(struct iocb));
    return phandle;
err:
    return NULL;
}
static void Modify_Page_Size(tk_aio_t *phandle, uint32_t size)
{
    phandle->page_size = size;
}
void Close_File(tk_aio_t *phandle)
{
    if (NULL == phandle)
    {
        printf("--Close file error--\n");
        return;
    }
    
    close(phandle->fd);
    phandle->fd = -1;
}
int tk_aio_file_create(tk_aio_t *phandle, char *filename, size_t filesize)
{
    phandle->fd = open(filename, O_WRONLY | O_CREAT | O_DIRECT, 0644);
    if (phandle->fd < 0)
    {
        perror(" open file error!\n");
    }
    //int ret = fallocate(phandle->fd, 0, 0, filesize); /* 预先分配length*4096大小的文件 */
    phandle->cur_depth = 0;
    phandle->sup_depth = 0;
    strncpy(phandle->file_name, filename, 127);
    return 0;
}
int doreap(tk_aio_t *phandle)
{
    int i;
    struct timespec timeout;
    timeout.tv_sec = 0;
    timeout.tv_nsec = 100000000;
    int num_events;
ERR:
    num_events = io_getevents(phandle->ctx, phandle->min_nr, phandle->max_nr, phandle->events, &timeout); /* 获得异步I/O event个数 */
    if (num_events <= 0)
    {
        printf(" io_getevents error %s!! %p\n", strerror(-num_events), phandle);
        if (num_events == -4)
            goto ERR;
    }
    // CHECK_ERROR(num_events,-1,0,"io_getevents");

    // printf("Reaped %ld io_getevents", num_events);
    phandle->reap_counter = num_events + phandle->reap_counter; /* 将event个数汇总 */
    return num_events;                                          /* 返回本次获取的event个数 */
}

void reap(tk_aio_t *phandle, int counter)
{
    if (counter >= phandle->min_nr) /* 如果大于了min_nr才开始reap */
    {
        doreap(phandle);
    }
}
void reapremain(tk_aio_t *phandle, int length) /* 做最后的reap */
{
    while (phandle->reap_counter < length)
    {
        doreap(phandle);
    }
}

// 要写入 20MB数据，每次submit-page_size 个，
int submit_wr(tk_aio_t *phandle, void *data, uint64_t counter, size_t size)
{

    // submit_Write;
    struct iocb iocb; // 建立一个异步I/O需求
    struct iocb *iocbs = &iocb;

    /* void io_prep_pwrite(struct iocb *iocb, int fd, void *buf, size_t count, long long offset); */
    io_prep_pwrite(&iocb,
                   phandle->fd,
                   data,
                   phandle->page_size,
                   counter * size);
    iocb.data = data; // 将data传入这个io请求，get之后能拿到此data，进行释放。

    int res = io_submit(phandle->ctx, 1, &iocbs); /* 提交这个I/O不会堵塞 */
    if (res < 0)
    {
        printf("io_submit read error cur size %lu  %d\n", counter * size, res);
        return res;
    } //   CHECK_ERROR(ret,1,0,"io_submit");

    return 0;
}

// 要写入 20MB数据，每次submit-page_size 个，
int tk_aio_write_file_data(tk_aio_t *phandle, size_t filesize, void *data)
{
    phandle->reap_counter = 0;
    uint32_t counter = 0;
    int lenth = filesize / phandle->page_size;

    uint32_t sup_data = filesize % phandle->page_size;
    if (lenth)
    {

        for (counter = 0; counter < lenth; counter++)
        {
            submit_wr(phandle, (char *)data + counter * phandle->page_size, counter + phandle->cur_depth, phandle->page_size);
            reap(phandle, counter);
        }
    }
    phandle->cur_depth += lenth;
    reapremain(phandle, counter);
    if (sup_data)
    {
        submit_wr(phandle, (char *)data, phandle->cur_depth, phandle->page_size);
        phandle->sup_depth += 1;
        reapremain(phandle, phandle->sup_depth);
    }

    return 0;
}

int tk_aio_get_now_depth(tk_aio_t *phandle, char *filename, size_t filesize)
{

    return 0;
}
int tk_aio_destroy(tk_aio_t *phandle)
{
    if (!phandle)
    {
        printf("phandle is NULL\n");
        return 1;
    }
    free(phandle);
    return 0;
}

uint64_t tk_aio_get_size(tk_aio_t *phandle)
{
    // struct stat st;
    // if (-1 == fstat(phandle->fd, &st)) {
    //     perror("fstat");
    //     return 0;
    // }
    // return st.st_size;
    return (phandle->cur_depth + phandle->sup_depth) * phandle->page_size;
}
    