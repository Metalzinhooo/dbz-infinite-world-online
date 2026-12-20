#pragma once
#include <stdint.h>
typedef int32_t aaudio_result_t;
typedef struct AAudioStreamStruct AAudioStream;
typedef struct AAudioStreamBuilderStruct AAudioStreamBuilder;
enum { AAUDIO_OK = 0, AAUDIO_ERROR_DISCONNECTED = -899, AAUDIO_FORMAT_PCM_I16 = 1, AAUDIO_USAGE_GAME = 14, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY = 12 };
aaudio_result_t AAudio_createStreamBuilder(AAudioStreamBuilder **b);
void AAudioStreamBuilder_setFormat(AAudioStreamBuilder *b, int32_t format);
void AAudioStreamBuilder_setChannelCount(AAudioStreamBuilder *b, int32_t n);
void AAudioStreamBuilder_setSampleRate(AAudioStreamBuilder *b, int32_t rate);
void AAudioStreamBuilder_setUsage(AAudioStreamBuilder *b, int32_t usage);
void AAudioStreamBuilder_setBufferCapacityInFrames(AAudioStreamBuilder *b, int32_t n);
aaudio_result_t AAudioStreamBuilder_openStream(AAudioStreamBuilder *b, AAudioStream **s);
aaudio_result_t AAudioStreamBuilder_delete(AAudioStreamBuilder *b);
aaudio_result_t AAudioStream_setBufferSizeInFrames(AAudioStream *s, int32_t n);
aaudio_result_t AAudioStream_requestStart(AAudioStream *s);
aaudio_result_t AAudioStream_write(AAudioStream *s, const void *p, int32_t frames, int64_t timeout_ns);
aaudio_result_t AAudioStream_close(AAudioStream *s);
const char *AAudio_convertResultToText(aaudio_result_t r);
