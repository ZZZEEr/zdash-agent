/*
 * main.c — ZDash Agent 正式主循环
 *
 * 流程：
 *   1. 解析命令行参数 / 环境变量
 *   2. 打印启动 banner
 *   3. 首次 CPU 采样（建立差值基线）
 *   4. 主循环：
 *      a. sleep(interval)
 *      b. 采集所有数据
 *      c. 组装 JSON
 *      d. HTTP POST 上报
 *      e. 打印日志（成功/失败）
 *   5. 收到 SIGTERM/SIGINT 优雅退出
 */

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>

#include "config.h"
#include "collector_host.h"
#include "collector_cpu.h"
#include "collector_mem.h"
#include "collector_disk.h"
#include "collector_net.h"
#include "report_builder.h"
#include "http_post.h"

/* 全局退出标志，信号处理函数设置 */
static volatile sig_atomic_t g_running = 1;

static void signal_handler(int sig)
{
    (void)sig;
    g_running = 0;
}

static void setup_signals(void)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = signal_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT,  &sa, NULL);
}

static void print_banner(const config_t *cfg)
{
    fprintf(stderr,
        "======================================\n"
        "  ZDash Agent %s\n"
        "======================================\n"
        "  Server : %.128s:%d%.128s\n"
        "  Interval: %d seconds\n"
        "======================================\n",
        AGENT_VERSION,
        cfg->host, cfg->port, cfg->path,
        cfg->interval);
}

/*
 * 获取当前时间字符串，格式 HH:MM:SS
 * 写入固定 buffer，零堆分配
 */
static const char *time_str(void)
{
    static char buf[16];
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    snprintf(buf, sizeof(buf), "%02d:%02d:%02d",
             tm.tm_hour, tm.tm_min, tm.tm_sec);
    return buf;
}

int main(int argc, char *argv[])
{
    /* 1. 解析配置 */
    config_t cfg;
    int cfg_ret = config_parse(&cfg, argc, argv);
    if (cfg_ret > 0) return 0;   /* --help / --version */
    if (cfg_ret < 0) return 1;   /* 参数错误 */

    /* 2. 安装信号处理 */
    setup_signals();

    /* 3. 打印 banner */
    print_banner(&cfg);

    /* 4. 首次 CPU 采样（建立基线） */
    cpu_info_t cpu;
    memset(&cpu, 0, sizeof(cpu));
    collect_cpu(&cpu);
    fprintf(stderr, "[%s] CPU baseline sample taken\n", time_str());

    /* 5. 主循环 */
    unsigned long report_count = 0;

    while (g_running) {
        /* 可中断的 sleep：每秒检查一次 g_running */
        for (int i = 0; i < cfg.interval && g_running; i++) {
            sleep(1);
        }

        if (!g_running) break;

        /* 采集所有数据 */
        host_info_t host;
        mem_info_t  mem;
        disk_list_t disks;
        net_list_t  nets;

        collect_host(&host);
        collect_cpu(&cpu);      /* cpu 保持跨调用（差值计算） */
        collect_mem(&mem);
        collect_disk(&disks);
        collect_net(&nets);

        /* 组装 JSON */
        char json_buf[REPORT_BUF_SIZE];
        int json_len = build_report_json(json_buf, (int)sizeof(json_buf),
                                          &host, &cpu, &mem, &disks, &nets);

        if (json_len < 0) {
            fprintf(stderr, "[%s] ERROR: JSON buffer overflow, skipping\n",
                    time_str());
            continue;
        }

        /* HTTP POST 上报 */
        int status = http_post(cfg.host, cfg.port, cfg.path,
                                json_buf, json_len);

        report_count++;

        if (status == 200) {
            fprintf(stderr, "[%s] #%lu reported OK (%d bytes)\n",
                    time_str(), report_count, json_len);
        } else if (status > 0) {
            fprintf(stderr, "[%s] #%lu server returned HTTP %d\n",
                    time_str(), report_count, status);
        } else {
            fprintf(stderr, "[%s] #%lu report FAILED (err=%d)\n",
                    time_str(), report_count, status);
        }
    }

    fprintf(stderr, "[%s] shutting down (%lu reports sent)\n",
            time_str(), report_count);
    return 0;
}
