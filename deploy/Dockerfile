# ZDash Agent Docker Image
# 基于 scratch，只包含静态二进制，镜像 < 1MB
#
# 构建（在项目根目录执行）：
#   # 先编译本机架构二进制
#   ./scripts/build-all.sh native
#   # 或指定架构
#   ./scripts/build-all.sh x86_64
#
#   docker build -f deploy/Dockerfile \
#     --build-arg ARCH=x86_64 \
#     -t zdash-agent:latest .
#
# 运行：
#   docker run -d \
#     -e ZDASH_SERVER=http://192.168.1.1:8850 \
#     -e ZDASH_INTERVAL=30 \
#     -v /proc:/host/proc:ro \
#     -v /sys:/host/sys:ro \
#     -v zdash-data:/etc/zdash \
#     --name zdash-agent \
#     zdash-agent:latest

# --- 阶段1：准备二进制 ---
FROM alpine:3.20 AS prep

ARG ARCH=x86_64
COPY build/zdash-agent-${ARCH} /zdash-agent
RUN chmod +x /zdash-agent

# --- 阶段2：最终镜像（scratch = 空镜像） ---
FROM scratch

# 从 Alpine 拷贝 /etc/ssl（DNS 解析可能需要）和二进制
COPY --from=prep /etc/ssl /etc/ssl
COPY --from=prep /zdash-agent /zdash-agent

# 默认环境变量
ENV ZDASH_SERVER="http://127.0.0.1:8850"
ENV ZDASH_INTERVAL="30"

ENTRYPOINT ["/zdash-agent"]
