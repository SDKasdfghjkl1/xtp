# xtp · 终端音乐播放器

`xtp`是一个使用 C++17 编写的终端 TUI 音乐播放器：在终端里浏览歌单与曲库、播放本地音乐、显示滚动歌词与实时频谱，并支持主题配色和开屏动画。

界面基于 [FTXUI](https://github.com/ArthurSonzogni/FTXUI)，音频播放使用 [miniaudio](https://github.com/mackron/miniaudio)，频谱分析使用 [cava](https://github.com/karlstav/cava) + FFTW，元数据与内嵌歌词由 TagLib 读取，歌单数据存放在 SQLite 中。

## 功能特性

- **播放页**：三栏布局，展示当前歌曲信息、滚动/换行歌词、频谱可视化与播放状态；支持鼠标点击/拖动底部进度条跳转。
- **播放控制**：播放/暂停、上一首/下一首、快退/快进 5 秒；顺序播放、列表循环、单曲循环、随机播放四种模式；1.0x / 1.5x / 2.0x 倍速切换（变调不变速）。
- **歌单管理**：以 SQLite 存储歌曲、歌单及歌单内顺序；支持按「歌单 / 专辑 / 艺术家」分类浏览，创建、重命名、删除歌单，向歌单添加或移除歌曲、调整歌曲顺序、多选/反选、搜索歌名/歌手/专辑。重复导入的歌曲（同一路径）会自动去重。
- **歌词**：优先读取音频同目录下的同名 `.lrc` 外置歌词文件（支持 UTF-8 / UTF-8 BOM 与 `[mm:ss.xx]` 时间标签），没有或解析为空时回退到音频文件的内嵌歌词。
- **音频可视化**：cava 频谱柱状图，提供 9 种纯色与 8 种渐变色可视化配色。
- **个性化设置**：默认歌单、启动后是否自动播放、开屏动画时长（0 为关闭）、主题颜色（9 种）、可视化配色，全部持久化到 `config.json`。
- **其他**：开屏动画、`?` 快捷键帮助浮层、`t` 主题快速设置弹层；播放页内置频谱动画帧录制/回放（`F`/`R`，保存为 `frames.txt`，用于调试与展示）。

## 快速开始

### 环境要求

- 支持 C++17 的编译器（GCC / Clang / MinGW）
- CMake ≥ 3.18
- Git（CMake 的 `FetchContent` 需要用它拉取大部分依赖）
- 可选：Ninja（更快的构建）

首次配置会自动联网下载并编译依赖，需要能访问 Gitee、GitCode、清华镜像和 ghproxy.net（`CMakeLists.txt` 中已配置国内镜像与回退地址）。

### Linux 构建

```bash
# Debian / Ubuntu 可先安装基础工具
sudo apt install build-essential cmake git

git clone https://github.com/pikaqiang-up/xtp.git
cd xtp

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

生成的程序位于 `build/xtp`。

### Windows 构建

推荐使用 **MSYS2 + MinGW-w64（UCRT64）** 工具链，完整步骤、依赖镜像与常见问题见 [BUILD_WINDOWS.md](BUILD_WINDOWS.md)。生成的程序位于 `build/xtp.exe`，建议在 Windows Terminal 中运行。

### 依赖

以下依赖由 CMake 自动获取并静态构建（除平台相关头文件外无需手动安装）：

| 依赖 | 版本 | 用途 |
| --- | --- | --- |
| FTXUI | v7.0.3 | 终端 TUI 界面与布局 |
| miniaudio | 0.11.26 | 音频解码与播放 |
| Lyra | 1.8.0 | 命令行参数解析 |
| TagLib | 2.3.2 | 音频元数据与内嵌歌词 |
| FFTW3 | 3.3.11 | 频谱计算 |
| cava | 1.0.0 | 音频频谱分析（仅取 `cavacore.c`） |
| SQLite Amalgamation | 3.55.0 | 本地数据库 |
| sqlite_modern_cpp | v3.2 | SQLite C++ 封装（仅头文件） |
| nlohmann/json | v3.12.0 | 配置文件读写（仅头文件） |
| platformdirs-cpp | v0.1.0 | 跨平台用户配置目录 |

## 使用

```bash
# 查看帮助
./build/xtp --help

# 启动播放器
./build/xtp

# 导入音乐：支持单个音频文件或目录（目录仅扫描第一层），歌曲会加入默认歌单
./build/xtp -a ~/Music
./build/xtp -a ~/Music/song.flac
```

在终端中按 `?` 可随时查看快捷键帮助。支持的音频格式取决于 TagLib 与 miniaudio，常见格式如 MP3、FLAC、WAV、OGG 等。

### 数据与配置

配置目录默认为 `~/.config/xtp`（Windows 下为 `%USERPROFILE%\.config\xtp`；若自定义路径不可用会回退到 platformdirs 的默认目录）：

| 文件 | 说明 |
| --- | --- |
| `config.json` | 全局配置，可在设置页修改并自动保存 |
| `playlists.db` | SQLite 数据库，保存歌曲、歌单及排序 |

`config.json` 字段说明：

| 字段 | 默认值 | 说明 |
| --- | --- | --- |
| `default_playlist` | `1` | 默认歌单 ID（默认歌单名为「默认歌单」） |
| `theme_color` | `"Green"` | 主题强调色：Green / Cyan / Blue / Purple / Pink / Red / Orange / Yellow / White |
| `visual_palette` | `"Aurora"` | 频谱配色：9 种纯色与 8 种渐变（Aurora、Ocean、Sunset、Ember、Neon、Twilight、Forest、Rainbow） |
| `autoplay` | `false` | 进入播放页后是否自动播放 |
| `splash_seconds` | `10` | 开屏动画显示秒数，`0` 为关闭 |

## 快捷键

| 场景 | 按键 | 功能 |
| --- | --- | --- |
| 全局 | `←/→` | 在页面内切换焦点 |
| 全局 | `↑/↓` | 上下移动选择 |
| 全局 | `Enter` | 确认 / 播放选中的歌曲 |
| 全局 | `F1` - `F3` | 播放页 / 歌单页 / 设置页 |
| 全局 | `q` | 退出播放器（搜索输入时先按 `Esc`） |
| 全局 | `?` | 打开 / 关闭快捷键帮助 |
| 全局 | `t` | 主题设置弹层（`↑/↓` 选择，`←/→` 切换分类，`Enter` 应用，`Esc` 取消） |
| 播放页 | `空格` | 暂停 / 继续播放 |
| 播放页 | `+` / `-` | 倍速切换（1.0x / 1.5x / 2.0x） |
| 播放页 | `,` / `.` | 快退 / 快进 5 秒 |
| 播放页 | `m` | 切换播放模式：顺序 / 列表循环 / 单曲循环 / 随机 |
| 播放页 | `F` / `R` | 录制 / 回放频谱动画帧（`frames.txt`） |
| 播放页 | 鼠标拖动 | 拖动底部进度条跳转到任意位置 |
| 歌单页 | `Tab` / `Shift+Tab` | 切换分类（歌单 / 专辑 / 艺术家） |
| 歌单页 | `Enter` / `Esc` | 进入 / 返回歌曲列表 |
| 歌单页 | `J` / `K` | 在当前歌单内调整歌曲顺序 |
| 歌单页 | `a` / `r` | 全选 / 反选歌曲 |
| 歌单页 | `w` | 歌曲操作：加入歌单 / 删除 / 播放 / 从当前歌单移除；歌单聚焦时重命名 / 删除歌单 |
| 歌单页 | `/` | 搜索歌名 / 歌手 / 专辑（`Esc` 清除） |
| 歌单页 | `空格` | 选择 / 取消选择歌曲 |
| 设置页 | `←/→` 或 `h/l` | 在配置项与具体配置间切换焦点 |
| 设置页 | `↑/↓` 或 `j/k` | 上下选择配置项或具体配置 |
| 设置页 | `Enter` | 进入具体配置 / 应用选中的配置 |
| 设置页 | `←/→` 或 `-/+` | 调整开屏动画显示秒数（0 关闭） |
| 设置页 | `Esc` | 从具体配置返回配置项 |

## 项目结构

```text
src/
├── main.cpp                 # 程序入口：命令行、配置、数据库初始化与页面启动
├── audio/
│   ├── audio.hpp            # 播放列表与播放模式管理
│   └── audio_player/        # miniaudio 播放核心、频谱采样、倍速与时间拉伸
├── playlists/
│   └── playlists.hpp        # SQLite 歌曲/歌单 CRUD 与排序
├── tools/
│   ├── command_line.hpp     # Lyra 命令行解析
│   ├── config.hpp           # JSON 配置与主题/配色定义
│   ├── tools.hpp            # 元数据读取、歌词加载、歌曲解析
│   └── lyrc/                # 内嵌/外置 LRC 歌词解析
├── views/
│   ├── page_manager.hpp     # 页面容器与全局按键分发
│   ├── welcome_page.hpp     # 开屏页
│   ├── playing_page.hpp     # 播放页
│   ├── playlist_page.hpp    # 歌单页
│   ├── playlist_overlayer_page.hpp  # 歌曲操作 / 加入歌单浮层
│   ├── settings_page.hpp    # 设置页
│   └── helper_overlayer_page.hpp    # 快捷键帮助浮层
└── frames/                  # 频谱动画帧录制、保存与回放

docs/                        # 课程设计报告与调试/设计总结
BUILD_WINDOWS.md             # Windows（MSYS2 + MinGW）构建指南
CMakeLists.txt               # 构建脚本与 FetchContent 依赖配置
```

## 设计思路

- **模块化**：按职责拆分为 `views/`、`audio/`、`playlists/`、`tools/`、`frames/`，页面由 `ViewPageManager` 统一管理。
- **UI 优先**：三栏播放页、歌词换行与滚动、多选与浮层交互、主题与频谱配色可配置。
- **单一数据源**：页面组件共享 `Audio`、`Config`、`PlayLists`，避免状态不同步；配置修改立即写回 `config.json`。
- **跨平台**：Linux 与 Windows（MinGW）共用一套 CMake 构建，Windows 下默认静态链接运行库。

## 贡献者

<a href="https://github.com/pikaqiang-up/xtp/graphs/contributors">
  <img src="https://contrib.rocks/image?repo=pikaqiang-up/xtp" alt="贡献者" />
</a>

