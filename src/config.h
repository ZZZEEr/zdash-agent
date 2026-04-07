/*
 * config.h — 命令行参数与环境变量配置
 *
 * 优先级：命令行参数 > 环境变量 > 默认值
 *
 * 支持的参数：
 *   --server URL       上报地址（默认 http://127.0.0.1:8850）
 *   --interval N       采集间隔秒数（默认 30）
 *   --help             打印帮助
 *   --version          打印版本
 *
 * 环境变量：
 *   ZDASH_SERVER       同 --server
 *   ZDASH_INTERVAL     同 --interval
 */

#ifndef ZDASH_CONFIG_H
#define ZDASH_CONFIG_H

#define AGENT_VERSION    "0.1.0"
#define CFG_STR_MAX      256
#define CFG_DEFAULT_PORT 8850
#define CFG_DEFAULT_PATH "/api/v1/report"

typedef struct {
    char server_url[CFG_STR_MAX];    /* 原始 URL */
    char host[CFG_STR_MAX];          /* 解析出的 host（IP 或域名） */
    int  port;                       /* 解析出的端口 */
    char path[CFG_STR_MAX];          /* 解析出的路径 */
    int  interval;                   /* 采集间隔（秒） */
} config_t;

/*
 * 解析命令行参数和环境变量，填充 cfg。
 * 返回值：
 *   0  正常，继续运行
 *   1  已处理 --help 或 --version，调用者应 exit(0)
 *  -1  参数错误，调用者应 exit(1)
 */
int config_parse(config_t *cfg, int argc, char *argv[]);

#endif /* ZDASH_CONFIG_H */
