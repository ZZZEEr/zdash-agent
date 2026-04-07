/*
 * collector_cpu.h — CPU 使用率与负载采集
 *
 * CPU 使用率计算原理：
 *   读取 /proc/stat 第一行 "cpu  user nice system idle iowait irq softirq steal"
 *   两次采样做差值：usage = 1 - (delta_idle / delta_total)
 *
 * 调用者需要保持 cpu_info_t 的生命周期跨两次采样，
 * 第一次调用返回的 usage_pct 为 0.0（无前值可比较）。
 */

#ifndef ZDASH_COLLECTOR_CPU_H
#define ZDASH_COLLECTOR_CPU_H

#include <stdint.h>

typedef struct {
    /* 上次采样的原始累计值（用于差值计算） */
    uint64_t prev_user;
    uint64_t prev_nice;
    uint64_t prev_system;
    uint64_t prev_idle;
    uint64_t prev_iowait;
    uint64_t prev_irq;
    uint64_t prev_softirq;
    uint64_t prev_steal;
    int      has_prev;    /* 是否已有前一次采样 */

    /* 最新结果 */
    int    count;         /* CPU 逻辑核心数 */
    double usage_pct;     /* 总 CPU 使用率 0-100 */
    double load_1;        /* 1 分钟负载均值 */
    double load_5;        /* 5 分钟负载均值 */
    double load_15;       /* 15 分钟负载均值 */
} cpu_info_t;

/*
 * 采集 CPU 信息。info 需在调用间保持（保存 prev 值）。
 * 首次调用前应 memset(info, 0, sizeof(*info))。
 * 返回 0 成功，-1 失败。
 */
int collect_cpu(cpu_info_t *info);

#endif /* ZDASH_COLLECTOR_CPU_H */