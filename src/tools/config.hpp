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
  Color getColor_scheme() {
    map<string, Color> schemes = {{"Green", Color::Green}};
    return schemes[config_json["color_scheme"]];
  };

public:
  uint default_playlist;
  Color color_scheme;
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
    color_scheme = getColor_scheme();
  }

  void update() {
    ofstream out(config_path, ios::binary);
    out << config_json.dump(4);
    out.close();
  }
};
