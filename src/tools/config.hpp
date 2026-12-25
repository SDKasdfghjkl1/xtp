#pragma once
#include <bits/stdc++.h>
#include <ftxui/ftxui.hpp>
#include <nlohmann/json.hpp>
using namespace std;
using json =  nlohmann::json;
using Color =  ftxui::Color;
namespace fs = filesystem;
class Config {
public:
  // 一套主题：主色 accent + 频谱横向渐变三色 low/mid/high
  struct Theme {
    string name;
    Color accent;
    Color low;
    Color mid;
    Color high;
  };
  static const vector<Theme> &themes() {
    static const vector<Theme> list = {
        {"Green", Color::Green, Color::CyanLight, Color::GreenLight,
         Color::YellowLight},
        {"Cyan", Color::CyanLight, Color::BlueLight, Color::CyanLight,
         Color::White},
        {"Pink", Color::MagentaLight, Color::LightPink3, Color::LightPink1,
         Color::LightGoldenrod1},
        {"Orange", Color::Orange1, Color::LightSalmon3, Color::LightSalmon1,
         Color::LightGoldenrod1},
    };
    return list;
  }

private:
  json default_conf = json::parse(R"({"default_playlist": 1,"color_scheme": "Green"})");
  fs::path config_path;
  json config_json;
  string getColor_scheme_name() const {
    string name = config_json.value("color_scheme", "Green");
    for (const auto &item : themes()) {
      if (item.name == name) return name;
    }
    return "Green";
  }
  Color getColor_scheme() {
    string name = getColor_scheme_name();
    for (const auto &item : themes()) {
      if (item.name == name) return item.accent;
    }
    return Color::Green;
  };

public:
  uint default_playlist;
  Color color_scheme;
  string color_scheme_name;
  Config(fs::path config_path) {
    this->config_path = config_path;
    if (!fs::exists(config_path)) {
      ofstream in(config_path);
      in << default_conf.dump(4);
      in.close();
    }
    ifstream out(config_path);
    config_json = json::parse(out);
    // 初始化
    default_playlist = config_json.value("default_playlist", 1);
    color_scheme_name = getColor_scheme_name();
    color_scheme = getColor_scheme();
  }

  int themeIndex() const {
    int n = static_cast<int>(themes().size());
    for (int i = 0; i < n; ++i) {
      if (themes()[i].name == color_scheme_name) return i;
    }
    return 0;
  }

  // 选定第 idx 套主题：Green / Cyan / Pink / Orange，并写回 config.json
  void setColorScheme(int idx) {
    int n = static_cast<int>(themes().size());
    idx %= n;
    if (idx < 0) idx += n;
    color_scheme_name = themes()[idx].name;
    color_scheme = themes()[idx].accent;
    config_json["color_scheme"] = color_scheme_name;
    update();
  }

  // 切换配色主题：Green / Cyan / Pink / Orange，并写回 config.json
  void cycleColorScheme(int dir = 1) {
    int n = static_cast<int>(themes().size());
    setColorScheme((themeIndex() + dir + n) % n);
  }

  // 修改默认歌单并写回 config.json
  void setDefaultPlaylist(uint id) {
    if (id == 0) return;
    default_playlist = id;
    config_json["default_playlist"] = id;
    update();
  }

  // 频谱横向渐变：t=0 左端 low，t=0.5 中间 mid，t=1 右端 high
  Color spectrumColor(float t) const {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    const Theme &th = themes()[themeIndex()];
    if (t <= 0.5f) {
      return Color::Interpolate(t * 2.0f, th.low, th.mid);
    }
    return Color::Interpolate((t - 0.5f) * 2.0f, th.mid, th.high);
  }

  void update() {
    ofstream out(config_path, ios::binary);
    out << config_json.dump(4);
    out.close();
  }
};
