#ifndef _XDMA_PUBLIC_H_
#define _XDMA_PUBLIC_H_
#include <stdint.h>
#include <stddef.h>
#ifdef  __cplusplus
extern "C" {
#endif

#define MAX_DMA_SIZE (4 * 1024 * 1024) // 4MB
typedef void * xdma_handle;
#define C2H_CHANNEL_NUM 1
#define H2C_CHANNEL_NUM 1
#define EVENTS_CHANNEL_NUM 1
#define REG_BASE_LEN 0x1000 // Register base length
#define __DEBUG__ // Enable debug logs
#ifdef __DEBUG__
#define DEBUG_LOG(fmt, ...) printf("%s [Line %d]:" fmt, __FUNCTION__, __LINE__, ##__VA_ARGS__)
#endif
typedef struct 
{
	uint16_t ver_id;
	uint16_t device_id;
}xdma_name_info_t;


xdma_handle xdma_dev_init(uint32_t device_id);
int xdma_device_destroy(xdma_handle handle);
int xdma_dev_read(xdma_handle handle, int channel_id, char *buf, size_t size);
int xdma_dev_write(xdma_handle handle, int channel_id, const char *buf, size_t size);
int xdma_dev_reg_read(xdma_handle handle, uint32_t reg_addr, uint32_t *read_value);
int xdma_dev_reg_write(xdma_handle handle, uint32_t reg_addr, uint32_t write_value);
int xdma_get_device_id(xdma_handle handle,xdma_name_info_t* xdma_dev_info);
int xdma_register_usr_int(xdma_handle handle, uint32_t id, void (*usr_int)(void *), void *arg);
void xdma_get_usr_event(xdma_handle handle,uint32_t id);
#ifdef  __cplusplus
}
#endif  /* end of __cplusplus */
#endif // _XDMA_PUBLIC_H_
