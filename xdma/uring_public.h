#ifndef __URING_PUBLIC_H__
#define __URING_PUBLIC_H__
#include <stdint.h>
#include <stddef.h>
#ifdef  __cplusplus
extern "C" {
#endif
#define IO_DEPTH 256
#define NORMAL_PAGE_SIZE (512*1024)
#define REGULARIODEPTH  128
typedef void * uring_handle;
enum
{
	RECV_MODE,
	SEND_MODE
};


uring_handle * InitUringInfo();
int CreatFile(uring_handle *handle,char *fileName);
void CloseFile(uring_handle *handle);
int GetSqeAndSubmitOnce(uring_handle * handle,void *data,uint32_t dataLen,uint16_t work_mode);
int WaitForComplete(uring_handle *handle, int needNum);
int WaitForRegularIodepthComplete(uring_handle *handle);
int FinalDataComplete(uring_handle *handle);
void destroyUring(uring_handle *handle);


#ifdef  __cplusplus
}
#endif  /* end of __cplusplus */
#endif /* __URING_PUBLIC_H__ */