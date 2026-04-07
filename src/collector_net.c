#include "collector_net.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <net/if.h>
#include <arpa/inet.h>
#include <netinet/in.h>

static void trim_nl(char *s)
{
    int len = (int)strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r'))
        s[--len] = '\0';
}

/*
 * 从 /proc/net/dev 的一行中安全提取接口名（最多 max_len-1 字符）
 * 输入 line 已被 ':' 截断，iface_name 可能有前导空格
 */
static void safe_copy_iface(char *dst, size_t dst_cap, const char *src)
{
    while (*src == ' ') src++;
    size_t len = strlen(src);
    if (len >= dst_cap) len = dst_cap - 1;
    memcpy(dst, src, len);
    dst[len] = '\0';
}

static void read_mac(const char *iface, char *mac, size_t cap)
{
    mac[0] = '\0';

    /* iface 最多 IFNAMSIZ(16) 字符，path 足够 */
    char path[48];
    snprintf(path, sizeof(path), "/sys/class/net/%.15s/address", iface);

    FILE *fp = fopen(path, "r");
    if (fp) {
        char tmp[32];
        tmp[0] = '\0';
        if (fgets(tmp, (int)sizeof(tmp), fp)) {
            trim_nl(tmp);
            snprintf(mac, cap, "%.31s", tmp);
        }
        fclose(fp);
    }
}

static void read_ipv4(const char *iface, char *ipbuf, size_t cap)
{
    ipbuf[0] = '\0';

    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) return;

    struct ifreq ifr;
    memset(&ifr, 0, sizeof(ifr));
    /* IFNAMSIZ 是 16，用 %.15s 保证不溢出 */
    snprintf(ifr.ifr_name, IFNAMSIZ, "%.15s", iface);

    if (ioctl(fd, SIOCGIFADDR, &ifr) == 0) {
        struct sockaddr_in *sin = (struct sockaddr_in *)&ifr.ifr_addr;
        const char *addr = inet_ntoa(sin->sin_addr);
        if (addr)
            snprintf(ipbuf, cap, "%.63s", addr);
    }
    close(fd);
}

int collect_net(net_list_t *list)
{
    memset(list, 0, sizeof(*list));

    FILE *fp = fopen("/proc/net/dev", "r");
    if (!fp) return -1;

    char line[512];

    /* 跳过两行表头 */
    if (!fgets(line, (int)sizeof(line), fp)) { fclose(fp); return -1; }
    if (!fgets(line, (int)sizeof(line), fp)) { fclose(fp); return -1; }

    while (fgets(line, (int)sizeof(line), fp) && list->count < NET_MAX_IFACES) {
        char *colon = strchr(line, ':');
        if (!colon) continue;
        *colon = '\0';

        /* 安全提取接口名，限制在 NET_STR_MAX 以内 */
        char ifname[NET_STR_MAX];
        safe_copy_iface(ifname, sizeof(ifname), line);

        if (ifname[0] == '\0') continue;

        /* 解析数值 */
        char *data = colon + 1;
        unsigned long long vals[16];
        memset(vals, 0, sizeof(vals));

        int n = sscanf(data,
            "%llu %llu %llu %llu %llu %llu %llu %llu "
            "%llu %llu %llu %llu %llu %llu %llu %llu",
            &vals[0], &vals[1], &vals[2],  &vals[3],
            &vals[4], &vals[5], &vals[6],  &vals[7],
            &vals[8], &vals[9], &vals[10], &vals[11],
            &vals[12], &vals[13], &vals[14], &vals[15]);

        if (n < 10) continue;

        net_info_t *ni = &list->ifaces[list->count];

        /* 用已截断的 ifname 拷贝，编译器不会警告 */
        memcpy(ni->iface, ifname, sizeof(ni->iface));
        ni->iface[sizeof(ni->iface) - 1] = '\0';

        ni->rx_bytes   = (int64_t)vals[0];
        ni->rx_packets = (int64_t)vals[1];
        ni->rx_errors  = (int)vals[2];
        ni->tx_bytes   = (int64_t)vals[8];
        ni->tx_packets = (int64_t)vals[9];
        ni->tx_errors  = (int)vals[10];

        read_mac(ifname, ni->mac, sizeof(ni->mac));
        read_ipv4(ifname, ni->ip_v4, sizeof(ni->ip_v4));

        list->count++;
    }
    fclose(fp);

    return 0;
}
