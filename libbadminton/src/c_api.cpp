#include "badminton/c_api.h"

#include <cstring>
#include <string>

#include "badminton/badminton.h"
#include "badminton/json_serializer.h"

namespace {

struct CInstance {
    std::string lastError;
};

}  // namespace

extern "C" {

BADMINTON_API badminton_handle_t badminton_create(const char* config_json) {
    auto* inst = new CInstance();
    try {
        auto j = nlohmann::json::parse(config_json ? config_json : "{}");
        badminton::Config config = j.get<badminton::Config>();
        badminton::initialize(config);
    } catch (const std::exception& e) {
        inst->lastError = e.what();
    }
    return static_cast<badminton_handle_t>(inst);
}

BADMINTON_API void badminton_destroy(badminton_handle_t handle) {
    badminton::shutdown();
    delete static_cast<CInstance*>(handle);
}

BADMINTON_API const char* badminton_last_error(badminton_handle_t handle) {
    return static_cast<CInstance*>(handle)->lastError.c_str();
}

BADMINTON_API int badminton_select_video(badminton_handle_t handle, const char* path) {
    try {
        badminton::selectVideo(path ? path : "");
        return 0;
    } catch (const std::exception& e) {
        static_cast<CInstance*>(handle)->lastError = e.what();
        return -1;
    }
}

BADMINTON_API int badminton_start_analysis(badminton_handle_t handle) {
    try {
        badminton::startAnalysis();
        return 0;
    } catch (const std::exception& e) {
        static_cast<CInstance*>(handle)->lastError = e.what();
        return -1;
    }
}

BADMINTON_API int badminton_stop_analysis(badminton_handle_t handle) {
    try {
        badminton::stopAnalysis();
        return 0;
    } catch (const std::exception& e) {
        static_cast<CInstance*>(handle)->lastError = e.what();
        return -1;
    }
}

BADMINTON_API const char* badminton_snapshot_json(badminton_handle_t /*handle*/) {
    static thread_local std::string cached;
    auto s = badminton::snapshot();
    cached = nlohmann::json(s).dump();
    return cached.c_str();
}

BADMINTON_API int badminton_subscribe_snapshot(badminton_handle_t /*handle*/,
                                                badminton_snapshot_cb cb,
                                                void* userdata) {
    return badminton::subscribeSnapshot(
        [cb, userdata](const badminton::SessionData& s) {
            if (cb) {
                std::string json = nlohmann::json(s).dump();
                cb(json.c_str(), userdata);
            }
        });
}

BADMINTON_API void badminton_unsubscribe_snapshot(badminton_handle_t /*handle*/, int handle_id) {
    badminton::unsubscribeSnapshot(handle_id);
}

BADMINTON_API int badminton_set_clip_export_checked(badminton_handle_t handle,
                                                     const char* clip_id,
                                                     int checked) {
    try {
        badminton::setClipExportChecked(clip_id ? clip_id : "", checked != 0);
        return 0;
    } catch (const std::exception& e) {
        static_cast<CInstance*>(handle)->lastError = e.what();
        return -1;
    }
}

BADMINTON_API int badminton_adjust_boundary(badminton_handle_t handle,
                                             const char* clip_id,
                                             double start_time,
                                             double end_time) {
    try {
        badminton::adjustClipBoundary(clip_id ? clip_id : "", start_time, end_time);
        return 0;
    } catch (const std::exception& e) {
        static_cast<CInstance*>(handle)->lastError = e.what();
        return -1;
    }
}

BADMINTON_API int badminton_remove_clip(badminton_handle_t handle, const char* clip_id) {
    try {
        badminton::removeClip(clip_id ? clip_id : "");
        return 0;
    } catch (const std::exception& e) {
        static_cast<CInstance*>(handle)->lastError = e.what();
        return -1;
    }
}

BADMINTON_API int badminton_clear_video(badminton_handle_t handle) {
    try {
        badminton::clearSelectedVideo();
        return 0;
    } catch (const std::exception& e) {
        static_cast<CInstance*>(handle)->lastError = e.what();
        return -1;
    }
}

BADMINTON_API int badminton_export_clips(badminton_handle_t handle,
                                          const char* output_dir,
                                          const char* const* clip_ids,
                                          int clip_count) {
    try {
        std::vector<std::string> ids;
        for (int i = 0; i < clip_count; ++i) {
            ids.emplace_back(clip_ids[i] ? clip_ids[i] : "");
        }
        badminton::exportSelectedClips(output_dir ? output_dir : "", ids);
        return 0;
    } catch (const std::exception& e) {
        static_cast<CInstance*>(handle)->lastError = e.what();
        return -1;
    }
}

}  // extern "C"
