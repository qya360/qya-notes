# 青芽便签待办

青芽便签待办（QYa Notes）是一款面向 Windows 10/11 的桌面便签与待办管理工具，提供便签记录、待办清单和日历视图。

## 功能特性

- **便签记录**：快速记录文字内容，本地保存。
- **待办清单**：维护待办事项，支持完成状态管理。
- **日历视图**：按日期查看与安排事项。
- **独立窗口**：轻量窗口界面，支持设置与关于页面。
- **本地存储**：数据保存在本机用户目录，无需联网。

## 系统要求

- Windows 10 / Windows 11（64 位）
- 安装包已包含运行所需组件，无需另行安装运行库

## 安装

下载 `dist/QYaNotes.msi` 双击安装，按向导完成即可。默认安装目录为：

```text
%LOCALAPPDATA%\Programs\qingya\notes
```

安装后会创建桌面快捷方式、开始菜单入口和应用卸载项。卸载可在「Windows 设置 → 应用」中完成。

## 从源码构建

### 环境

- CMake 3.24 及以上
- Visual Studio 2022（C++ 桌面开发工具集）

### 依赖项目

以下源码项目需要与本项目放在同一级目录：

- `qya-viewer`
- `qya-core`
- `qya-platform`

### 构建命令

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

构建产物位于 `build/bin/Release/`。

## 目录结构

```text
app/
  main.cpp            程序入口
  notes_host.cpp      窗口与交互外壳
  pages/              便签、待办与日历页面
module/               预留业务模块
resources/            图标与版本资源
dist/                 安装包
```

## 许可证

Apache License 2.0，详见 [LICENSE](LICENSE)。