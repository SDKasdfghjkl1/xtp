#pragma once
#include "playing_page.hpp"
#include "playlist_page.hpp"
#include "settings_page.hpp"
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
    Settings = 2,
  };

private:
  int active_page_ = static_cast<int>(Page::Playing);
  std::atomic<int> visible_page_{static_cast<int>(Page::Playing)};
  Audio &audio_;
  Config &config_;
  ViewPagePlaying playing_page_;
  ViewPagePlaylist playlist_page_;
  ViewPageSettings settings_page_;
  Component root_;
  bool help_visible_ = false;
  bool theme_visible_ = false;
  int theme_selected_ = 0;

  Component makeThemeModal() {
    return Renderer([this] {
      const auto &list = Config::themes();
      Elements lines;
      lines.push_back(hbox({text("配色主题") | bold | size(WIDTH, EQUAL, 18),
                            text("频谱渐变预览") | bold}));
      lines.push_back(separator());
      for (int i = 0; i < static_cast<int>(list.size()); ++i) {
        const auto &th = list[i];
        const bool selected = (i == theme_selected_);
        const string marker = selected ? "▶ " : "  ";
        const string current =
            (th.name == config_.color_scheme_name) ? "  ✓ 当前" : "";
        Element name_el = text(marker + th.name + current) | bold |
                          color(th.accent) | size(WIDTH, EQUAL, 18);
        Elements swatches;
        for (int s = 0; s < 12; ++s) {
          float t = s / 11.0f;
          Color c;
          if (t <= 0.5f) {
            c = Color::Interpolate(t * 2.0f, th.low, th.mid);
          } else {
            c = Color::Interpolate((t - 0.5f) * 2.0f, th.mid, th.high);
          }
          swatches.push_back(text("█") | color(c));
        }
        Element bar_el = hbox(std::move(swatches));
        if (selected) {
          bar_el = bar_el | bold;
        }
        lines.push_back(hbox({name_el, bar_el}));
      }
      lines.push_back(separator());
      lines.push_back(text("当前主题：" + config_.color_scheme_name) | dim);
      lines.push_back(text("↑/↓ 选择   Enter 应用   Esc / q 取消") | dim |
                      hcenter);
      return window(text("配色主题"), vbox(std::move(lines))) |
             bgcolor(Color::Black) | size(WIDTH, LESS_THAN, 56) | center;
    });
  }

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
          {"F1 - F3", "播放页 / 歌单页 / 设置页"},
          {"q", "退出播放器（搜索输入时先按 Esc）"},
          {"h", "打开 / 关闭本帮助"},
          {"t", "配色主题弹层：↑/↓ 选择，Enter 应用，Esc 取消"},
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
        playlist_page_(audio, config, playlists, [this] { switchTo(Page::Playing); }),
        settings_page_(config, playlists) {
      Component tabs =
          Container::Tab({playing_page_.load(), playlist_page_.load(), settings_page_.load()},
                         &active_page_);
    Component help_modal = makeHelpModal();
    Component theme_modal = makeThemeModal();
    root_ = Modal(Modal(tabs, help_modal, &help_visible_), theme_modal,
                  &theme_visible_) |
            CatchEvent([this](Event e) {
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
      // t：打开/关闭配色主题选择弹层（搜索输入中不拦截）
      if ((e == Event::Character('t') || e == Event::Character('T')) &&
          !typing_in_search && !help_visible_) {
        if (!theme_visible_) {
          theme_selected_ = config_.themeIndex();
        }
        theme_visible_ = !theme_visible_;
        return true;
      }
      if (theme_visible_) {
        const int n = static_cast<int>(Config::themes().size());
        if (e == Event::ArrowUp) {
          theme_selected_ = (theme_selected_ - 1 + n) % n;
          return true;
        }
        if (e == Event::ArrowDown) {
          theme_selected_ = (theme_selected_ + 1) % n;
          return true;
        }
        if (e == Event::Return) {
          config_.setColorScheme(theme_selected_);
          theme_visible_ = false;
          return true;
        }
        if (e == Event::Escape || e == Event::Character('q') ||
            e == Event::Character('Q')) {
          theme_visible_ = false;
          return true;
        }
        if (e.is_mouse() && e.mouse().button == Mouse::Left &&
            e.mouse().motion == Mouse::Pressed) {
          theme_visible_ = false;
        }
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
      // F1：播放页；F2：歌单页；F3：设置页
      if (e == Event::F1) {
        switchTo(Page::Playing);
        return true;
      }
      if (e == Event::F2) {
        switchTo(Page::Playlist);
        return true;
      }
      if (e == Event::F3) {
        switchTo(Page::Settings);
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
