# RallyCut

> A desktop tool for badminton video auto-segmentation, preview, and clip export.  
> 一个用于羽毛球视频自动切片、预览与导出的桌面工具。

---

## Overview | 项目简介

**RallyCut** is a Qt6 C++ desktop application for processing badminton match videos.  
It helps users import one or more source videos, automatically analyze candidate rally clips, preview them in a purpose-built review interface, and export selected clips.

**RallyCut** 是一个基于 Qt6 C++ 的桌面应用，用于处理羽毛球比赛视频。  
它支持导入一个或多个原始视频，自动分析候选回合片段，在专门的审片界面中预览，并导出选中的切片。

---

## Current Features | 当前功能

### Video workflow | 视频工作流
- Import one or more videos into the library  
  导入一个或多个视频到视频库
- Automatically enqueue imported videos for analysis  
  导入后自动进入分析队列
- Keep the current viewing context stable while later videos analyze in the background  
  后续视频在后台分析时不抢占当前查看内容

### Preview and review | 预览与审片
- Show the first frame of the original video after import  
  导入后直接显示原视频第一帧
- Continue playback while clip metadata refreshes  
  切片刷新时不强制暂停播放
- Switch to clip preview mode only when the user explicitly selects a clip  
  只有用户主动点击切片时才进入片段预览模式
- In clip mode, the timeline uses a locked local window around the original clip bounds for easier adjustment  
  切片模式下，时间轴锁定在原始片段边界附近的局部窗口内，方便微调
- Adjust clip boundaries during analysis and see the updated bounds immediately  
  可在分析进行中直接微调切片边界，并立即看到最新边界结果
- Keep detailed analysis progress in the bottom action bar with elapsed time, percent, ETA, and stage text  
  在底部状态栏集中显示分析遥测，包括已用时间、百分比、ETA 与阶段文案

### Clip management | 切片管理
- Progressive clip reveal in the sidebar instead of instant bulk refresh  
  左侧切片列表渐进式展示，而不是一次性全部刷出
- Checkbox-based clip selection for export  
  使用复选框选择待导出的切片
- Remove individual clips and videos  
  支持删除单个切片和视频

### Export | 导出
- Choose an output directory  
  选择导出目录
- Export selected clips  
  导出选中的切片

---

## UI Status | 界面状态

The current UI has been redesigned into a dark Fluent-inspired desktop interface with:  
当前界面已重构为深色 Fluent 风格桌面应用，包括：

- Custom title bar  
  自定义标题栏
- Left video library and clip sidebar  
  左侧视频库与切片侧栏
- Large preview area with dedicated transport controls  
  大预览区与独立播放控制区
- Bottom status and export action bar  
  底部状态与导出操作栏

---

## Architecture | 架构概览

RallyCut currently uses a 4-layer design:  
RallyCut 当前采用四层架构：

1. **Python Analysis Engine** (`python/engine/`)  
   Detects candidate windows and emits analysis events and telemetry snapshots.  
   负责检测候选片段，并输出分析事件与遥测快照。

2. **libbadminton** (`libbadminton/`)  
   C++ shared library for domain models, session state, worker orchestration, telemetry mapping, and export flow.  
   C++ 共享库，负责领域模型、会话状态、worker 调度、遥测映射和导出流程。

3. **Qt Frontend** (`qt-frontend/`)  
   Qt Widgets desktop UI built around preview, review, and export workflows.  
   基于 Qt Widgets 的桌面界面，围绕预览、审片和导出工作流构建。

4. **IPC Protocol**  
   Python worker communicates with C++ through stdout JSON lines.  
   Python worker 通过 stdout JSON Lines 与 C++ 通信。

---

## Build | 构建方法

### Requirements | 环境要求
- Windows 11
- Qt 6
- CMake
- Ninja
- vcpkg
- MSVC / Visual Studio Build Tools

### Configure | 配置
From the repository root:  
在仓库根目录执行：

```bash
cmake -B build -G "Ninja" -DCMAKE_BUILD_TYPE=Debug
```

### Build app | 构建应用
```bash
cmake --build build --target RallyCut
```

### Run app | 运行应用
```bash
./build/qt-frontend/RallyCut.exe
```

### Build test target | 构建测试目标
```bash
cmake --build build --target test_json
./build/libbadminton/test_json.exe
```

---

## Project Structure | 目录结构

```text
libbadminton/   C++ core library
qt-frontend/    Qt desktop UI
python/         Python analysis worker
docs/           Design notes, specs, and project docs
build/          Local build output (ignored by git)
```

```text
libbadminton/   C++ 核心库
qt-frontend/    Qt 桌面前端
python/         Python 分析 worker
docs/           设计说明、规格文档与项目文档
build/          本地构建输出（git 忽略）
```

---

## Status | 当前阶段

This project is in active development.  
The core review workflow is already usable, while packaging, persistence, and release distribution are still being improved.

项目当前处于活跃开发阶段。  
核心审片流程已经可用，当前已具备分析遥测展示、运行中边界微调与稳定关闭能力，但打包、持久化和正式发布流程仍在完善中。

---

## Notes | 说明

- This repository currently focuses on the Windows desktop build.  
  当前仓库主要面向 Windows 桌面版本。
- Some docs in `docs/` reflect earlier phases of the project and may lag behind the latest UI/UX changes.  
  `docs/` 中的部分文档反映的是更早阶段的设计，可能略落后于最新 UI/UX 改动。

---

## Name | 命名

- App name: **RallyCut**  
  应用名：**RallyCut**
- Recommended GitHub repository name: **rallycut**  
  推荐 GitHub 仓库名：**rallycut**
