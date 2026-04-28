#pragma once

// C FFI for Swift (iOS) / Kotlin (Android) interop.
// All functions are extern "C", use opaque handles, and return error codes.

#include <stdint.h>

#ifdef _WIN32
  #ifdef BADMINTON_EXPORT
    #define BADMINTON_API __declspec(dllexport)
  #else
    #define BADMINTON_API __declspec(dllimport)
  #endif
#else
  #define BADMINTON_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef void* badminton_handle_t;
typedef void (*badminton_snapshot_cb)(const char* json, void* userdata);

BADMINTON_API badminton_handle_t badminton_create(const char* config_json);
BADMINTON_API void badminton_destroy(badminton_handle_t handle);
BADMINTON_API const char* badminton_last_error(badminton_handle_t handle);

BADMINTON_API int badminton_select_video(badminton_handle_t handle, const char* path);
BADMINTON_API int badminton_start_analysis(badminton_handle_t handle);
BADMINTON_API int badminton_stop_analysis(badminton_handle_t handle);
BADMINTON_API const char* badminton_snapshot_json(badminton_handle_t handle);
BADMINTON_API int badminton_subscribe_snapshot(badminton_handle_t handle,
                                               badminton_snapshot_cb cb,
                                               void* userdata);
BADMINTON_API void badminton_unsubscribe_snapshot(badminton_handle_t handle, int handle_id);

BADMINTON_API int badminton_set_clip_export_checked(badminton_handle_t handle,
                                                     const char* clip_id,
                                                     int checked);
BADMINTON_API int badminton_adjust_boundary(badminton_handle_t handle,
                                            const char* clip_id,
                                            double start_time,
                                            double end_time);
BADMINTON_API int badminton_remove_clip(badminton_handle_t handle, const char* clip_id);
BADMINTON_API int badminton_clear_video(badminton_handle_t handle);

BADMINTON_API int badminton_export_clips(badminton_handle_t handle,
                                         const char* output_dir,
                                         const char* const* clip_ids,
                                         int clip_count);

#ifdef __cplusplus
}
#endif
