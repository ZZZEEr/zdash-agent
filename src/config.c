/*
 * config.c — 配置解析实现
 *
 * URL 解析规则（只支持 http，不支持 https）：
 *   http://host:port/path
 *   http://host:port          → path 默认 /api/v1/report
 *   http://host/path          → port 默认 8850
 *   http://host               → port 8850, path /api/v1/report
 *   host:port                 → 无 scheme 也接受
 */

#include "config.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* 打印帮助信息 */
static void print_help(const char *prog)
{
    printf("ZDash Agent %s\n\n", AGENT_VERSION);
    printf("Usage: %s [OPTIONS]\n\n", prog);
    printf("Options:\n");
    printf("  --server URL      Server URL (default: http://127.0.0.1:8850)\n");
    printf("  --interval N      Report interval in seconds (default: 30)\n");
    printf("  --help            Show this help\n");
    printf("  --version         Show version\n\n");
    printf("Environment variables:\n");
    printf("  ZDASH_SERVER      Same as --server\n");
    printf("  ZDASH_INTERVAL    Same as --interval\n");
}

/*
 * 从 URL 字符串解析出 host, port, path
 * 输入示例: "http://192.168.1.1:8850/api/v1/report"
 */
static int parse_url(config_t *cfg)
{
    const char *url = cfg->server_url;

    /* 跳过 "http://" */
    if (strncmp(url, "http://", 7) == 0) {
        url += 7;
    }

    /*
     * 此时 url 指向 "host:port/path" 或 "host/path" 或 "host:port" 或 "host"
     * 策略：找第一个 '/' 分割 host:port 和 path
     *       在 host:port 部分找 ':' 分割 host 和 port
     */

    /* 找 path 起始位置 */
    const char *slash = strchr(url, '/');
    size_t hostport_len;

    if (slash) {
        hostport_len = (size_t)(slash - url);
        snprintf(cfg->path, sizeof(cfg->path), "%.255s", slash);
    } else {
        hostport_len = strlen(url);
        snprintf(cfg->path, sizeof(cfg->path), "%.255s", CFG_DEFAULT_PATH);
    }

    /* 提取 host:port 部分到临时 buffer */
    char hostport[CFG_STR_MAX];
    if (hostport_len >= sizeof(hostport))
        hostport_len = sizeof(hostport) - 1;
    memcpy(hostport, url, hostport_len);
    hostport[hostport_len] = '\0';

    /* 在 hostport 中找 ':' */
    char *colon = strchr(hostport, ':');
    if (colon) {
        *colon = '\0';
        snprintf(cfg->host, sizeof(cfg->host), "%.255s", hostport);
        cfg->port = atoi(colon + 1);
        if (cfg->port <= 0 || cfg->port > 65535)
            cfg->port = CFG_DEFAULT_PORT;
    } else {
        snprintf(cfg->host, sizeof(cfg->host), "%.255s", hostport);
        cfg->port = CFG_DEFAULT_PORT;
    }

    /* 验证 host 不为空 */
    if (cfg->host[0] == '\0') {
        fprintf(stderr, "[error] invalid server URL: %s\n", cfg->server_url);
        return -1;
    }

    return 0;
}

int config_parse(config_t *cfg, int argc, char *argv[])
{
    /* 设置默认值 */
    snprintf(cfg->server_url, sizeof(cfg->server_url),
             "http://127.0.0.1:%d", CFG_DEFAULT_PORT);
    cfg->interval = 30;
    cfg->host[0]  = '\0';
    cfg->path[0]  = '\0';
    cfg->port     = CFG_DEFAULT_PORT;

    /* 1. 先读环境变量（低优先级） */
    const char *env_server = getenv("ZDASH_SERVER");
    if (env_server && env_server[0] != '\0') {
        snprintf(cfg->server_url, sizeof(cfg->server_url), "%.255s", env_server);
    }

    const char *env_interval = getenv("ZDASH_INTERVAL");
    if (env_interval && env_interval[0] != '\0') {
        int v = atoi(env_interval);
        if (v > 0) cfg->interval = v;
    }

    /* 2. 再读命令行参数（高优先级，覆盖环境变量） */
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_help(argv[0]);
            return 1;
        }
        if (strcmp(argv[i], "--version") == 0 || strcmp(argv[i], "-v") == 0) {
            printf("zdash-agent %s\n", AGENT_VERSION);
            return 1;
        }
        if (strcmp(argv[i], "--server") == 0 || strcmp(argv[i], "-s") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "[error] --server requires a URL argument\n");
                return -1;
            }
            i++;
            snprintf(cfg->server_url, sizeof(cfg->server_url), "%.255s", argv[i]);
            continue;
        }
        if (strcmp(argv[i], "--interval") == 0 || strcmp(argv[i], "-i") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "[error] --interval requires a number argument\n");
                return -1;
            }
            i++;
            int v = atoi(argv[i]);
            if (v <= 0) {
                fprintf(stderr, "[error] interval must be positive: %s\n", argv[i]);
                return -1;
            }
            cfg->interval = v;
            continue;
        }
        fprintf(stderr, "[error] unknown option: %s\n", argv[i]);
        fprintf(stderr, "Try '%s --help' for usage.\n", argv[0]);
        return -1;
    }

    /* 3. 解析 URL → host, port, path */
    return parse_url(cfg);
}
