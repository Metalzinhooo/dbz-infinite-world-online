/* (the JDK's jni.h with these types: Android's are the same on arm64) */
#pragma once
#define JNIEXPORT __attribute__((visibility("default")))
#define JNIIMPORT
#define JNICALL
typedef int jint;
typedef long jlong;
typedef signed char jbyte;
