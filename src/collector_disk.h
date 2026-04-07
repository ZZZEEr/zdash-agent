#ifndef ZDASH_COLLECTOR_DISK_H
#define ZDASH_COLLECTOR_DISK_H

#include <stdint.h>

#define DISK_MAX_DISKS   16
#define DISK_STR_MAX     128

typedef struct {
    char    mount[DISK_STR_MAX];
    char    device[DISK_STR_MAX];
    char    fs_type[DISK_STR_MAX];
    int     total_mb;
    int     used_mb;
    int     avail_mb;
    double  usage_pct;
    int64_t io_read_kb;
    int64_t io_write_kb;
} disk_info_t;

typedef struct {
    disk_info_t disks[DISK_MAX_DISKS];
    int         count;
} disk_list_t;

int collect_disk(disk_list_t *list);

#endif
