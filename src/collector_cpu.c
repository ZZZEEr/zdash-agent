/*
 * collector_cpu.c — CPU 使用率与负载采集实现
 *
 * /proc/stat 首行格式（单位：jiffies，即 1/USER_HZ 秒）：
 *   cpu  user nice system idle iowait irq softirq steal [guest guest_nice]
 *
 * 各字段含义：
 *   user     — 用户态时间（不含 nice）
 *   nice     — 低优先级用户态时间
 *   system   — 内核态时间
 *   idle     — 空闲时间
 *   iowait   — 等待 IO 完成的时间
 *   irq      — 硬中断时间
 *   softirq  — 软中断时间
 *   steal    — 虚拟化环境被宿主机偷走的时间
 *
 * total = user + nice + system + idle + iowait + irq + softirq + steal
 * busy  = total - idle - iowait
 * usage = delta_busy / delta_total * 100
 *
 * CPU 核心数：统计 /proc/stat 中 "cpu0", "cpu1", ... 的行数
 *
 * /proc/loadavg 格式：
 *   0.12 0.34 0.56 1/234 5678
 *   load1 load5 load15 running/total lastpid
 */

#include "collector_cpu.h"

#include <stdio.h>
#include <string.h>
#include <stdint.h>

/* 解析 /proc/stat，更新采样值并计算使用率 */
static int parse_proc_stat(cpu_info_t *info)
{
    FILE *fp = fopen("/proc/stat", "r");
    if (!fp) return -1;

    char line[1024];
    uint64_t user = 0, nice = 0, sys = 0, idle = 0;
    uint64_t iowait = 0, irq = 0, softirq = 0, steal = 0;
    int cpu_count = 0;

    while (fgets(line, sizeof(line), fp)) {
        /*
         * 第一行是汇总行 "cpu  ..."
         * 后续行是每核 "cpu0 ...", "cpu1 ..." 等
         */
        if (strncmp(line, "cpu ", 4) == 0) {
            /* 汇总行：解析各字段
             * sscanf 可以处理多余空格 */
            sscanf(line + 4, "%llu %llu %llu %llu %llu %llu %llu %llu",
                   (unsigned long long *)&user,
                   (unsigned long long *)&nice,
                   (unsigned long long *)&sys,
                   (unsigned long long *)&idle,
                   (unsigned long long *)&iowait,
                   (unsigned long long *)&irq,
                   (unsigned long long *)&softirq,
                   (unsigned long long *)&steal);
        } else if (strncmp(line, "cpu", 3) == 0 && line[3] >= '0' && line[3] <= '9') {
            /* 每核行：只计数 */
            cpu_count++;
        }
    }
    fclose(fp);

    if (cpu_count == 0)
        cpu_count = 1; /* fallback */

    info->count = cpu_count;

    /* 计算使用率 */
    uint64_t cur_total = user + nice + sys + idle + iowait + irq + softirq + steal;
    uint64_t cur_idle  = idle + iowait;

    if (info->has_prev) {
        uint64_t prev_total = info->prev_user + info->prev_nice + info->prev_system
                            + info->prev_idle + info->prev_iowait
                            + info->prev_irq + info->prev_softirq + info->prev_steal;
        uint64_t prev_idle_total = info->prev_idle + info->prev_iowait;

        uint64_t d_total = cur_total - prev_total;
        uint64_t d_idle  = cur_idle - prev_idle_total;

        if (d_total > 0) {
            info->usage_pct = (double)(d_total - d_idle) / (double)d_total * 100.0;
        } else {
            info->usage_pct = 0.0;
        }
    } else {
        info->usage_pct = 0.0;
    }

    /* 保存当前值作为下次的前值 */
    info->prev_user    = user;
    info->prev_nice    = nice;
    info->prev_system  = sys;
    info->prev_idle    = idle;
    info->prev_iowait  = iowait;
    info->prev_irq     = irq;
    info->prev_softirq = softirq;
    info->prev_steal   = steal;
    info->has_prev     = 1;

    return 0;
}

/* 解析 /proc/loadavg */
static int parse_loadavg(cpu_info_t *info)
{
    FILE *fp = fopen("/proc/loadavg", "r");
    if (!fp) {
        info->load_1 = info->load_5 = info->load_15 = 0.0;
        return -1;
    }

    if (fscanf(fp, "%lf %lf %lf", &info->load_1, &info->load_5, &info->load_15) != 3) {
        info->load_1 = info->load_5 = info->load_15 = 0.0;
        fclose(fp);
        return -1;
    }
    fclose(fp);
    return 0;
}

/* ---- 公开 API ---- */

int collect_cpu(cpu_info_t *info)
{
    int r1 = parse_proc_stat(info);
    int r2 = parse_loadavg(info);
    return (r1 == 0 && r2 == 0) ? 0 : -1;
}