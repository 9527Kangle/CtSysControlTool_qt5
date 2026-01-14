#ifndef __XDMA_LIB_H__
#define __XDMA_LIB_H__

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <pthread.h>

#include <fcntl.h>
#include <unistd.h>
#include "xdma_public.h"

#define MAX_FILE_NAME_LEN 64 // Maximum length for device file names
#define MAX_CHANNEL_ID 4 // Maximum number of channels per device
// Device structure for XDMA
// This structure holds the device name and file descriptor for the XDMA device.
// It is used to manage the device connection and operations.
// The file descriptor is used for reading and writing data to the device.
// The device name is typically in the format "/dev/xdmaX", where X is the device number.
// The structure is packed to ensure that there are no padding bytes between the members,
// which is important for memory efficiency and compatibility with the device driver.
// The structure is defined with a 1-byte packing alignment to minimize memory usage.
// The `xdma_dev_t` structure is used to represent a XDMA device in the system.
// It contains the device name and a file descriptor for accessing the device.
// The `dev_name` member is a pointer to a string that holds the name of the device,
// while the `fd` member is an integer that represents the file descriptor for the device.
#define XDMA_FILE_NAME              "/dev/xdma"     // Default XDMA device file name
#define XDMA_FILE_USER_NAME         "user"          // Default XDMA user file name
//#define XDMA_FILE_BYPASS_NAME       "bypass"        // Default XDMA bypass file name
#define XDMA_FILE_CTRL_NAME         "control"       // Default XDMA control file name
#define XDMA_FILE_C2H_NAME          "c2h"           // Default XDMA C2H file name
#define XDMA_FILE_H2C_NAME          "h2c"           // Default XDMA H2C file name
#define XDMA_FILE_EVENTS_NAME       "events"        // Default XDMA events file name

typedef void (*interr_t)(void *arg); // Type definition for user interrupt function
#pragma pack(1)
typedef struct {
    char dev_name[MAX_FILE_NAME_LEN]; // Device name
    int fd;         // File descriptor for the device
} xdma_dev_t;
typedef enum {
    XDMA_TYPE_USER,
//    XDMA_TYPE_BYPASS,
    XDMA_TYPE_CTRL,
    XDMA_TYPE_C2H,
    XDMA_TYPE_H2C,
    XDMA_TYPE_EVENTS
} xdma_file_type_t;
typedef struct {
    xdma_dev_t *user_ops_handle; // Handle for user operations
    char *base_addr; // Base address for memory-mapped I/O
    uint32_t base_addr_len; // Length of the base address
}user_handle_t;
typedef struct{
    interr_t int_call_back; // Array of user interrupt callbacks
    void *int_arg; // Array of arguments for user interrupt callbacks
    pthread_mutex_t int_mutex; // Mutex for synchronizing access to interrupts
    pthread_t int_tid; // Thread ID for the interrupt handling thread
    volatile uint32_t is_int_enabled; // Flag to indicate if interrupts are enabled
    xdma_dev_t *events_ops_handle; // Handle for events operations
}xdma_events_t;
typedef struct {
    xdma_dev_t *read_handle[MAX_CHANNEL_ID];  // Handle for reading data
    xdma_dev_t *write_handle[MAX_CHANNEL_ID]; // Handle for writing data
    xdma_dev_t *ctrl_handle;  // Handle for control operations
    user_handle_t *user_handle; // Handle for user operations
    //xdma_dev_t *bypass_handle; // Handle for bypass operations
    xdma_events_t *events_handle[EVENTS_CHANNEL_NUM]; // Handle for events
} xdma_file_info_t;
#pragma pack()


#endif // __XDMA_LIB_H__