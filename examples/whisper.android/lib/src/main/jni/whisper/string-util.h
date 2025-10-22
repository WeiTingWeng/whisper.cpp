//
// Created by tim.weng on 2025/9/4.
//

#ifndef WHISPERCPPDEMO_STRING_UTIL_H
#define WHISPERCPPDEMO_STRING_UTIL_H

#include <jni.h>

#ifdef __cplusplus
extern "C" {
#endif

jstring NewJStringFromUtf8(JNIEnv *env, const char *utf8);

#ifdef __cplusplus
}
#endif

#endif //WHISPERCPPDEMO_STRING_UTIL_H
