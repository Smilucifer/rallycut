# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Build & Run

```bash
# Configure (from repo root, uses vcpkg + Qt6)
cmake -B build -G "Ninja" -DCMAKE_BUILD_TYPE=Debug

# Build everything
cmake --build build

# Run the desktop app
./build/qt-frontend/RallyCut.exe

# Run C++ tests (libbadminton)
cmake --build build --target test_json
./build/libbadminton/test_json.exe

# Run Python tests
pytest python/ -v

# Run Python worker directly (for debugging)
cd python && python -m engine.worker --session-id test --video-path <path_to_video>
```

## Architecture

This is a Qt6 C++ desktop app for badminton match video auto-cut + review. It replaces a previous Tauri+Rust+React prototype — the `docs/` directory captures the design intent from that era but the actual stack is Qt, not Tauri.

### Four-layer design

1. **Python Analysis Engine** (`python/engine/`) — Reads video, detects candidate rally windows, refines boundaries, emits structured events. Knows nothing about Qt or desktop UI.
2. **libbadminton** (`libbadminton/`) — C++ shared library: domain models, session state machine singleton (`CoreRuntime`), Python worker orchestration via `QProcess`, observer-based snapshot notifications, C FFI (`c_api.h`) for future mobile interop.
3. **Qt6 Frontend** (`qt-frontend/`) — Qt Widgets desktop UI consuming libbadminton API through `AppController`.
4. **IPC Protocol** — Python → C++ communication via stdout JSON-lines (one JSON object per line).

### Current Status (2026-04-28)

**已完成：**
- 顶层 CMake workspace 连接 `libbadminton` + `qt-frontend` 在同一构建图
- Qt 前端主界面已更名为 **RallyCut**
- 自定义深色 Fluent 风格窗口壳：标题栏、左侧视频库/切片栏、右侧预览区、底部状态/导出栏
- QMediaPlayer / QVideoWidget / QAudioOutput 已接入，支持音视频播放
- 导入视频后 Preview 可显示原视频第一帧，后台自动延迟启动分析队列
- 点击切片后 Preview 进入片段预览模式；仅用户主动点击切片时才切换到片段模式
- 刷新切片时不自动暂停播放，不自动跳到首个切片
- 切片模式时间轴使用锁定视窗 `(初始前边界-5s, 初始后边界+5s)`，后续拖边界不改变视窗
- TimelineSlider 已替换旧 trim handles，并支持拖拽调边界
- Python worker 通过 QProcess 启动，`python/engine/worker.py` 是入口
- 多视频库已接入，支持切换、删除、独立状态保留
- 视频导入后自动进入分析队列；首个视频自动进入完整预览，后续视频排队分析但不抢当前视图
- 切片列表采用渐进式节流展示（后台可先分析完，前台按固定节奏慢慢展示）
- 导出工作流保留在底栏，支持导出目录选择与所选切片导出
- 领域模型、JSON 序列化、observer 模式、C FFI 均已完成

**已清理（2026-04-28）：**
- 删除了 `python/worker/` mock 目录（旧版硬编码 demo 数据，无代码引用）
- 删除了死代码 `ClipListModel.h/.cpp`（QAbstractListModel，从未实例化）
- 删除了死代码 `pickOutputDirectory()`（libbadminton 存根 + C API）
- 修复了 `Config::pythonWorkerPath` 默认值从 `"python/worker"` 改为 `"python/"`
- `transportBarStub` 更名为 `transportBar`

**待实现：**
1. HTTP server（`http_server.h/cpp` 目前是空壳）
2. Session 持久化/恢复
3. GitHub 分发打包流程（portable zip / installer / release）

### Key files

| Layer | Files |
|-------|-------|
| Domain models | `libbadminton/include/badminton/session.h` (enums + structs mirroring the old Rust types) |
| Public C++ API | `libbadminton/include/badminton/badminton.h` |
| JSON serialization | `libbadminton/include/badminton/json_serializer.h`, `src/json_serializer.cpp` |
| Runtime singleton | `libbadminton/src/runtime.h` (`CoreRuntime`) |
| Python worker runner | `libbadminton/include/badminton/orchestrator.h`, `src/ipc/python_worker.cpp` |
| IPC message types | `libbadminton/src/ipc/messages.h` |
| Qt controller | `qt-frontend/src/app/AppController.h/.cpp` |
| Main window | `qt-frontend/src/ui/MainWindow.h/.cpp` |
| Video preview | `qt-frontend/src/ui/preview/PreviewPanel.h/.cpp` |
| Action bar | `qt-frontend/src/ui/actions/ActionBar.h/.cpp` |
| Python worker entry | `python/engine/worker.py` |
| Python protocol helpers | `python/engine/protocol.py` |
| Python analyzer | `python/engine/analyzer.py` |

### Dependencies

- **C++**: Qt6 (Core, Widgets, Multimedia, MultimediaWidgets), nlohmann-json, cpp-httplib (via vcpkg)
- **Python**: stdlib only (no external packages required currently)

## Python Worker Protocol

The Python worker (`python -m engine.worker --session-id <id> --video-path <path>`) emits JSON-lines to stdout:

```
{"type":"analysis_progress","session_id":"s1","payload":{"stage":"scan","message":"...","current":null,"total":null,"percent":null}}
{"type":"clip_discovered","session_id":"s1","payload":{"clip_id":"clip-1","sequence_index":0,"raw_start_time":12.2,...}}
{"type":"clip_refined","session_id":"s1","payload":{"clip_id":"clip-1","effective_start_time":12.1,...}}
{"type":"analysis_completed","session_id":"s1","payload":{"clip_count":3}}
{"type":"analysis_failed","session_id":"s1","payload":{"error":"..."}}
```

The Rust side (`libbadminton/src/ipc/python_worker.cpp`) parses these lines and applies them to the in-memory `SessionData`.

## Key Design Rules

- **Raw vs effective boundaries**: `ClipSnapshot.rawStartTime/rawEndTime` come from the analyzer; `effectiveStartTime/effectiveEndTime` are what review and export use. Manual adjustments only change effective values.
- **Manual adjustment protection**: `clip_refined` events MUST NOT overwrite effective boundaries when `manuallyAdjusted == true` (enforced in `applyEvent()`).
- **Session is single-video, in-memory**: No persistence. Each `selectVideo` resets the session.
- **Observer pattern**: UI subscribes via `badminton::subscribeSnapshot()` — callbacks fire on any state change from a background thread and are marshalled to Qt's main thread with `QMetaObject::invokeMethod`.
- **Python worker** uses the `python/engine/worker.py` module. The C++ orchestrator adds `python/` to `PYTHONPATH`.

## Configuration

`Config` (see `session.h`) is set in `AppController` constructor:
- `pythonWorkerPath` — directory containing the `engine/worker.py` module (points to `python/`)
- `pythonVenvPath` — optional venv path for Python executable
- `ffmpegPath`, `httpHost`, `httpPort`, `outputBaseDir` — currently wired but HTTP server and FFmpeg export are stubs
