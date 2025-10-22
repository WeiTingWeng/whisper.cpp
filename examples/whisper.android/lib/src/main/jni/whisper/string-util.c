//
// Created by tim.weng on 2025/9/4.
//

// jni_utf_sanitize.c  (C file)
// Requires: -std=c11 (or c99)
// Build: include this file in the same target as jni.c (C language)

#include "string-util.h"
#include <jni.h>
#include <stdint.h>
#include <stdlib.h>

#define REPLACEMENT_CHAR ((jchar)0xFFFD)

static void append_codepoint_u16(jchar **buf, jsize *len, jsize *cap, uint32_t cp) {
    // Needs 1 or 2 jchar
    jsize need = (cp <= 0xFFFF) ? 1 : 2;
    if (*len + need > *cap) {
        jsize new_cap = (*cap == 0) ? 64 : (*cap * 2);
        while (*len + need > new_cap) new_cap *= 2;
        jchar *nb = (jchar *)realloc(*buf, (size_t)new_cap * sizeof(jchar));
        if (!nb) {
            // Rare OOM: insert U+FFFD and return (avoid crash)
            if (*len < *cap) {
                (*buf)[(*len)++] = REPLACEMENT_CHAR;
            }
            return;
        }
        *buf = nb;
        *cap = new_cap;
    }

    if (cp <= 0xFFFF) {
        (*buf)[(*len)++] = (jchar)cp;
    } else {
        cp -= 0x10000u;
        (*buf)[(*len)++] = (jchar)(0xD800u + (cp >> 10));
        (*buf)[(*len)++] = (jchar)(0xDC00u + (cp & 0x3FFu));
    }
}

static void append_replacement(jchar **buf, jsize *len, jsize *cap) {
    append_codepoint_u16(buf, len, cap, 0xFFFDu);
}

// Convert UTF-8 string (possibly broken/truncated) to UTF-16 buffer (caller must free(*out))
static void utf8_to_utf16_sanitize_c(const char *s, jchar **out, jsize *out_len) {
    const unsigned char *p = (const unsigned char *)(s ? s : "");
    jchar *buf = NULL;
    jsize len = 0, cap = 0;

    while (*p) {
        uint32_t cp = 0;

        if (*p < 0x80) {                         // 1-byte ASCII
            cp = *p++;
            append_codepoint_u16(&buf, &len, &cap, cp);
        } else if ((*p & 0xE0) == 0xC0) {        // 2-byte sequence
            if ((p[1] & 0xC0) != 0x80) { append_replacement(&buf, &len, &cap); p += 1; continue; }
            cp = ((p[0] & 0x1F) << 6) | (p[1] & 0x3F);
            // overlong
            if (cp < 0x80) cp = 0xFFFDu;
            p += 2;
            append_codepoint_u16(&buf, &len, &cap, cp);
        } else if ((*p & 0xF0) == 0xE0) {        // 3-byte sequence
            if ((p[1] & 0xC0) != 0x80 || (p[2] & 0xC0) != 0x80) { append_replacement(&buf, &len, &cap); p += 1; continue; }
            cp = ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
            // overlong or surrogate range
            if (cp < 0x800 || (cp >= 0xD800 && cp <= 0xDFFF)) cp = 0xFFFDu;
            p += 3;
            append_codepoint_u16(&buf, &len, &cap, cp);
        } else if ((*p & 0xF8) == 0xF0) {        // 4-byte sequence
            if ((p[1] & 0xC0) != 0x80 || (p[2] & 0xC0) != 0x80 || (p[3] & 0xC0) != 0x80) { append_replacement(&buf, &len, &cap); p += 1; continue; }
            cp = ((p[0] & 0x07) << 18) | ((p[1] & 0x3F) << 12) | ((p[2] & 0x3F) << 6) | (p[3] & 0x3F);
            // overlong or > U+10FFFF
            if (cp < 0x10000u || cp > 0x10FFFFu) cp = 0xFFFDu;
            p += 4;
            append_codepoint_u16(&buf, &len, &cap, cp);
        } else {                                  // Invalid leading byte
            append_replacement(&buf, &len, &cap);
            p += 1;
        }
    }

    *out = buf;
    *out_len = len;
}

// Public helper: from UTF-8 (possibly invalid) create jstring (via NewString / UTF-16)
jstring NewJStringFromUtf8(JNIEnv *env, const char *utf8) {
    jchar *buf = NULL;
    jsize len = 0;
    utf8_to_utf16_sanitize_c(utf8, &buf, &len);
    if (!buf) {
        // Empty string or OOM: still return empty string
        return (*env)->NewString(env, (const jchar*)u"", 0);
    }
    jstring js = (*env)->NewString(env, buf, len);
    free(buf);
    return js;
}