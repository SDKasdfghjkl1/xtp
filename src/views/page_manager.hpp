#pragma once
#include "playing_page.hpp"
#include "playlist_page.hpp"
#include <atomic>
#include <chrono>
#include <ftxui/ftxui.hpp>
#include <thread>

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
  ViewPagePlaying playing_page_;
  ViewPagePlaylist playlist_page_;
  Component root_;

public:
  ViewPageManager(Audio &audio, Config &config, PlayLists &playlists)
      : audio_(audio),
        playing_page_(audio, config),
        playlist_page_(audio, config, playlists, [this] { switchTo(Page::Playing); }) {
    Component tabs =
        Container::Tab({playing_page_.load(), playlist_page_.load()}, &active_page_);
    root_ = tabs | CatchEvent([this](Event e) {
      // F1：播放页；F2：歌单页
      if (e == Event::F1) {
        switchTo(Page::Playing);
        return true;
      }
      if (e == Event::F2) {
        switchTo(Page::Playlist);
        return true;
      }
      // 歌曲播放结束：在界面线程按当前播放模式自动切歌/循环
      if (e == Event::Custom) {
        audio_.handleTrackFinished();
        return false;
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
