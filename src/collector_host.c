/*
 * collector_host.c — 主机基本信息采集实现
 */

#include "collector_host.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/utsname.h>
#include <sys/stat.h>
#include <errno.h>

#define NODE_ID_DIR   "/etc/zdash"
#define NODE_ID_PATH  "/etc/zdash/node_id"

static void trim_trailing(char *s)
{
    int len = (int)strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r' || s[len - 1] == ' '))
        s[--len] = '\0';
}

/* 去掉首尾引号 */
static void strip_quotes(char *s)
{
    size_t l = strlen(s);
    if (l >= 2 && s[0] == '"' && s[l - 1] == '"') {
        memmove(s, s + 1, l - 2);
        s[l - 2] = '\0';
    }
}

/*
 * 安全地从 "KEY=value" 行中提取 value 到 dst（最多 dst_cap-1 字节）
 * 自动去除引号和换行
 */
static void extract_value(const char *line, int key_len, char *dst, size_t dst_cap)
{
    const char *val = line + key_len;
    size_t vlen = strlen(val);

    /* 限制拷贝长度 */
    if (vlen >= dst_cap)
        vlen = dst_cap - 1;

    memcpy(dst, val, vlen);
    dst[vlen] = '\0';

    trim_trailing(dst);
    strip_quotes(dst);
}

static void read_os_release(char *out, size_t cap)
{
    FILE *fp = fopen("/etc/os-release", "r");
    if (!fp) {
        snprintf(out, cap, "Linux");
        return;
    }

    char line[256];
    char pretty[HOST_STR_MAX];
    char name[HOST_STR_MAX];
    char version[HOST_STR_MAX];

    pretty[0] = '\0';
    name[0] = '\0';
    version[0] = '\0';

    while (fgets(line, (int)sizeof(line), fp)) {
        if (strncmp(line, "PRETTY_NAME=", 12) == 0) {
            extract_value(line, 12, pretty, sizeof(pretty));
        } else if (strncmp(line, "NAME=", 5) == 0) {
            extract_value(line, 5, name, sizeof(name));
        } else if (strncmp(line, "VERSION=", 8) == 0) {
            extract_value(line, 8, version, sizeof(version));
        }
    }
    fclose(fp);

    if (pretty[0]) {
        snprintf(out, cap, "%.*s", (int)(cap - 1), pretty);
    } else if (name[0] && version[0]) {
        snprintf(out, cap, "%.60s %.60s", name, version);
    } else if (name[0]) {
        snprintf(out, cap, "%.*s", (int)(cap - 1), name);
    } else {
        snprintf(out, cap, "Linux");
    }
}

static int read_uptime(void)
{
    FILE *fp = fopen("/proc/uptime", "r");
    if (!fp) return 0;

    double up = 0.0;
    if (fscanf(fp, "%lf", &up) != 1)
        up = 0.0;
    fclose(fp);
    return (int)up;
}

/*
 * 获取第一个非 lo 接口的 MAC 地址
 */
static int get_first_mac(char *mac, size_t cap)
{
    FILE *fp = fopen("/proc/net/dev", "r");
    if (!fp) return -1;

    char line[512];
    /* 跳过两行表头 */
    if (!fgets(line, (int)sizeof(line), fp)) { fclose(fp); return -1; }
    if (!fgets(line, (int)sizeof(line), fp)) { fclose(fp); return -1; }

    while (fgets(line, (int)sizeof(line), fp)) {
        char *colon = strchr(line, ':');
        if (!colon) continue;
        *colon = '\0';

        char *iface = line;
        while (*iface == ' ') iface++;

        if (strcmp(iface, "lo") == 0) continue;

        /* 构造路径，限制 iface 长度避免截断警告 */
        char ifname[32];
        snprintf(ifname, sizeof(ifname), "%.31s", iface);

        char path[64];
        snprintf(path, sizeof(path), "/sys/class/net/%.31s/address", ifname);

        FILE *af = fopen(path, "r");
        if (!af) continue;

        char tmp[32];
        tmp[0] = '\0';
        if (fgets(tmp, (int)sizeof(tmp), af)) {
            trim_trailing(tmp);
            if (tmp[0] != '\0' && strcmp(tmp, "00:00:00:00:00:00") != 0) {
                snprintf(mac, cap, "%.31s", tmp);
                fclose(af);
                fclose(fp);
                return 0;
            }
        }
        fclose(af);
    }
    fclose(fp);
    return -1;
}

static unsigned long long fnv1a_hash(const char *data, size_t len)
{
    unsigned long long hash = 14695981039346656037ULL;
    for (size_t i = 0; i < len; i++) {
        hash ^= (unsigned char)data[i];
        hash *= 1099511628211ULL;
    }
    return hash;
}

static void generate_node_id(const char *hostname, char *out, size_t cap)
{
    char mac[32];
    snprintf(mac, sizeof(mac), "no-mac");
    get_first_mac(mac, sizeof(mac));

    char seed[192];
    int slen = snprintf(seed, sizeof(seed), "%.80s|%.80s", mac, hostname);
    if (slen < 0) slen = 0;
    if ((size_t)slen >= sizeof(seed)) slen = (int)sizeof(seed) - 1;

    unsigned long long h = fnv1a_hash(seed, (size_t)slen);
    snprintf(out, cap, "%016llx", h);
}

static void ensure_node_id(const char *hostname, char *out, size_t cap)
{
    FILE *fp = fopen(NODE_ID_PATH, "r");
    if (fp) {
        char tmp[NODE_ID_MAX];
        tmp[0] = '\0';
        if (fgets(tmp, (int)sizeof(tmp), fp)) {
            trim_trailing(tmp);
            if (tmp[0] != '\0') {
                snprintf(out, cap, "%.*s", (int)(cap - 1), tmp);
                fclose(fp);
                return;
            }
        }
        fclose(fp);
    }

    generate_node_id(hostname, out, cap);

    (void)mkdir(NODE_ID_DIR, 0755);

    fp = fopen(NODE_ID_PATH, "w");
    if (fp) {
        fprintf(fp, "%s\n", out);
        fclose(fp);
    }
}

int collect_host(host_info_t *info)
{
    int ret = 0;
    memset(info, 0, sizeof(*info));

    if (gethostname(info->hostname, sizeof(info->hostname) - 1) != 0) {
        snprintf(info->hostname, sizeof(info->hostname), "unknown");
        ret = -1;
    }
    info->hostname[sizeof(info->hostname) - 1] = '\0';

    read_os_release(info->os, sizeof(info->os));

    struct utsname un;
    if (uname(&un) == 0) {
        snprintf(info->kernel, sizeof(info->kernel), "%.127s", un.release);
        snprintf(info->arch, sizeof(info->arch), "%.127s", un.machine);
    } else {
        snprintf(info->kernel, sizeof(info->kernel), "unknown");
        snprintf(info->arch, sizeof(info->arch), "unknown");
        ret = -1;
    }

    info->uptime_sec = read_uptime();
    ensure_node_id(info->hostname, info->node_id, sizeof(info->node_id));

    return ret;
}
