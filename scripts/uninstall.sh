#!/bin/sh
# uninstall.sh — ZDash Agent 一键卸载
#
# 用法：
#   ./uninstall.sh                # 保留 /etc/zdash/ 配置
#   ./uninstall.sh --purge        # 同时删除配置和 node_id

set -e

PURGE=0

log() {
    printf "\033[1;32m[zdash]\033[0m %s\n" "$1"
}

warn() {
    printf "\033[1;33m[warn]\033[0m %s\n" "$1" >&2
}

err() {
    printf "\033[1;31m[error]\033[0m %s\n" "$1" >&2
    exit 1
}

# 检查 root
if [ "$(id -u)" != "0" ]; then
    err "This script must be run as root (use sudo)"
fi

# 解析参数
for arg in "$@"; do
    case "$arg" in
        --purge) PURGE=1 ;;
        --help|-h)
            printf "Usage: uninstall.sh [--purge]\n"
            printf "  --purge   Also remove /etc/zdash/ (config + node_id)\n"
            exit 0
            ;;
    esac
done

# 停止并删除 systemd 服务
if [ -f /etc/systemd/system/zdash-agent.service ]; then
    log "Stopping systemd service..."
    systemctl stop zdash-agent 2>/dev/null || true
    systemctl disable zdash-agent 2>/dev/null || true
    rm -f /etc/systemd/system/zdash-agent.service
    systemctl daemon-reload
    log "systemd service removed"
fi

# 停止并删除 OpenRC 服务
if [ -f /etc/init.d/zdash-agent ] && command -v rc-service >/dev/null 2>&1; then
    log "Stopping OpenRC service..."
    rc-service zdash-agent stop 2>/dev/null || true
    rc-update del zdash-agent default 2>/dev/null || true
    rm -f /etc/init.d/zdash-agent
    log "OpenRC service removed"
fi

# 停止并删除 procd 服务
if [ -f /etc/init.d/zdash-agent ] && [ -f /etc/openwrt_release ]; then
    log "Stopping procd service..."
    /etc/init.d/zdash-agent stop 2>/dev/null || true
    /etc/init.d/zdash-agent disable 2>/dev/null || true
    rm -f /etc/init.d/zdash-agent
    log "procd service removed"
fi

# 删除通用 init 脚本（防止残留）
if [ -f /etc/init.d/zdash-agent ]; then
    rm -f /etc/init.d/zdash-agent
fi

# 删除二进制
if [ -f /usr/local/bin/zdash-agent ]; then
    rm -f /usr/local/bin/zdash-agent
    log "Binary removed"
else
    warn "Binary not found at /usr/local/bin/zdash-agent"
fi

# 删除配置
if [ "$PURGE" = "1" ]; then
    if [ -d /etc/zdash ]; then
        rm -rf /etc/zdash
        log "Config directory /etc/zdash/ removed"
    fi
else
    if [ -d /etc/zdash ]; then
        log "Config preserved at /etc/zdash/ (use --purge to remove)"
    fi
fi

# 删除日志
rm -f /var/log/zdash-agent.log 2>/dev/null || true

log ""
log "ZDash Agent has been uninstalled."
