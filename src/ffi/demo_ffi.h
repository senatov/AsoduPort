#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ASODU_FFI_MAX_CHANNELS 16
#define ASODU_FFI_MAX_COMPUTED 8
#define ASODU_FFI_MAX_REPORTS 200
#define ASODU_FFI_MAX_INDICATORS 64

typedef struct AsoduDemo AsoduDemo;

typedef struct AsoduFfiChannel {
    char code[16];
    char name[64];
    double raw_value;
    double filtered_value;
    double value;
    double low_limit;
    double high_limit;
    int low_limit_set;
    int high_limit_set;
    int discrete;
    int alarm;
    int processing_valid;
    int validity_alarm;
    int regulation_alarm;
    int rate_alarm;
    char error[128];
} AsoduFfiChannel;

typedef struct AsoduFfiComputed {
    char report_code[16];
    char base_tag_code[16];
    int mode; /* 0 = average, 1 = integral */
    double value;
    uint64_t sample_count;
    int valid;
    int archive_enabled;
    char error[128];
} AsoduFfiComputed;

typedef struct AsoduFfiReport {
    char report_code[16];
    int year;
    int month;
    int day;
    int shift;
    double value;
    uint64_t sample_count;
    int64_t period_start;
    int64_t period_end;
} AsoduFfiReport;

typedef struct AsoduFfiSnapshot {
    size_t channel_count;
    AsoduFfiChannel channels[ASODU_FFI_MAX_CHANNELS];
    size_t computed_count;
    AsoduFfiComputed computed[ASODU_FFI_MAX_COMPUTED];
    size_t report_count;
    AsoduFfiReport reports[ASODU_FFI_MAX_REPORTS];
    char shift_label[128];
} AsoduFfiSnapshot;

typedef struct AsoduFfiIndicator {
    int channel;
    int kind; /* 0 = bar, 1 = lamp */
    int x;
    int y;
    int w;
    int h;
    int r;
} AsoduFfiIndicator;

typedef struct AsoduFfiMapping {
    size_t count;
    size_t mapped_count;
    size_t unmapped_count;
    size_t invalid_count;
    AsoduFfiIndicator items[ASODU_FFI_MAX_INDICATORS];
} AsoduFfiMapping;

AsoduDemo* asodu_demo_create(const char* database_path,
                             char* error, size_t error_capacity);
void asodu_demo_destroy(AsoduDemo* demo);
int asodu_demo_advance(AsoduDemo* demo, double simulation_time,
                       char* error, size_t error_capacity);
int asodu_demo_persist(AsoduDemo* demo, double simulation_time,
                       char* error, size_t error_capacity);
int asodu_demo_snapshot(AsoduDemo* demo, AsoduFfiSnapshot* output);
int asodu_demo_load_indicators(AsoduDemo* demo, int slide_index,
                               const char* file, int slide_width, int slide_height,
                               AsoduFfiMapping* output,
                               char* error, size_t error_capacity);

#ifdef __cplusplus
}
#endif
