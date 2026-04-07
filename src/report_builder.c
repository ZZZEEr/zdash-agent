/*
 * report_builder.c — 完整 JSON 报告组装
 *
 * 严格按照 API 契约格式生成 JSON。
 * 全部使用 json_builder 的 API，无任何堆分配。
 */

#include "report_builder.h"
#include "json_builder.h"

#include <time.h>

#define AGENT_VERSION "0.1.0"

int build_report_json(char *buf, int buf_size,
                      const host_info_t *host,
                      const cpu_info_t  *cpu,
                      const mem_info_t  *mem,
                      const disk_list_t *disks,
                      const net_list_t  *nets)
{
    json_buf_t jb;
    json_init(&jb, buf, (size_t)buf_size);

    json_begin_object(&jb);

    /* 顶层字段 */
    json_add_string(&jb, "agent_version", AGENT_VERSION);
    json_add_int64(&jb, "report_ts", (int64_t)time(NULL));

    /* ---- node ---- */
    json_key_begin_object(&jb, "node");
    json_add_string(&jb, "node_id",    host->node_id);
    json_add_string(&jb, "hostname",   host->hostname);
    json_add_string(&jb, "os",         host->os);
    json_add_string(&jb, "kernel",     host->kernel);
    json_add_string(&jb, "arch",       host->arch);
    json_add_int   (&jb, "uptime_sec", host->uptime_sec);
    json_end_object(&jb);

    /* ---- cpu ---- */
    json_key_begin_object(&jb, "cpu");
    json_add_int  (&jb, "count",     cpu->count);
    json_add_float(&jb, "usage_pct", cpu->usage_pct, 2);
    json_add_float(&jb, "load_1",    cpu->load_1,    2);
    json_add_float(&jb, "load_5",    cpu->load_5,    2);
    json_add_float(&jb, "load_15",   cpu->load_15,   2);
    json_end_object(&jb);

    /* ---- memory ---- */
    json_key_begin_object(&jb, "memory");
    json_add_int  (&jb, "total_kb",      mem->total_kb);
    json_add_int  (&jb, "available_kb",  mem->available_kb);
    json_add_int  (&jb, "used_kb",       mem->used_kb);
    json_add_int  (&jb, "buffers_kb",    mem->buffers_kb);
    json_add_int  (&jb, "cached_kb",     mem->cached_kb);
    json_add_int  (&jb, "swap_total_kb", mem->swap_total_kb);
    json_add_int  (&jb, "swap_used_kb",  mem->swap_used_kb);
    json_add_float(&jb, "usage_pct",     mem->usage_pct, 2);
    json_end_object(&jb);

    /* ---- disks ---- */
    json_key_begin_array(&jb, "disks");
    for (int i = 0; i < disks->count; i++) {
        const disk_info_t *d = &disks->disks[i];
        json_begin_object(&jb);
        json_add_string(&jb, "mount",      d->mount);
        json_add_string(&jb, "device",     d->device);
        json_add_string(&jb, "fs_type",    d->fs_type);
        json_add_int   (&jb, "total_mb",   d->total_mb);
        json_add_int   (&jb, "used_mb",    d->used_mb);
        json_add_int   (&jb, "avail_mb",   d->avail_mb);
        json_add_float (&jb, "usage_pct",  d->usage_pct, 2);
        json_add_int64 (&jb, "io_read_kb", d->io_read_kb);
        json_add_int64 (&jb, "io_write_kb",d->io_write_kb);
        json_end_object(&jb);
    }
    json_end_array(&jb);

    /* ---- networks ---- */
    json_key_begin_array(&jb, "networks");
    for (int i = 0; i < nets->count; i++) {
        const net_info_t *n = &nets->ifaces[i];
        json_begin_object(&jb);
        json_add_string(&jb, "iface",      n->iface);
        json_add_int64 (&jb, "rx_bytes",   n->rx_bytes);
        json_add_int64 (&jb, "tx_bytes",   n->tx_bytes);
        json_add_int64 (&jb, "rx_packets", n->rx_packets);
        json_add_int64 (&jb, "tx_packets", n->tx_packets);
        json_add_int   (&jb, "rx_errors",  n->rx_errors);
        json_add_int   (&jb, "tx_errors",  n->tx_errors);
        json_add_string(&jb, "ip_v4",      n->ip_v4);
        json_add_string(&jb, "mac",        n->mac);
        json_end_object(&jb);
    }
    json_end_array(&jb);

    json_end_object(&jb);

    if (json_has_error(&jb))
        return -1;

    return (int)json_get_length(&jb);
}