#pragma once
#include "playing_page.hpp"
#include "playlist_page.hpp"
#include <atomic>
#include <chrono>
#include <ftxui/ftxui.hpp>
#include <thread>
#include <utility>
#include <vector>

using namespace ftxui;

// 页面管理器：负责播放页与歌单页之间的切换
class ViewPageManager {
public:
  enum class Page {
    Playing = 0,
    Playlist = 1,
  };

private:
  int active_page_ = static_cast<int>(Page::Playing);
  std::atomic<int> visible_page_{static_cast<int>(Page::Playing)};
  Audio &audio_;
  Config &config_;
  ViewPagePlaying playing_page_;
  ViewPagePlaylist playlist_page_;
  Component root_;
  bool help_visible_ = false;

  Component makeHelpModal() {
    return Renderer([this] {
      static const vector<pair<string, string>> rows = {
          {"空格", "暂停 / 继续播放"},
          {"← / →", "在页面内切换焦点"},
          {"↑ / ↓", "上下移动选择"},
          {"Tab", "在歌单页切换侧栏 / 歌曲列表"},
          {"Enter", "确认 / 播放选中的歌曲"},
          {"+ / -", "倍速切换（1.0x / 1.5x / 2.0x）"},
          {", / .", "快退 / 快进 5 秒（播放页）"},
          {"m", "播放模式：顺序 / 列表循环 / 单曲循环 / 随机"},
          {"F / R", "动画帧录制 / 回放"},
          {"J / K", "歌单内调整歌曲顺序"},
          {"a / r", "全选 / 反选歌曲（歌单页）"},
          {"w", "歌曲操作：加入歌单 / 删除 / 播放 / 移除"},
          {"/", "搜索歌名 / 歌手 / 专辑（歌单页）"},
          {"F1 / F2", "播放页 / 歌单页"},
          {"q", "退出播放器（搜索输入时先按 Esc）"},
          {"h", "打开 / 关闭本帮助"},
          {"t", "切换配色主题：Green / Cyan / Pink / Orange"},
      };
      Elements lines;
      lines.push_back(hbox({text("快捷键") | bold | size(WIDTH, EQUAL, 10),
                            text("功能") | bold}));
      lines.push_back(separator());
      for (const auto &row : rows) {
        lines.push_back(hbox({text(row.first) | bold | color(Color::CyanLight) |
                                  size(WIDTH, EQUAL, 10),
                              text(row.second)}));
      }
      lines.push_back(separator());
      lines.push_back(text("按 h / Esc / Enter / q 或点击任意处关闭") | dim | hcenter);
      return window(text("快捷键帮助"), vbox(std::move(lines))) |
             bgcolor(Color::Black) | size(WIDTH, LESS_THAN, 72) | center;
    });
  }

public:
  ViewPageManager(Audio &audio, Config &config, PlayLists &playlists)
      : audio_(audio),
        config_(config),
        playing_page_(audio, config),
        playlist_page_(audio, config, playlists, [this] { switchTo(Page::Playing); }) {
    Component tabs =
        Container::Tab({playing_page_.load(), playlist_page_.load()}, &active_page_);
    Component help_modal = makeHelpModal();
    root_ = Modal(tabs, help_modal, &help_visible_) | CatchEvent([this](Event e) {
      // 歌曲播放结束：在界面线程按当前播放模式自动切歌/循环
      if (e == Event::Custom) {
        audio_.handleTrackFinished();
        return false;
      }
      // h：打开/关闭快捷键帮助（搜索输入中不拦截，让 h 作为普通字符输入）
      const bool typing_in_search =
          active_page_ == static_cast<int>(Page::Playlist) &&
          playlist_page_.isSearchInputActive();
      if ((e == Event::Character('h') || e == Event::Character('H')) &&
          !typing_in_search) {
        help_visible_ = !help_visible_;
        return true;
      }
      // t：切换配色主题（搜索输入中不拦截）
      if ((e == Event::Character('t') || e == Event::Character('T')) &&
          !typing_in_search) {
        config_.cycleColorScheme(1);
        return true;
      }
      if (help_visible_) {
        if (e == Event::Escape || e == Event::Return ||
            e == Event::Character('q') || e == Event::Character('Q') ||
            e == Event::Character(' ') || e == Event::Character('h') ||
            e == Event::Character('H')) {
          help_visible_ = false;
          return true;
        }
        if (e.is_mouse() && e.mouse().button == Mouse::Left &&
            e.mouse().motion == Mouse::Pressed) {
          help_visible_ = false;
        }
        return true;
      }
      // F1：播放页；F2：歌单页
      if (e == Event::F1) {
        switchTo(Page::Playing);
        return true;
      }
      if (e == Event::F2) {
        switchTo(Page::Playlist);
        return true;
      }
      return false;
    });
  }

  void switchTo(Page page) {
    active_page_ = static_cast<int>(page);
    visible_page_.store(active_page_);
  }

  // 刷新线程约 10fps 调用：播放页帧逻辑不因切页而停止，歌单页可选刷新
  void refreshFrames() {
    playing_page_.refreshFrames();
  }

  Component load() { return root_; }

  // 开启全屏页面循环
  void loop() {
    ftxui::App app = ftxui::App::Fullscreen();
    std::atomic<bool> quit = false;
    std::thread refresh_thread([&] {
      int frame_tick = 0;
      while (!quit) {
        std::this_thread::sleep_for(std::chrono::milliseconds(33));
        // 约每 100ms 采样/推进一次，约 10fps
        if (++frame_tick >= 3) {
          frame_tick = 0;
          refreshFrames();
          // 播放页需要实时刷新频谱；歌单页内容静态，不再定时重绘
          // （持续重绘会让中文输入法候选框闪烁）
        }
          if (visible_page_.load() == static_cast<int>(Page::Playing) ||
              audio_.hasFinishedTrack()) {
            app.Post(ftxui::Event::Custom);
          }
      }
    });
    app.Loop(root_);
    quit = true;
    refresh_thread.join();
  }

  // 创建页面并运行页面循环
  static void run(Audio &audio, Config &config, PlayLists &playlists) {
    ViewPageManager manager(audio, config, playlists);
    manager.loop();
  }
};
