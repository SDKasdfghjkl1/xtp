#pragma once
#include <bits/stdc++.h>
#include <ftxui/ftxui.hpp>
#include <nlohmann/json.hpp>
using namespace std;
using json =  nlohmann::json;
using Color =  ftxui::Color;
namespace fs = filesystem;
class Config {
private:
  json default_conf = json::parse(R"({"default_playlist": 1,"color_scheme": "Green"})");
  fs::path config_path;
  json config_json;
  static const vector<pair<string, Color>> &palette() {
    static const vector<pair<string, Color>> schemes = {
        {"Green", Color::Green},
        {"Cyan", Color::CyanLight},
        {"Pink", Color::MagentaLight},
        {"Orange", Color::Orange1},
    };
    return schemes;
  }
  string getColor_scheme_name() const {
    string name = config_json.value("color_scheme", "Green");
    for (const auto &item : palette()) {
      if (item.first == name) return name;
    }
    return "Green";
  }
  Color getColor_scheme() {
    string name = getColor_scheme_name();
    for (const auto &item : palette()) {
      if (item.first == name) return item.second;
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

  // 切换配色主题：Green / Cyan / Pink / Orange，并写回 config.json
  void cycleColorScheme(int dir = 1) {
    int n = static_cast<int>(palette().size());
    int idx = 0;
    for (int i = 0; i < n; ++i) {
      if (palette()[i].first == color_scheme_name) {
        idx = i;
        break;
      }
    }
    idx = (idx + dir) % n;
    if (idx < 0) idx += n;
    color_scheme_name = palette()[idx].first;
    color_scheme = palette()[idx].second;
    config_json["color_scheme"] = color_scheme_name;
    update();
  }

  void update() {
    ofstream out(config_path, ios::binary);
    out << config_json.dump(4);
    out.close();
  }
};
