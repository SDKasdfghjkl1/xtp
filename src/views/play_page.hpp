#pragma once
#include "../audio/audio.hpp"
#include "../frames/frames.h"
#include "../tools/config.hpp"
#include "../tools/tools.hpp"
#include <ftxui/ftxui.hpp>

using namespace ftxui;

class ViewPagePlay {
private:
  Audio &audio_;
  Config &config_;
  FramePlayer &frame_player_;
  string &frame_status_;

  Component sidebar_;
  Component control_bar_;
  Component visible_bar_;
  Component lyrics_;
  Component progress_bar_;
  Component root_;

  string duration_path_;
  uint duration_ms_ = 0;
  string lyrics_source_;
  vector<Lyrc> lyric_lines_;

  Component makeSidebar() {
    vector<Component> buttons;
    if (audio_.music_list.empty()) {
      buttons.push_back(Button("无播放列表", [] {}, ButtonOption::Ascii()));
    } else {
      for (size_t i = 0; i < audio_.music_list.size(); ++i) {
        ButtonOption button_option = ButtonOption::Ascii();
        button_option.transform = [this, i](const EntryState &state) {
          Element e = text(state.label);
          if (i == audio_.playid) {
            e = e | color(config_.color_scheme);
          }
          if (state.focused) {
            e = e | inverted;
          }
          return e;
        };
        buttons.push_back(Button(
            audio_.music_list[i].title,
            [this, i] { audio_.switchById(static_cast<uint>(i)); },
            button_option));
      }
    }
    Component buttons_menu = Container::Vertical(std::move(buttons));
    return Renderer(buttons_menu, [buttons_menu]() {
      return buttons_menu->Render() | yframe | size(WIDTH, EQUAL, 30) | border;
    });
  }

  Component makeControlBar() {
    Component control_menu = Container::Horizontal(
        {Button("上一首", [this] { audio_.pre(); }, ButtonOption::Ascii()),
         Button("暂停/播放", [this] { audio_.toggle(); }, ButtonOption::Ascii()),
         Button("下一首", [this] { audio_.next(); }, ButtonOption::Ascii())});
    return Renderer(control_menu, [control_menu]() {
      return control_menu->Render() | size(HEIGHT, EQUAL, 1);
    });
  }

  Component makeVisibleBar() {
    return Renderer([this] {
      Elements v_gauges;
      auto data_col = frame_player_.active() ? frame_player_.bars()
                                             : audio_.getVisualizerBars();
      for (float i : data_col) {
        v_gauges.push_back(
            gaugeUp(i) |
            color(Color::Interpolate(i, Color::Grey100, config_.color_scheme)) |
            flex);
      }
      return hbox(std::move(v_gauges));
    });
  }

  Component makeLyricsShow() {
    return Renderer([this]() {
      if (audio_.music_list.empty() ||
          audio_.playid >= audio_.music_list.size()) {
        return vbox({text("NO FILE")});
      }
      const auto &song = audio_.music_list[audio_.playid];
      if (song.lyrics != lyrics_source_) {
        lyrics_source_ = song.lyrics;
        lyric_lines_ = Tools::jsonToLyrics(lyrics_source_);
      }

      Elements v_lyrics_ros;
      const uint32_t pos = audio_.getPositionMs();
      size_t current = 0;
      for (size_t i = 0; i < lyric_lines_.size(); ++i) {
        if (lyric_lines_[i].start_time <= static_cast<int>(pos)) {
          current = i;
        } else {
          break;
        }
      }
      for (size_t i = 0; i < lyric_lines_.size(); ++i) {
        if (i == current) {
          v_lyrics_ros.push_back(text(lyric_lines_[i].lyrc) | hcenter |
                                 color(config_.color_scheme) | focus);
        } else {
          v_lyrics_ros.push_back(text(lyric_lines_[i].lyrc) | hcenter);
        }
      }
      return vbox(std::move(v_lyrics_ros)) | frame;
    });
  }

  Component makeProgressBar() {
    return Renderer([this] {
      if (audio_.music_list.empty() ||
          audio_.playid >= audio_.music_list.size()) {
        return hbox({text(frame_status_ + " ") | color(Color::Yellow),
                     text("0%") | size(WIDTH, EQUAL, 3), gaugeRight(0)});
      }

      const auto &play_now = audio_.music_list[audio_.playid];
      if (play_now.file_path != duration_path_) {
        duration_path_ = play_now.file_path;
        duration_ms_ = Tools::getSumTimeFromSong(play_now.file_path);
      }

      int data_progress = 0;
      if (duration_ms_ > 0) {
        data_progress = static_cast<int>(audio_.getPositionMs() * 100.0f /
                                         duration_ms_);
        data_progress = std::clamp(data_progress, 0, 100);
      }
      return hbox({text(frame_status_ + " ") | color(Color::Yellow),
                   text(to_string(data_progress) + "%") |
                       size(WIDTH, EQUAL, 3),
                   gaugeRight(data_progress / 100.0f)});
    });
  }

public:
  ViewPagePlay(Audio &audio, Config &config, FramePlayer &frame_player,
               string &frame_status)
      : audio_(audio),
        config_(config),
        frame_player_(frame_player),
        frame_status_(frame_status) {
    sidebar_ = makeSidebar();
    control_bar_ = makeControlBar();
    visible_bar_ = makeVisibleBar();
    lyrics_ = makeLyricsShow();
    progress_bar_ = makeProgressBar();

    auto root_menu = Container::Vertical({sidebar_, control_bar_});
    root_ = Renderer(root_menu, [this] {
      return window(text("xtp"),
                    vbox({hbox({vbox({sidebar_->Render(),
                                      control_bar_->Render()}),
                                visible_bar_->Render(),
                                lyrics_->Render()}) |
                              yflex,
                          progress_bar_->Render() | size(HEIGHT, EQUAL, 1)}));
    });
  }

  Component load() { return root_; }
};
