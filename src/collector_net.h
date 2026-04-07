/*
 * collector_net.h — 网络接口流量采集
 *
 * 解析 /proc/net/dev 获取每个接口的累计收发字节/包/错误数。
 * 可选：从 /sys/class/net/<iface>/address 读 MAC，
 *       通过 ioctl(SIOCGIFADDR) 读 IPv4 地址。
 */

#ifndef ZDASH_COLLECTOR_NET_H
#define ZDASH_COLLECTOR_NET_H

#include <stdint.h>

#define NET_MAX_IFACES  16
#define NET_STR_MAX     64

typedef struct {
    char    iface[NET_STR_MAX];      /* 接口名，如 "eth0" */
    int64_t rx_bytes;                /* 累计接收字节数 */
    int64_t tx_bytes;                /* 累计发送字节数 */
    int64_t rx_packets;              /* 累计接收包数 */
    int64_t tx_packets;              /* 累计发送包数 */
    int     rx_errors;               /* 累计接收错误 */
    int     tx_errors;               /* 累计发送错误 */
    char    ip_v4[NET_STR_MAX];      /* IPv4 地址（可选，可能为空） */
    char    mac[NET_STR_MAX];        /* MAC 地址（可选，可能为空） */
} net_info_t;

typedef struct {
    net_info_t ifaces[NET_MAX_IFACES];
    int        count;
} net_list_t;

/*
 * 采集网络信息。
 * 返回 0 成功，-1 失败。
 */
int collect_net(net_list_t *list);

#endif /* ZDASH_COLLECTOR_NET_H */