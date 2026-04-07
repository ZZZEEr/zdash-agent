/*
 * collector_mem.h — 内存信息采集
 *
 * 解析 /proc/meminfo 获取内存和 swap 信息。
 * 所有值以 KB 为单位（与 /proc/meminfo 原始单位一致）。
 *
 * used_kb 计算方式：total - available
 * usage_pct = used_kb / total_kb * 100
 */

#ifndef ZDASH_COLLECTOR_MEM_H
#define ZDASH_COLLECTOR_MEM_H

typedef struct {
    int    total_kb;       /* MemTotal */
    int    available_kb;   /* MemAvailable（内核 3.14+，否则用估算值） */
    int    used_kb;        /* total - available */
    int    buffers_kb;     /* Buffers */
    int    cached_kb;      /* Cached */
    int    swap_total_kb;  /* SwapTotal */
    int    swap_free_kb;   /* SwapFree */
    int    swap_used_kb;   /* swap_total - swap_free */
    double usage_pct;      /* 内存使用率 0-100 */
} mem_info_t;

/*
 * 采集内存信息。
 * 返回 0 成功，-1 失败（所有字段为 0）。
 */
int collect_mem(mem_info_t *info);

#endif /* ZDASH_COLLECTOR_MEM_H */