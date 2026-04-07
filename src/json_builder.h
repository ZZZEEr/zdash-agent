/*
 * json_builder.h — 零依赖、零堆分配的 JSON 手工拼接模块
 *
 * 使用固定大小 buffer，通过游标(offset)追加写入。
 * 所有 json_add_* 函数会在 buffer 满时静默截断（安全）。
 *
 * 典型用法：
 *   json_buf_t jb;
 *   json_init(&jb, buf, sizeof(buf));
 *   json_begin_object(&jb);
 *   json_add_string(&jb, "key", "value");
 *   json_add_int(&jb, "num", 42);
 *   json_end_object(&jb);
 *   printf("%s\n", json_get_string(&jb));
 */

#ifndef ZDASH_JSON_BUILDER_H
#define ZDASH_JSON_BUILDER_H

#include <stddef.h>
#include <stdint.h>

/* JSON 构建器上下文 — 全部状态都在这个结构体里，不分配堆内存 */
typedef struct {
    char  *buf;       /* 外部提供的输出 buffer 指针 */
    size_t cap;       /* buffer 总容量（含 '\0'） */
    size_t off;       /* 当前写入偏移 */
    int    need_comma; /* 当前层级是否需要在下一个元素前加逗号 */
    int    error;     /* 是否发生过截断 */
} json_buf_t;

/* 初始化：绑定外部 buffer */
void json_init(json_buf_t *jb, char *buf, size_t cap);

/* 结构操作 */
void json_begin_object(json_buf_t *jb);
void json_end_object(json_buf_t *jb);
void json_begin_array(json_buf_t *jb);
void json_end_array(json_buf_t *jb);

/* 写入带 key 的 object 或 array（用于嵌套） */
void json_key_begin_object(json_buf_t *jb, const char *key);
void json_key_begin_array(json_buf_t *jb, const char *key);

/* 值写入 */
void json_add_string(json_buf_t *jb, const char *key, const char *val);
void json_add_int(json_buf_t *jb, const char *key, int val);
void json_add_int64(json_buf_t *jb, const char *key, int64_t val);
void json_add_float(json_buf_t *jb, const char *key, double val, int decimals);

/* 获取最终 JSON 字符串和长度 */
const char *json_get_string(const json_buf_t *jb);
size_t      json_get_length(const json_buf_t *jb);
int         json_has_error(const json_buf_t *jb);

#endif /* ZDASH_JSON_BUILDER_H */