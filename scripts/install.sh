#!/bin/sh
set -e

VERSION="0.1.0"
DOWNLOAD_BASE="https://github.com/ZZZEEr/zdash-agent/releases/download/v${VERSION}"

INSTALL_DIR="/usr/local/bin"
BINARY_NAME="zdash-agent"
CONFIG_DIR="/etc/zdash"
ENV_FILE="${CONFIG_DIR}/env"

SERVER_URL=""
INTERVAL=30
FROM_URL=""

log() { printf "\033[1;32m[zdash]\033[0m %s\n" "$1"; }
warn() { printf "\033[1;33m[warn]\033[0m %s\n" "$1" >&2; }
err() { printf "\033[1;31m[error]\033[0m %s\n" "$1" >&2; exit 1; }

check_root() {
    [ "$(id -u)" = "0" ] || err "This script must be run as root"
}

detect_arch() {
    _raw=$(uname -m)
    case "$_raw" in
        x86_64|amd64)       ARCH="x86_64" ;;
        aarch64|arm64)      ARCH="aarch64" ;;
        armv7l|armv7|armhf) ARCH="armv7" ;;
        mips|mipsel)        ARCH="mips" ;;
        *)                  err "Unsupported architecture: $_raw" ;;
    esac
    log "Detected architecture: $ARCH ($_raw)"
}

detect_init() {
    if [ -f /etc/openwrt_release ]; then
        INIT_SYSTEM="procd"
    elif command -v systemctl >/dev/null 2>&1 && [ -d /run/systemd/system ]; then
        INIT_SYSTEM="systemd"
    elif command -v rc-service >/dev/null 2>&1; then
        INIT_SYSTEM="openrc"
    elif [ -f /sbin/procd ]; then
        INIT_SYSTEM="procd"
    else
        INIT_SYSTEM="none"
    fi
    log "Detected init system: $INIT_SYSTEM"
}

download() {
    _url="$1"; _dest="$2"
    log "Downloading $_url ..."
    if command -v curl >/dev/null 2>&1; then
        curl -fSL -o "$_dest" "$_url" || return 1
    elif command -v wget >/dev/null 2>&1; then
        wget -q -O "$_dest" "$_url" || return 1
    else
        err "Neither curl nor wget found"
    fi
}

stop_existing() {
    case "$INIT_SYSTEM" in
        systemd)
            systemctl stop zdash-agent 2>/dev/null || true
            systemctl disable zdash-agent 2>/dev/null || true
            ;;
        openrc)
            rc-service zdash-agent stop 2>/dev/null || true
            rc-update del zdash-agent default 2>/dev/null || true
            ;;
        procd)
            /etc/init.d/zdash-agent stop 2>/dev/null || true
            /etc/init.d/zdash-agent disable 2>/dev/null || true
            ;;
    esac
    # 确保旧进程已停止
    killall zdash-agent 2>/dev/null || true
    sleep 1
}

install_binary() {
    if [ -n "$FROM_URL" ]; then
        _url="${FROM_URL}/zdash-agent-${ARCH}"
    else
        _url="${DOWNLOAD_BASE}/zdash-agent-${ARCH}"
    fi
    mkdir -p "$INSTALL_DIR"
    _tmp="${INSTALL_DIR}/${BINARY_NAME}.tmp.$$"
    download "$_url" "$_tmp" || err "Download failed: $_url"
    chmod +x "$_tmp"
    mv "$_tmp" "${INSTALL_DIR}/${BINARY_NAME}"
    log "Installed to ${INSTALL_DIR}/${BINARY_NAME}"
}

create_config() {
    mkdir -p "$CONFIG_DIR"
    if [ -f "$ENV_FILE" ] && [ -z "$SERVER_URL" ]; then
        log "Keeping existing config: $ENV_FILE"
        return 0
    fi
    [ -z "$SERVER_URL" ] && err "Server URL required. Use: --server http://HOST:PORT"

    printf "ZDASH_SERVER=%s\nZDASH_INTERVAL=%s\n" "$SERVER_URL" "$INTERVAL" > "$ENV_FILE"

    log "Config written to $ENV_FILE"
    log "  Server:   $SERVER_URL"
    log "  Interval: ${INTERVAL}s"
}

install_systemd() {
    cat > /etc/systemd/system/zdash-agent.service << 'SVCEOF'
[Unit]
Description=ZDash Monitoring Agent
After=network-online.target
Wants=network-online.target

[Service]
Type=simple
EnvironmentFile=/etc/zdash/env
ExecStart=/usr/local/bin/zdash-agent
Restart=always
RestartSec=10
StandardOutput=journal
StandardError=journal
ProtectSystem=strict
ReadWritePaths=/etc/zdash
ProtectHome=yes
PrivateTmp=yes

[Install]
WantedBy=multi-user.target
SVCEOF
    systemctl daemon-reload
    systemctl enable zdash-agent
    systemctl start zdash-agent
    log "systemd service installed and started"
}

install_openrc() {
    cat > /etc/init.d/zdash-agent << 'RCEOF'
#!/sbin/openrc-run
name="zdash-agent"
description="ZDash Monitoring Agent"
command="/usr/local/bin/zdash-agent"
command_background="yes"
pidfile="/run/${RC_SVCNAME}.pid"
output_log="/var/log/zdash-agent.log"
error_log="/var/log/zdash-agent.log"

depend() {
    need net
    after firewall
}

start_pre() {
    if [ -f /etc/zdash/env ]; then
        . /etc/zdash/env
        export ZDASH_SERVER ZDASH_INTERVAL
    fi
}
RCEOF
    chmod +x /etc/init.d/zdash-agent
    rc-update add zdash-agent default
    rc-service zdash-agent start
    log "OpenRC service installed and started"
}

install_procd() {
    cat > /etc/init.d/zdash-agent << 'PROCDEOF'
#!/bin/sh /etc/rc.common

START=99
STOP=10
USE_PROCD=1

start_service() {
    local server interval
    server=""
    interval="30"

    if [ -f /etc/zdash/env ]; then
        . /etc/zdash/env
        [ -n "$ZDASH_SERVER" ] && server="$ZDASH_SERVER"
        [ -n "$ZDASH_INTERVAL" ] && interval="$ZDASH_INTERVAL"
    fi

    logger -t zdash-agent "Starting with server=$server interval=$interval"

    procd_open_instance
    procd_set_param command /usr/local/bin/zdash-agent --server "$server" --interval "$interval"
    procd_set_param respawn 3600 10 0
    procd_set_param stdout 1
    procd_set_param stderr 1
    procd_close_instance
}
PROCDEOF
    chmod +x /etc/init.d/zdash-agent
    /etc/init.d/zdash-agent enable
    /etc/init.d/zdash-agent start
    log "procd service installed and started"
}

install_service() {
    case "$INIT_SYSTEM" in
        systemd)  install_systemd ;;
        openrc)   install_openrc ;;
        procd)    install_procd ;;
        none)
            warn "No supported init system found"
            warn "Start manually: ${INSTALL_DIR}/${BINARY_NAME} --server URL"
            ;;
    esac
}

verify() {
    log ""
    log "=== Installation Summary ==="
    log "Binary:  ${INSTALL_DIR}/${BINARY_NAME}"
    log "Config:  ${ENV_FILE}"
    log "Arch:    ${ARCH}"
    log "Init:    ${INIT_SYSTEM}"
    log ""
    case "$INIT_SYSTEM" in
        systemd)
            log "Check status:  systemctl status zdash-agent"
            log "View logs:     journalctl -u zdash-agent -f"
            ;;
        openrc)
            log "Check status:  rc-service zdash-agent status"
            log "View logs:     tail -f /var/log/zdash-agent.log"
            ;;
        procd)
            log "Check status:  ps | grep zdash"
            log "View logs:     logread | grep zdash"
            ;;
    esac
    log ""
    log "Uninstall:  curl -fsSL ${DOWNLOAD_BASE}/uninstall.sh | sh"
    log ""
}

parse_args() {
    while [ $# -gt 0 ]; do
        case "$1" in
            --server|-s)
                [ -z "$2" ] && err "--server requires a URL"
                SERVER_URL="$2"; shift 2 ;;
            --interval|-i)
                [ -z "$2" ] && err "--interval requires a number"
                INTERVAL="$2"; shift 2 ;;
            --from-url)
                [ -z "$2" ] && err "--from-url requires a URL"
                FROM_URL="$2"; shift 2 ;;
            --help|-h)
                printf "ZDash Agent Installer v%s\n\n" "$VERSION"
                printf "Usage:\n"
                printf "  install.sh --server http://HOST:PORT [OPTIONS]\n\n"
                printf "Options:\n"
                printf "  --server URL     Server address (required)\n"
                printf "  --interval N     Report interval seconds (default: 30)\n"
                printf "  --from-url URL   Custom download base URL\n"
                printf "  --help           Show this help\n"
                exit 0 ;;
            *) err "Unknown option: $1" ;;
        esac
    done
}

main() {
    parse_args "$@"
    log "ZDash Agent Installer v${VERSION}"
    log ""
    check_root
    detect_arch
    detect_init
    log ""
    stop_existing
    install_binary
    create_config
    install_service
    verify
}

main "$@"
