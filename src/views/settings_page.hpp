#pragma once
#include "../playlists/playlists.hpp"
#include "../tools/config.hpp"
#include "../tools/tools.hpp"
#include <algorithm>
#include <ftxui/ftxui.hpp>
#include <vector>

using namespace std;
using namespace ftxui;

// 设置页：查看并修改 config.json 中的默认歌单与配色主题
class ViewPageSettings {
private:
  static constexpr int kSidebarWidth = 32;
  static constexpr int kPlaylistNameColumnWidth = 26;
  static constexpr int kPlaylistNameWidth = kPlaylistNameColumnWidth - 10;
  static constexpr int kThemeNameColumnWidth = 20;
  static constexpr size_t kPlaylistScrollSlot = 400000;

  Config &config_;
  PlayLists &playlists_;
  vector<string> item_labels_ = {"默认歌单", "配色主题"};
  int selected_ = 0; // 0：默认歌单，1：配色主题
  int focused_panel_ = 0; // 0：左侧配置项，1：右侧具体配置

  vector<string> right_entries_;
  int right_selected_ = 0;
  int right_focused_entry_ = 0;
  int prepared_panel_ = -1;
  vector<PlayLists::PlaylistTable> playlist_tables_;
  vector<size_t> playlist_song_counts_;

  Component item_menu_;
  Component right_menu_;
  Component sidebar_;
  Component right_panel_;
  Component root_;

  static string playlistLabel(const PlayLists::PlaylistTable &playlist) {
    return playlist.name.empty() ? "未命名歌单" : playlist.name;
  }

  int currentDefaultPlaylistIndex() {
    const vector<PlayLists::PlaylistTable> tables = playlists_.getPlaylistTable();
    for (int i = 0; i < static_cast<int>(tables.size()); ++i) {
      if (tables[i].id == config_.default_playlist) {
        return i;
      }
    }
    return 0;
  }

  void resetRightSelection() {
    if (selected_ == 0) {
      right_selected_ = currentDefaultPlaylistIndex();
    } else {
      right_selected_ = config_.themeIndex();
    }
    right_focused_entry_ = right_selected_;
  }

  void prepareRightPanel() {
    if (prepared_panel_ != selected_) {
      prepared_panel_ = selected_;
      resetRightSelection();
    }
    if (selected_ == 0) {
      playlist_tables_ = playlists_.getPlaylistTable();
      right_entries_.clear();
      playlist_song_counts_.clear();
      right_entries_.reserve(playlist_tables_.size());
      playlist_song_counts_.reserve(playlist_tables_.size());
      for (const auto &table : playlist_tables_) {
        right_entries_.push_back(playlistLabel(table));
        playlist_song_counts_.push_back(
            playlists_.getSongsInPlaylist(table.id).size());
      }
    } else {
      playlist_tables_.clear();
      playlist_song_counts_.clear();
      const auto &themes = Config::themes();
      right_entries_.clear();
      right_entries_.reserve(themes.size());
      for (const auto &theme : themes) {
        right_entries_.push_back(theme.name);
      }
    }

    if (right_entries_.empty()) {
      right_selected_ = -1;
      right_focused_entry_ = -1;
    } else {
      const int last = static_cast<int>(right_entries_.size()) - 1;
      right_selected_ = std::clamp(right_selected_, 0, last);
      right_focused_entry_ = std::clamp(right_focused_entry_, 0, last);
    }
  }

  void applyRightSelection() {
    prepareRightPanel();
    if (selected_ == 0) {
      if (right_selected_ < 0 ||
          right_selected_ >= static_cast<int>(playlist_tables_.size())) {
        return;
      }
      const uint id = playlist_tables_[right_selected_].id;
      if (id != config_.default_playlist) {
        config_.setDefaultPlaylist(id);
      }
    } else {
      const auto &themes = Config::themes();
      if (right_selected_ < 0 ||
          right_selected_ >= static_cast<int>(themes.size())) {
        return;
      }
      if (themes[right_selected_].name != config_.color_scheme_name) {
        config_.setColorScheme(right_selected_);
      }
    }
  }

  Element renderPlaylistEntry(const EntryState &state) const {
    if (state.index < 0 ||
        state.index >= static_cast<int>(playlist_tables_.size())) {
      return text("");
    }
    const auto &table = playlist_tables_[state.index];
    const bool current = table.id == config_.default_playlist;
    const size_t count = playlist_song_counts_[state.index];

    Element name_el =
        hbox({
            text(state.focused ? "▶ " : "  "),
            Tools::makeScrollText(playlistLabel(table), kPlaylistNameWidth,
                                  state.focused,
                                  kPlaylistScrollSlot + state.index),
            text(current ? "  ✓ 当前" : ""),
        }) |
        size(WIDTH, EQUAL, kPlaylistNameColumnWidth);
    if (state.active) {
      name_el = name_el | bold | color(config_.color_scheme);
    } else if (current) {
      name_el = name_el | color(config_.color_scheme);
    }
    Element meta_el = text("ID: " + to_string(table.id) + " · " +
                           to_string(count) + " 首") |
                      dim;
    return hbox({std::move(name_el), std::move(meta_el)});
  }

  Element renderThemeEntry(const EntryState &state) const {
    const auto &themes = Config::themes();
    if (state.index < 0 ||
        state.index >= static_cast<int>(themes.size())) {
      return text("");
    }
    const auto &theme = themes[state.index];
    const bool current = theme.name == config_.color_scheme_name;
    const string name = string(state.focused ? "▶ " : "  ") + theme.name +
                        (current ? "  ✓ 当前" : "");
    Element name_el = text(name) | bold | color(theme.accent) |
                      size(WIDTH, EQUAL, kThemeNameColumnWidth);

    Elements swatches;
    for (int s = 0; s < 12; ++s) {
      const float t = s / 11.0f;
      Color c;
      if (t <= 0.5f) {
        c = Color::Interpolate(t * 2.0f, theme.low, theme.mid);
      } else {
        c = Color::Interpolate((t - 0.5f) * 2.0f, theme.mid, theme.high);
      }
      swatches.push_back(text("█") | color(c));
    }
    return hbox({std::move(name_el), hbox(std::move(swatches))});
  }

  Element makeSidebar() {
    return vbox({
               text("配置项") | bold | color(config_.color_scheme) | hcenter,
               separator(),
               item_menu_->Render(),
           }) |
           yframe | yflex | border;
  }

  Element makeRightPanel() {
    prepareRightPanel();
    Elements rows;
    if (selected_ == 0) {
      rows.push_back(hbox({
          text("默认歌单") | bold | color(config_.color_scheme),
          filler(),
          text(focused_panel_ == 1 ? "Enter 应用 · Esc 返回"
                                   : "Enter 进入") | dim,
      }));
      rows.push_back(separator());
      rows.push_back(hbox({
          text("歌单") | bold | size(WIDTH, EQUAL, kPlaylistNameColumnWidth),
          text("ID / 歌曲数量") | bold,
      }));
      if (playlist_tables_.empty()) {
        rows.push_back(
            vbox({text("暂无歌单，请先在歌单页创建歌单") | dim | hcenter}) |
            yframe | yflex);
      } else {
        rows.push_back(right_menu_->Render() | yframe | yflex);
      }
    } else {
      rows.push_back(hbox({
          text("配色主题") | bold | color(config_.color_scheme),
          filler(),
          text(focused_panel_ == 1 ? "Enter 应用 · Esc 返回"
                                   : "Enter 进入") | dim,
      }));
      rows.push_back(separator());
      rows.push_back(hbox({
          text("主题") | bold | size(WIDTH, EQUAL, kThemeNameColumnWidth),
          text("频谱渐变预览") | bold,
      }));
      rows.push_back(right_menu_->Render() | yframe | yflex);
    }
    return vbox(std::move(rows)) | yflex | border;
  }

  bool handleEvent(Event event) {
    if (event == Event::Tab || event == Event::TabReverse) {
      return true;
    }
    if (focused_panel_ == 0 && event == Event::Return) {
      focused_panel_ = 1;
      return true;
    }
    if (focused_panel_ == 1 && event == Event::Escape) {
      focused_panel_ = 0;
      return true;
    }
    return false;
  }

public:
  ViewPageSettings(Config &config, PlayLists &playlists)
      : config_(config), playlists_(playlists) {
    MenuOption item_option = MenuOption::Vertical();
    item_option.entries_option.transform = [this](const EntryState &state) {
      Element e = text(state.label);
      if (state.active) {
        e = e | bold | color(config_.color_scheme);
      }
      if (state.focused) {
        e = e | inverted;
      }
      return e;
    };
    item_menu_ = Menu(&item_labels_, &selected_, item_option);

    MenuOption right_option = MenuOption::Vertical();
    right_option.focused_entry = Ref<int>(&right_focused_entry_);
    right_option.entries_option.transform = [this](const EntryState &state) {
      if (selected_ == 0) {
        return renderPlaylistEntry(state);
      }
      return renderThemeEntry(state);
    };
    right_option.on_enter = [this] { applyRightSelection(); };
    right_menu_ = Menu(&right_entries_, &right_selected_, right_option);

    resetRightSelection();

    sidebar_ = Renderer(item_menu_, [this] { return makeSidebar(); });
    right_panel_ = Renderer(right_menu_, [this] { return makeRightPanel(); });
    auto content_menu =
        Container::Horizontal({sidebar_, right_panel_}, &focused_panel_);
    root_ = Renderer(content_menu, [this] {
              return window(
                  text("xtp - 设置"),
                  hbox({
                      sidebar_->Render() | size(WIDTH, EQUAL, kSidebarWidth),
                      right_panel_->Render() | xflex,
                  }) | yflex);
            }) |
            CatchEvent([this](Event event) { return handleEvent(event); });
  }

  Component load() { return root_; }
};
