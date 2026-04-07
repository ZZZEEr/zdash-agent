/*
 * http_post.h — 纯 socket HTTP POST（零依赖，零堆分配）
 *
 * 发送 HTTP/1.1 POST 请求，读取响应状态码。
 * 仅支持 HTTP（不支持 HTTPS）。
 */

#ifndef ZDASH_HTTP_POST_H
#define ZDASH_HTTP_POST_H

/* 错误码（负数） */
#define HTTP_ERR_RESOLVE   -1   /* DNS 解析失败 */
#define HTTP_ERR_SOCKET    -2   /* socket 创建失败 */
#define HTTP_ERR_CONNECT   -3   /* 连接失败 / 超时 */
#define HTTP_ERR_SEND      -4   /* 发送失败 */
#define HTTP_ERR_RECV      -5   /* 接收失败 */
#define HTTP_ERR_PARSE     -6   /* 响应解析失败 */
#define HTTP_ERR_TIMEOUT   -7   /* 连接超时 */

/*
 * 发送 HTTP POST 请求。
 *
 * 参数：
 *   host     — 服务器 IP 或域名
 *   port     — 端口号
 *   path     — 请求路径，如 "/api/v1/report"
 *   body     — POST body（JSON 字符串）
 *   body_len — body 长度（字节）
 *
 * 返回值：
 *   >= 100   HTTP 状态码（200 = 成功）
 *   < 0      错误码（见上方宏定义）
 */
int http_post(const char *host, int port, const char *path,
              const char *body, int body_len);

#endif /* ZDASH_HTTP_POST_H */
