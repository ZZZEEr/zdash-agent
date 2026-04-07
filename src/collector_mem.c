/*
 * collector_mem.c — 内存信息采集实现
 *
 * /proc/meminfo 格式（每行）：
 *   FieldName:     12345 kB
 *
 * 关键字段：
 *   MemTotal     — 物理内存总量
 *   MemFree      — 完全空闲的内存
 *   MemAvailable — 估计可用内存（内核 3.14+，考虑了 cache 回收等）
 *   Buffers      — 块设备缓冲区
 *   Cached       — 页缓存（不含 SwapCached）
 *   SwapTotal    — Swap 总量
 *   SwapFree     — Swap 空闲量
 *
 * 如果 MemAvailable 不存在（老内核），估算为：
 *   MemFree + Buffers + Cached
 */

#include "collector_mem.h"

#include <stdio.h>
#include <string.h>

int collect_mem(mem_info_t *info)
{
    memset(info, 0, sizeof(*info));

    FILE *fp = fopen("/proc/meminfo", "r");
    if (!fp) return -1;

    char line[256];
    int  mem_free = 0;
    int  has_available = 0;

    /*
     * 逐行扫描，用 strncmp 匹配字段名（比 sscanf 整行匹配更稳健）。
     * 每个字段只需匹配一次，匹配后用 sscanf 从冒号后提取数值。
     */
    while (fgets(line, sizeof(line), fp)) {
        int val = 0;

        if (strncmp(line, "MemTotal:", 9) == 0) {
            sscanf(line + 9, "%d", &val);
            info->total_kb = val;
        } else if (strncmp(line, "MemFree:", 8) == 0) {
            sscanf(line + 8, "%d", &val);
            mem_free = val;
        } else if (strncmp(line, "MemAvailable:", 13) == 0) {
            sscanf(line + 13, "%d", &val);
            info->available_kb = val;
            has_available = 1;
        } else if (strncmp(line, "Buffers:", 8) == 0) {
            sscanf(line + 8, "%d", &val);
            info->buffers_kb = val;
        } else if (strncmp(line, "Cached:", 7) == 0) {
            /* 注意区分 "Cached:" 和 "SwapCached:" */
            sscanf(line + 7, "%d", &val);
            info->cached_kb = val;
        } else if (strncmp(line, "SwapTotal:", 10) == 0) {
            sscanf(line + 10, "%d", &val);
            info->swap_total_kb = val;
        } else if (strncmp(line, "SwapFree:", 9) == 0) {
            sscanf(line + 9, "%d", &val);
            info->swap_free_kb = val;
        }
    }
    fclose(fp);

    /* 如果内核太旧没有 MemAvailable，使用估算 */
    if (!has_available) {
        info->available_kb = mem_free + info->buffers_kb + info->cached_kb;
    }

    /* 派生字段 */
    info->used_kb = info->total_kb - info->available_kb;
    if (info->used_kb < 0) info->used_kb = 0;

    info->swap_used_kb = info->swap_total_kb - info->swap_free_kb;
    if (info->swap_used_kb < 0) info->swap_used_kb = 0;

    if (info->total_kb > 0) {
        info->usage_pct = (double)info->used_kb / (double)info->total_kb * 100.0;
    } else {
        info->usage_pct = 0.0;
    }

    return 0;
}