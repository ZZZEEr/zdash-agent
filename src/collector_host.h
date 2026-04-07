/*
 * collector_host.h — 主机基本信息采集
 *
 * 采集项：hostname, OS 发行版, kernel, arch, uptime, node_id
 * node_id 生成规则：取第一个非 lo 网卡的 MAC + hostname，
 *                   做简单哈希后格式化为 16 字节 hex 字符串，
 *                   首次写入 /etc/zdash/node_id，后续直接读取。
 */

#ifndef ZDASH_COLLECTOR_HOST_H
#define ZDASH_COLLECTOR_HOST_H

#define HOST_STR_MAX   128
#define NODE_ID_MAX    40

typedef struct {
    char  node_id[NODE_ID_MAX];       /* 持久化唯一标识 */
    char  hostname[HOST_STR_MAX];     /* 主机名 */
    char  os[HOST_STR_MAX];           /* 发行版描述，如 "Alpine Linux 3.19" */
    char  kernel[HOST_STR_MAX];       /* 内核版本，如 "6.6.30-0-lts" */
    char  arch[HOST_STR_MAX];         /* CPU 架构，如 "x86_64" */
    int   uptime_sec;                 /* 系统启动以来秒数 */
} host_info_t;

/*
 * 采集所有主机信息，结果写入 info。
 * 返回 0 成功，-1 有非致命错误（字段会用 fallback）。
 */
int collect_host(host_info_t *info);

#endif /* ZDASH_COLLECTOR_HOST_H */