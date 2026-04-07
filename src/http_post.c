/*
 * http_post.c — 纯 socket HTTP POST 实现
 *
 * 流程：
 *   1. getaddrinfo() 解析 host → sockaddr（支持 IP 和域名）
 *   2. socket() 创建 TCP socket
 *   3. 设置非阻塞 → connect() → select() 等待连接完成（5秒超时）
 *   4. 恢复阻塞模式
 *   5. send() 发送请求头 + body
 *   6. recv() 读取响应（只需要第一行的状态码）
 *   7. close() 关闭连接
 *
 * 请求格式：
 *   POST /api/v1/report HTTP/1.1\r\n
 *   Host: 192.168.1.1:8850\r\n
 *   Content-Type: application/json\r\n
 *   Content-Length: 1650\r\n
 *   Connection: close\r\n
 *   \r\n
 *   {"agent_version":...}
 */

#include "http_post.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netdb.h>
#include <arpa/inet.h>

#define CONNECT_TIMEOUT_SEC  5
#define RECV_TIMEOUT_SEC     5
#define REQ_HDR_MAX          512
#define RESP_BUF_MAX         512

/*
 * 设置 socket 为非阻塞模式
 */
static int set_nonblocking(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0) return -1;
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

/*
 * 恢复 socket 为阻塞模式
 */
static int set_blocking(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0) return -1;
    return fcntl(fd, F_SETFL, flags & ~O_NONBLOCK);
}

/*
 * 带超时的 connect
 * 返回 0 成功，-1 超时或失败
 */
static int connect_with_timeout(int fd, const struct sockaddr *addr,
                                 socklen_t addrlen, int timeout_sec)
{
    set_nonblocking(fd);

    int ret = connect(fd, addr, addrlen);
    if (ret == 0) {
        /* 立即连接成功（本地连接常见） */
        set_blocking(fd);
        return 0;
    }

    if (errno != EINPROGRESS) {
        return -1;
    }

    /* 等待连接完成 */
    fd_set wfds;
    FD_ZERO(&wfds);
    FD_SET(fd, &wfds);

    struct timeval tv;
    tv.tv_sec  = timeout_sec;
    tv.tv_usec = 0;

    ret = select(fd + 1, NULL, &wfds, NULL, &tv);
    if (ret <= 0) {
        /* 超时或 select 错误 */
        return -1;
    }

    /* 检查连接是否真的成功（排除 RST 等） */
    int so_err = 0;
    socklen_t so_len = sizeof(so_err);
    if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &so_err, &so_len) < 0) {
        return -1;
    }
    if (so_err != 0) {
        errno = so_err;
        return -1;
    }

    set_blocking(fd);
    return 0;
}

/*
 * 发送全部数据（处理 partial send）
 */
static int send_all(int fd, const char *buf, int len)
{
    int sent = 0;
    while (sent < len) {
        int n = (int)send(fd, buf + sent, (size_t)(len - sent), 0);
        if (n < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        sent += n;
    }
    return sent;
}

/*
 * 从响应第一行提取 HTTP 状态码
 * 响应格式：HTTP/1.1 200 OK\r\n...
 * 返回状态码整数，解析失败返回 -1
 */
static int parse_status_code(const char *resp, int resp_len)
{
    /* 至少需要 "HTTP/1.x NNN" = 12 字符 */
    if (resp_len < 12) return -1;

    /* 确认以 "HTTP/" 开头 */
    if (strncmp(resp, "HTTP/", 5) != 0) return -1;

    /* 找第一个空格后面的数字 */
    const char *p = strchr(resp, ' ');
    if (!p) return -1;
    p++; /* 跳过空格 */

    int code = 0;
    for (int i = 0; i < 3 && *p >= '0' && *p <= '9'; i++, p++) {
        code = code * 10 + (*p - '0');
    }

    return (code >= 100 && code <= 599) ? code : -1;
}

/* ---- 公开 API ---- */

int http_post(const char *host, int port, const char *path,
              const char *body, int body_len)
{
    /* 1. DNS 解析 */
    struct addrinfo hints, *res = NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family   = AF_UNSPEC;    /* IPv4 或 IPv6 */
    hints.ai_socktype = SOCK_STREAM;

    char port_str[8];
    snprintf(port_str, sizeof(port_str), "%d", port);

    int gai_ret = getaddrinfo(host, port_str, &hints, &res);
    if (gai_ret != 0 || !res) {
        fprintf(stderr, "[http] DNS resolve failed: %.63s: %s\n",
                host, gai_strerror(gai_ret));
        if (res) freeaddrinfo(res);
        return HTTP_ERR_RESOLVE;
    }

    /* 2. 创建 socket */
    int fd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (fd < 0) {
        fprintf(stderr, "[http] socket() failed: %s\n", strerror(errno));
        freeaddrinfo(res);
        return HTTP_ERR_SOCKET;
    }

    /* 3. 带超时连接 */
    if (connect_with_timeout(fd, res->ai_addr, res->ai_addrlen,
                              CONNECT_TIMEOUT_SEC) < 0) {
        fprintf(stderr, "[http] connect to %.63s:%d failed: %s\n",
                host, port, strerror(errno));
        close(fd);
        freeaddrinfo(res);
        return HTTP_ERR_CONNECT;
    }
    freeaddrinfo(res);

    /* 4. 设置 recv 超时 */
    struct timeval recv_tv;
    recv_tv.tv_sec  = RECV_TIMEOUT_SEC;
    recv_tv.tv_usec = 0;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &recv_tv, sizeof(recv_tv));

    /* 5. 构造 HTTP 请求头 */
    char hdr[REQ_HDR_MAX];
    int hdr_len = snprintf(hdr, sizeof(hdr),
        "POST %.128s HTTP/1.1\r\n"
        "Host: %.128s:%d\r\n"
        "Content-Type: application/json\r\n"
        "Content-Length: %d\r\n"
        "Connection: close\r\n"
        "\r\n",
        path, host, port, body_len);

    if (hdr_len < 0 || hdr_len >= (int)sizeof(hdr)) {
        fprintf(stderr, "[http] request header too large\n");
        close(fd);
        return HTTP_ERR_SEND;
    }

    /* 6. 发送请求头 */
    if (send_all(fd, hdr, hdr_len) < 0) {
        fprintf(stderr, "[http] send header failed: %s\n", strerror(errno));
        close(fd);
        return HTTP_ERR_SEND;
    }

    /* 7. 发送 body */
    if (body_len > 0 && send_all(fd, body, body_len) < 0) {
        fprintf(stderr, "[http] send body failed: %s\n", strerror(errno));
        close(fd);
        return HTTP_ERR_SEND;
    }

    /* 8. 读取响应（只需要第一行状态码，读一个 buffer 即可） */
    char resp[RESP_BUF_MAX];
    int total = 0;

    while (total < (int)sizeof(resp) - 1) {
        int n = (int)recv(fd, resp + total,
                          (size_t)(sizeof(resp) - 1 - (size_t)total), 0);
        if (n < 0) {
            if (errno == EINTR) continue;
            break; /* 超时或错误 */
        }
        if (n == 0) break; /* 连接关闭 */
        total += n;

        /* 一旦读到 \r\n 就够了（只要状态行） */
        resp[total] = '\0';
        if (strstr(resp, "\r\n"))
            break;
    }

    close(fd);

    if (total == 0) {
        fprintf(stderr, "[http] no response received\n");
        return HTTP_ERR_RECV;
    }

    resp[total] = '\0';

    /* 9. 解析状态码 */
    int code = parse_status_code(resp, total);
    if (code < 0) {
        fprintf(stderr, "[http] failed to parse response status\n");
        return HTTP_ERR_PARSE;
    }

    return code;
}
