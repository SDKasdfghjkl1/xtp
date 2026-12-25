#pragma once
#include "../playlists/playlists.hpp"
#include "../tools/config.hpp"
#include "../tools/tools.hpp"
#include <ftxui/ftxui.hpp>
#include <vector>

using namespace std;
using namespace ftxui;

// 设置页：查看并修改 config.json 中的默认歌单与配色主题
class ViewPageSettings {
private:
  static constexpr int kSidebarWidth = 32;
  static constexpr int kItemCount = 2;
  static constexpr int kPlaylistNameWidth = 36;
  static constexpr size_t kPlaylistScrollSlot = 400000;

  Config &config_;
  PlayLists &playlists_;
  vector<string> item_labels_ = {"默认歌单", "配色主题"};
  int selected_ = 0; // 0：默认歌单，1：配色主题
  bool saved_ = false;
  Component item_menu_;
  Component root_;

  static string playlistLabel(const PlayLists::PlaylistTable &playlist) {
    return playlist.name.empty() ? "未命名歌单" : playlist.name;
  }

  void cycleDefaultPlaylist(int dir) {
    const vector<PlayLists::PlaylistTable> tables = playlists_.getPlaylistTable();
    if (tables.empty()) {
      return;
    }
    const int n = static_cast<int>(tables.size());
    int current = -1;
    for (int i = 0; i < n; ++i) {
      if (tables[i].id == config_.default_playlist) {
        current = i;
        break;
      }
    }
    int next = 0;
    if (current < 0) {
      next = dir > 0 ? 0 : n - 1;
    } else {
      next = (current + dir + n) % n;
    }
    const uint id = tables[next].id;
    if (id != config_.default_playlist) {
      config_.setDefaultPlaylist(id);
      saved_ = true;
    }
  }

  void cycleTheme(int dir) {
    config_.setColorScheme(config_.themeIndex() + dir);
    saved_ = true;
  }

  Element makeSidebar() {
    Elements rows;
    rows.push_back(text("配置项") | bold | color(config_.color_scheme) | hcenter);
    rows.push_back(separator());
    for (int i = 0; i < kItemCount; ++i) {
      const bool active = (selected_ == i);
      Element item = text((active ? "▶ " : "  ") + item_labels_[i]);
      if (active) {
        item = item | bold | color(config_.color_scheme);
      }
      rows.push_back(std::move(item));
    }
    return vbox(std::move(rows)) | yframe | yflex | border;
  }

  Element makeDefaultPlaylistPanel() {
    Elements rows;
    rows.push_back(text("默认歌单") | bold | color(config_.color_scheme));
    rows.push_back(separator());

    const vector<PlayLists::PlaylistTable> tables = playlists_.getPlaylistTable();
    const PlayLists::PlaylistTable *current = nullptr;
    for (const auto &table : tables) {
      if (table.id == config_.default_playlist) {
        current = &table;
        break;
      }
    }
    const string value = current ? playlistLabel(*current) : "未选择";
    rows.push_back(text("当前值") | dim);
    rows.push_back(hbox({
        text("◀ ") | bold | color(config_.color_scheme),
        Tools::makeScrollText(value, kPlaylistNameWidth, false, kPlaylistScrollSlot) |
            bold | color(config_.color_scheme),
        text(" ▶") | bold | color(config_.color_scheme),
    }) | hcenter);
    rows.push_back(text("歌单 ID：" + to_string(config_.default_playlist) + "    共 " +
                        to_string(tables.size()) + " 个歌单") |
                   dim | hcenter);
    if (tables.empty()) {
      rows.push_back(text("暂无歌单，请先在歌单页创建歌单") | dim | hcenter);
    }
    rows.push_back(separator());
    rows.push_back(text("说明：启动时默认加载该歌单；") | dim);
    rows.push_back(text("-a 添加的歌曲也会加入该歌单。") | dim);
    rows.push_back(text("←/→ 切换，修改会立即写入 config.json") | dim);
    return vbox(std::move(rows)) | yframe | yflex | border;
  }

  Element makeThemePanel() {
    const auto &list = Config::themes();
    Elements rows;
    rows.push_back(text("配色主题") | bold | color(config_.color_scheme));
    rows.push_back(separator());
    rows.push_back(hbox({text("主题") | bold | size(WIDTH, EQUAL, 20),
                         text("频谱渐变预览") | bold}));
    for (int i = 0; i < static_cast<int>(list.size()); ++i) {
      const auto &theme = list[i];
      const bool current = theme.name == config_.color_scheme_name;
      const string name = string(current ? "▶ " : "  ") + theme.name +
                          (current ? "  ✓ 当前" : "");
      Element name_el =
          text(name) | bold | color(theme.accent) | size(WIDTH, EQUAL, 20);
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
      rows.push_back(hbox({name_el, hbox(std::move(swatches))}));
    }
    rows.push_back(separator());
    rows.push_back(text("说明：同时应用到界面与频谱渐变；") | dim);
    rows.push_back(text("按 t 可随时快速切换。") | dim);
    rows.push_back(text("当前主题：" + config_.color_scheme_name) | dim);
    rows.push_back(text("←/→ 切换，修改会立即写入 config.json") | dim);
    return vbox(std::move(rows)) | yframe | yflex | border;
  }

  Element makeTopBar() {
    Element status = saved_
                         ? (text(" ✓ 已保存到 config.json ") | bold |
                            color(config_.color_scheme))
                         : (text(" 修改自动写入 config.json ") | dim);
    return hbox({
        text(" 设置：") | bold,
        text("↑/↓ 选择   ←/→ 修改") | dim,
        filler(),
        std::move(status),
    }) | size(HEIGHT, EQUAL, 1);
  }

  bool handleEvent(Event event) {
    if (event == Event::ArrowUp) {
      selected_ = (selected_ - 1 + kItemCount) % kItemCount;
      return true;
    }
    if (event == Event::ArrowDown) {
      selected_ = (selected_ + 1) % kItemCount;
      return true;
    }
    if (event == Event::ArrowLeft) {
      if (selected_ == 0) {
        cycleDefaultPlaylist(-1);
      } else {
        cycleTheme(-1);
      }
      return true;
    }
    if (event == Event::ArrowRight) {
      if (selected_ == 0) {
        cycleDefaultPlaylist(1);
      } else {
        cycleTheme(1);
      }
      return true;
    }
    return false;
  }

public:
  ViewPageSettings(Config &config, PlayLists &playlists)
      : config_(config), playlists_(playlists) {
    // 借助真实菜单组件提供可聚焦性（容器只会把键盘事件转发给可聚焦页面）
    item_menu_ = Menu(&item_labels_, &selected_, MenuOption::Vertical());
    root_ = Renderer(item_menu_, [this] {
              const Element content =
                  selected_ == 0 ? makeDefaultPlaylistPanel() : makeThemePanel();
              return window(
                  text("xtp - 设置"),
                  vbox({
                      makeTopBar(),
                      separator(),
                      hbox({
                          makeSidebar() | size(WIDTH, EQUAL, kSidebarWidth),
                          content | xflex,
                      }) | yflex,
                  }));
            }) |
            CatchEvent([this](Event event) { return handleEvent(event); });
  }

  Component load() { return root_; }
};
