#include "collector_disk.h"

#include <stdio.h>
#include <string.h>
#include <sys/statvfs.h>
#include <stdint.h>

static const char *skip_fs[] = {
    "proc", "sysfs", "devtmpfs", "tmpfs", "devpts", "securityfs",
    "cgroup", "cgroup2", "pstore", "debugfs", "hugetlbfs", "mqueue",
    "configfs", "fusectl", "binfmt_misc", "autofs", "efivarfs",
    "tracefs", "bpf", "nsfs", "squashfs", NULL
};

static int is_skip_fs(const char *fstype)
{
    for (int i = 0; skip_fs[i]; i++) {
        if (strcmp(fstype, skip_fs[i]) == 0)
            return 1;
    }
    return 0;
}

static const char *basename_dev(const char *devpath)
{
    const char *p = strrchr(devpath, '/');
    return p ? p + 1 : devpath;
}

static int lookup_diskstats(const char *devname, int64_t *read_kb, int64_t *write_kb)
{
    *read_kb  = 0;
    *write_kb = 0;

    FILE *fp = fopen("/proc/diskstats", "r");
    if (!fp) return -1;

    char line[512];
    while (fgets(line, (int)sizeof(line), fp)) {
        unsigned int major, minor;
        char name[64];
        unsigned long long rd_ios, rd_merges, rd_sectors, rd_ticks;
        unsigned long long wr_ios, wr_merges, wr_sectors, wr_ticks;

        int n = sscanf(line, "%u %u %63s %llu %llu %llu %llu %llu %llu %llu %llu",
                       &major, &minor, name,
                       &rd_ios, &rd_merges, &rd_sectors, &rd_ticks,
                       &wr_ios, &wr_merges, &wr_sectors, &wr_ticks);

        /* 消除 major/minor 未使用警告 */
        (void)major;
        (void)minor;
        (void)rd_ios;
        (void)rd_merges;
        (void)rd_ticks;
        (void)wr_ios;
        (void)wr_merges;
        (void)wr_ticks;

        if (n < 11) continue;

        if (strcmp(name, devname) == 0) {
            *read_kb  = (int64_t)(rd_sectors / 2);
            *write_kb = (int64_t)(wr_sectors / 2);
            fclose(fp);
            return 0;
        }
    }
    fclose(fp);
    return -1;
}

static int device_exists(const disk_list_t *list, const char *device)
{
    for (int i = 0; i < list->count; i++) {
        if (strcmp(list->disks[i].device, device) == 0)
            return 1;
    }
    return 0;
}

int collect_disk(disk_list_t *list)
{
    memset(list, 0, sizeof(*list));

    FILE *fp = fopen("/proc/mounts", "r");
    if (!fp) return -1;

    char line[512];
    while (fgets(line, (int)sizeof(line), fp) && list->count < DISK_MAX_DISKS) {
        char device[DISK_STR_MAX];
        char mount[DISK_STR_MAX];
        char fstype[DISK_STR_MAX];

        if (sscanf(line, "%127s %127s %127s", device, mount, fstype) != 3)
            continue;

        if (device[0] != '/')
            continue;

        if (is_skip_fs(fstype))
            continue;

        if (device_exists(list, device))
            continue;

        disk_info_t *d = &list->disks[list->count];
        snprintf(d->device, sizeof(d->device), "%s", device);
        snprintf(d->mount, sizeof(d->mount), "%s", mount);
        snprintf(d->fs_type, sizeof(d->fs_type), "%s", fstype);

        struct statvfs vfs;
        if (statvfs(mount, &vfs) == 0 && vfs.f_frsize > 0) {
            uint64_t total_bytes = (uint64_t)vfs.f_frsize * vfs.f_blocks;
            uint64_t free_bytes  = (uint64_t)vfs.f_frsize * vfs.f_bfree;
            uint64_t avail_bytes = (uint64_t)vfs.f_frsize * vfs.f_bavail;
            uint64_t used_bytes  = total_bytes - free_bytes;

            d->total_mb = (int)(total_bytes / (1024 * 1024));
            d->used_mb  = (int)(used_bytes  / (1024 * 1024));
            d->avail_mb = (int)(avail_bytes / (1024 * 1024));

            if (d->total_mb > 0)
                d->usage_pct = (double)d->used_mb / (double)d->total_mb * 100.0;
        }

        const char *devname = basename_dev(device);
        lookup_diskstats(devname, &d->io_read_kb, &d->io_write_kb);

        list->count++;
    }
    fclose(fp);

    return 0;
}
