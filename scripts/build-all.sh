#!/bin/sh
# build-all.sh — 多架构交叉编译 ZDash Agent
#
# 使用 musl.cc 提供的静态交叉编译工具链
# 在 Ubuntu x86_64 上执行，输出四个架构的静态二进制
#
# 用法：
#   ./scripts/build-all.sh
#   ./scripts/build-all.sh x86_64          # 只编译指定架构
#   ./scripts/build-all.sh native          # 用系统 gcc 编译本机架构

set -e

PROJECT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
SRC_DIR="$PROJECT_DIR/src"
BUILD_DIR="$PROJECT_DIR/build"
TOOLCHAIN_DIR="$PROJECT_DIR/toolchains"

CFLAGS="-Wall -Wextra -Werror -std=c99 -Os -D_POSIX_C_SOURCE=200809L -D_GNU_SOURCE"
LDFLAGS="-static -s"

# 源文件列表
SRCS="json_builder.c collector_host.c collector_cpu.c collector_mem.c \
      collector_disk.c collector_net.c report_builder.c config.c \
      http_post.c main.c"

# musl.cc 工具链下载地址和 triplet 对应关系
# 格式：架构名|triplet|下载文件名
TARGETS="
x86_64|x86_64-linux-musl|x86_64-linux-musl-cross
aarch64|aarch64-linux-musl|aarch64-linux-musl-cross
armv7|arm-linux-musleabihf|arm-linux-musleabihf-cross
mips|mips-linux-musl|mips-linux-musl-cross
"

MUSL_CC_BASE="https://musl.cc"

mkdir -p "$BUILD_DIR" "$TOOLCHAIN_DIR"

# ---- 辅助函数 ----

log() {
    printf "\033[1;32m[build]\033[0m %s\n" "$1"
}

err() {
    printf "\033[1;31m[error]\033[0m %s\n" "$1" >&2
    exit 1
}

# 下载并解压工具链
download_toolchain() {
    _triplet="$1"
    _archive="$2"
    _dest="$TOOLCHAIN_DIR/$_archive"

    if [ -d "$_dest" ]; then
        log "Toolchain $_archive already exists, skipping download"
        return 0
    fi

    _url="$MUSL_CC_BASE/${_archive}.tgz"
    log "Downloading $_url ..."

    if command -v wget >/dev/null 2>&1; then
        wget -q --show-progress -O "$TOOLCHAIN_DIR/${_archive}.tgz" "$_url" || \
            err "Failed to download $_url"
    elif command -v curl >/dev/null 2>&1; then
        curl -fSL -o "$TOOLCHAIN_DIR/${_archive}.tgz" "$_url" || \
            err "Failed to download $_url"
    else
        err "Neither wget nor curl found. Install one of them."
    fi

    log "Extracting $_archive ..."
    tar -xzf "$TOOLCHAIN_DIR/${_archive}.tgz" -C "$TOOLCHAIN_DIR/"
    rm -f "$TOOLCHAIN_DIR/${_archive}.tgz"
}

# 编译指定架构
build_arch() {
    _arch="$1"
    _triplet="$2"
    _archive="$3"

    log "=== Building for $_arch ==="

    if [ "$_arch" = "native" ]; then
        _cc="gcc"
    else
        download_toolchain "$_triplet" "$_archive"
        _cc="$TOOLCHAIN_DIR/$_archive/bin/${_triplet}-gcc"

        if [ ! -x "$_cc" ]; then
            err "Compiler not found: $_cc"
        fi
    fi

    _output="$BUILD_DIR/zdash-agent-$_arch"

    # 构建源文件路径参数
    _src_paths=""
    for f in $SRCS; do
        _src_paths="$_src_paths $SRC_DIR/$f"
    done

    log "Compiling with $_cc ..."
    # shellcheck disable=SC2086
    $_cc $CFLAGS $LDFLAGS -o "$_output" $_src_paths

    _size=$(wc -c < "$_output" | tr -d ' ')
    _size_kb=$(( _size / 1024 ))
    log "Output: $_output (${_size_kb} KB)"

    if [ "$_size_kb" -gt 200 ]; then
        log "WARNING: binary larger than expected (${_size_kb} KB > 200 KB)"
    fi
}

# 用系统 gcc 编译本机架构
build_native() {
    _native_arch=$(uname -m)
    log "=== Building native ($_native_arch) ==="

    _output="$BUILD_DIR/zdash-agent-$_native_arch"
    _src_paths=""
    for f in $SRCS; do
        _src_paths="$_src_paths $SRC_DIR/$f"
    done

    # shellcheck disable=SC2086
    gcc $CFLAGS $LDFLAGS -o "$_output" $_src_paths

    _size=$(wc -c < "$_output" | tr -d ' ')
    _size_kb=$(( _size / 1024 ))
    log "Output: $_output (${_size_kb} KB)"
}

# ---- 主逻辑 ----

# 如果指定了架构参数
if [ -n "$1" ]; then
    if [ "$1" = "native" ]; then
        build_native
        exit 0
    fi

    # 查找匹配的架构
    _found=0
    echo "$TARGETS" | while IFS='|' read -r _arch _triplet _archive; do
        [ -z "$_arch" ] && continue
        if [ "$_arch" = "$1" ]; then
            build_arch "$_arch" "$_triplet" "$_archive"
            _found=1
        fi
    done

    if [ "$_found" = "0" ]; then
        err "Unknown architecture: $1 (supported: x86_64 aarch64 armv7 mips native)"
    fi
    exit 0
fi

# 默认：编译所有架构
echo "$TARGETS" | while IFS='|' read -r _arch _triplet _archive; do
    [ -z "$_arch" ] && continue
    build_arch "$_arch" "$_triplet" "$_archive"
done

log ""
log "=== Build complete ==="
ls -lh "$BUILD_DIR"/zdash-agent-*
