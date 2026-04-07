#include "json_builder.h"
#include <stdio.h>
#include <string.h>

static size_t jb_append(json_buf_t *jb, const char *s, size_t len)
{
    if (jb->off + len >= jb->cap) {
        jb->error = 1;
        if (jb->off < jb->cap - 1) {
            size_t avail = jb->cap - 1 - jb->off;
            memcpy(jb->buf + jb->off, s, avail);
            jb->off += avail;
            jb->buf[jb->off] = '\0';
            return avail;
        }
        return 0;
    }
    memcpy(jb->buf + jb->off, s, len);
    jb->off += len;
    jb->buf[jb->off] = '\0';
    return len;
}

static void jb_putc(json_buf_t *jb, char c)
{
    jb_append(jb, &c, 1);
}

static void jb_puts(json_buf_t *jb, const char *s)
{
    jb_append(jb, s, strlen(s));
}

static void jb_comma(json_buf_t *jb)
{
    if (jb->need_comma)
        jb_putc(jb, ',');
    jb->need_comma = 1;
}

static void jb_escaped_string(json_buf_t *jb, const char *s)
{
    jb_putc(jb, '"');
    if (s) {
        for (const char *p = s; *p; p++) {
            switch (*p) {
            case '"':  jb_puts(jb, "\\\""); break;
            case '\\': jb_puts(jb, "\\\\"); break;
            case '\n': jb_puts(jb, "\\n");  break;
            case '\r': jb_puts(jb, "\\r");  break;
            case '\t': jb_puts(jb, "\\t");  break;
            default:
                if ((unsigned char)*p < 0x20) {
                    char esc[8];
                    int n = snprintf(esc, sizeof(esc), "\\u%04x", (unsigned char)*p);
                    jb_append(jb, esc, (size_t)n);
                } else {
                    jb_putc(jb, *p);
                }
                break;
            }
        }
    }
    jb_putc(jb, '"');
}

static void jb_key(json_buf_t *jb, const char *key)
{
    jb_comma(jb);
    jb_escaped_string(jb, key);
    jb_putc(jb, ':');
}

void json_init(json_buf_t *jb, char *buf, size_t cap)
{
    jb->buf = buf;
    jb->cap = cap;
    jb->off = 0;
    jb->need_comma = 0;
    jb->error = 0;
    if (cap > 0)
        buf[0] = '\0';
}

/* 修复：数组内多个对象时，begin_object 前要输出逗号 */
void json_begin_object(json_buf_t *jb)
{
    jb_comma(jb);
    jb_putc(jb, '{');
    jb->need_comma = 0;
}

void json_end_object(json_buf_t *jb)
{
    jb_putc(jb, '}');
    jb->need_comma = 1;
}

/* 修复：数组内多个数组时同理 */
void json_begin_array(json_buf_t *jb)
{
    jb_comma(jb);
    jb_putc(jb, '[');
    jb->need_comma = 0;
}

void json_end_array(json_buf_t *jb)
{
    jb_putc(jb, ']');
    jb->need_comma = 1;
}

/* 带 key 的版本：key 本身已经调了 jb_comma，所以直接写 { */
void json_key_begin_object(json_buf_t *jb, const char *key)
{
    jb_key(jb, key);
    jb_putc(jb, '{');
    jb->need_comma = 0;
}

void json_key_begin_array(json_buf_t *jb, const char *key)
{
    jb_key(jb, key);
    jb_putc(jb, '[');
    jb->need_comma = 0;
}

void json_add_string(json_buf_t *jb, const char *key, const char *val)
{
    jb_key(jb, key);
    jb_escaped_string(jb, val);
}

void json_add_int(json_buf_t *jb, const char *key, int val)
{
    jb_key(jb, key);
    char tmp[16];
    int n = snprintf(tmp, sizeof(tmp), "%d", val);
    jb_append(jb, tmp, (size_t)n);
}

void json_add_int64(json_buf_t *jb, const char *key, int64_t val)
{
    jb_key(jb, key);
    char tmp[24];
    int n = snprintf(tmp, sizeof(tmp), "%lld", (long long)val);
    jb_append(jb, tmp, (size_t)n);
}

void json_add_float(json_buf_t *jb, const char *key, double val, int decimals)
{
    jb_key(jb, key);
    char tmp[32];
    int n = snprintf(tmp, sizeof(tmp), "%.*f", decimals, val);
    jb_append(jb, tmp, (size_t)n);
}

const char *json_get_string(const json_buf_t *jb)
{
    return jb->buf;
}

size_t json_get_length(const json_buf_t *jb)
{
    return jb->off;
}

int json_has_error(const json_buf_t *jb)
{
    return jb->error;
}
