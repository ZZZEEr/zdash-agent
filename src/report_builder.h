#ifndef ZDASH_REPORT_BUILDER_H
#define ZDASH_REPORT_BUILDER_H

#include "collector_host.h"
#include "collector_cpu.h"
#include "collector_mem.h"
#include "collector_disk.h"
#include "collector_net.h"

#define REPORT_BUF_SIZE 16384

int build_report_json(char *buf, int buf_size,
                      const host_info_t *host,
                      const cpu_info_t  *cpu,
                      const mem_info_t  *mem,
                      const disk_list_t *disks,
                      const net_list_t  *nets);

#endif
