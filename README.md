# ZDash Agent

轻量级系统监控 Agent，纯 C 编写，静态编译，零外部依赖。

设计用于 128MB 内存的 Alpine/OpenWrt 到常规 Ubuntu/PVE 服务器的全平台部署。

## 特性

- **极致轻量**：静态二进制 < 100KB，运行时内存 < 1MB
- **零依赖**：不依赖 cJSON、libcurl 或任何外部库
- **全平台**：x86_64 / aarch64 / armv7 / mips
- **多 init 支持**：systemd / OpenRC / OpenWrt procd
- **Docker 支持**：< 1MB 镜像

## 采集项

| 类别 | 数据 |
|---|---|
| 主机 | hostname、OS、kernel、arch、uptime |
| CPU | 使用率、核心数、1/5/15 分钟负载 |
| 内存 | 总量、可用、已用、buffers、cached、swap |
| 磁盘 | 挂载点、容量、使用率、IO 读写累计 |
| 网络 | 接口名、收发字节/包/错误、IP、MAC |

## 快速安装

```bash
# 替换成你的实际 GitHub 用户名和 Server 地址
curl -fsSL https://github.com/ZZZEEr/zdash-agent/releases/download/v0.1.0/install.sh | sh -s -- --server http://你的Server地址:8850
```

## Docker 部署

```bash
docker run -d \
  --name zdash-agent \
  --network host \
  --privileged \
  -e ZDASH_SERVER=http://YOUR_SERVER:8850 \
  -e ZDASH_INTERVAL=30 \
  -v /proc:/host/proc:ro \
  -v /sys:/host/sys:ro \
  -v zdash-data:/etc/zdash \
  zdash-agent:latest
```

## 手动编译

```bash
make
./scripts/build-all.sh
./scripts/build-all.sh x86_64
```

## 运行参数

```
Usage: zdash-agent [OPTIONS]

Options:
  --server URL      Server URL (default: http://127.0.0.1:8850)
  --interval N      Report interval in seconds (default: 30)
  --help            Show help
  --version         Show version

Environment variables:
  ZDASH_SERVER      Same as --server
  ZDASH_INTERVAL    Same as --interval
```

## 卸载

```bash
# 保留配置
curl -fsSL https://github.com/ZZZEEr/zdash-agent/releases/download/v0.1.0/uninstall.sh | sh
# 完全删除
curl -fsSL https://github.com/ZZZEEr/zdash-agent/releases/download/v0.1.0/uninstall.sh | sh -s -- --purge
```

## 项目结构

```
├── src/           C 源码
├── scripts/       编译和部署脚本
├── deploy/        服务文件和 Docker 配置
└── Makefile
```

## License

MIT
