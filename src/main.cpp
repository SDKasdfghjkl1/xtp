#include "audio/audio_player/audio_player.h"
#include "frames/frames.h"
#include "playlists/playlists.hpp"
#include "tools/lyrc/lyrc.hpp"
#include <bits/stdc++.h>
#include <ftxui/ftxui.hpp>
#include <lyra/lyra.hpp>
#include <nlohmann/json.hpp>
#include <platformdirs.h>
#include <taglib/fileref.h>
#ifdef _WIN32
#include <windows.h>
#endif

using namespace sqlite;
using namespace std;
using namespace ftxui;
using namespace nlohmann;
namespace fs = filesystem;
using uint = unsigned int;

// AIGC start
#ifdef _WIN32
// MinGW 的 argv 是系统 ANSI 编码（中文 Windows 为 GBK / CP_ACP），而
// std::filesystem::path 从 char* 构造时按 UTF-8 解析，GBK 字节里含非法
// UTF-8 序列会抛出 "Illegal byte sequence"。先转 UTF-16 再构造 path。
static fs::path fromNative(const string &s) {
  int n = MultiByteToWideChar(CP_ACP, 0, s.c_str(), -1, nullptr, 0);
  wstring w(n > 0 ? n - 1 : 0, L'\0');
  if (n > 0)
    MultiByteToWideChar(CP_ACP, 0, s.c_str(), -1, w.data(), n);
  return fs::path(w);
}

// path::string() 在 Windows 返回 UTF-8，但 fopen / TagLib(char*) 都按
// ANSI(CP_ACP) 解释路径，所以要转回 ANSI 字节再传给它们。
static string toNative(const fs::path &p) {
  const wstring w = p.wstring();
  int n = WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
  string s(n > 0 ? n - 1 : 0, '\0');
  if (n > 0)
    WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, s.data(), n, nullptr, nullptr);
  return s;
}
#else
static fs::path fromNative(const string &s) { return fs::path(s); }
static string toNative(const fs::path &p) { return p.string(); }
#endif
// AIGC end

bool f_check_is_music(const fs::path &p) {
  TagLib::FileRef file(p.c_str());
  if (file.isNull()) {
    return false;
  } else {
    return true;
  }
}

// 播放组件初始化

class Audio {
private:
  struct MusicFile {
    string path;
    string name;
    string title = "Unknown";
    string artist = "Unknown";
    string album = "Unknown";
    vector<Lyrc> lyrics;
    uint length = 0;
  };
  AudioPlayer audio_player;
  bool song_play_toggle = false;
  size_t ringNum(size_t n, size_t now, int x) {
    // 数字列表内循环工具
    if (n == 0) {
      return 0;
    }
    return (n + now + (size_t)x) % n;
  }
  void addToMusicList(const fs::path &p) {
    TagLib::FileRef file(p.c_str());
    if (file.isNull()) {
      return;
    }
    MusicFile t;
    t.path = p.string();
    t.name = p.filename().string();
    // 拿时长
    if (file.audioProperties()->lengthInMilliseconds()) {
      t.length = file.audioProperties()->lengthInMilliseconds();
    } else {
      return;
    }
    auto tag = file.tag();
    if (tag->title().isEmpty()) {
      t.title = t.name;
    } else {
      t.title = tag->title().to8Bit(true);
    }
    t.artist = tag->artist().to8Bit(true);
    t.album = tag->album().to8Bit(true);
    // 拿歌词
    t.lyrics = getLyrics(file);
    music_list.push_back(t);
  }

public:
  bool status = false; //是否正常
  size_t play_id = 0;
  vector<MusicFile> music_list;
  void clear() {
    audio_player.stop();
    song_play_toggle = false;
    music_list.clear();
    play_id = 0;
    status = false;
  }
  void load(vector<fs::path> song_list, bool autoplay = true, size_t start_id = 0) {
    clear();
    for (auto i : song_list) {
      addToMusicList(i);
    }
    if (!music_list.empty()) {
      status = true;
      if (audio_player.load(music_list[play_id].path)) {
        audio_player.start();
        song_play_toggle = true;
      }
    }
  }
  vector<float> getVisualizerBars() { return audio_player.getVisualizerBars(); }
  float getPositionMs() { return audio_player.getPositionMs(); }
  bool audioToggle() {
    if (song_play_toggle) {
      audio_player.stop();
      song_play_toggle = false;
      return false;
    } else {
      audio_player.start();
      song_play_toggle = true;
      return true;
    }
  }
  void songPlayByID(size_t id) {
    audio_player.stop();
    play_id = id;
    audio_player.load(music_list[play_id].path);
    audio_player.start();
  }
  void songPre() { songPlayByID(ringNum(music_list.size(), play_id, -1)); }
  void songNext() { songPlayByID(ringNum(music_list.size(), play_id, 1)); }
};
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

int main(int argc, char *argv[]) {
  // 解析参数
  string cli_opt_music_dir;
  vector<string> cli_default_arg;
  bool cli_show_help = false;
  auto cli = lyra::cli()
      | lyra::opt(cli_opt_music_dir, "dir")["-d"]["--dir"]("你需要播放音乐的目录")
      | lyra::arg(cli_default_arg, "file or dir")("你需要播放的音频的目录或音频文件（无歌单模式）")
      | lyra::help(cli_show_help)("显示帮助文档");
  auto cli_result = cli.parse({argc, argv});
  if (!cli_result) {
    cerr << "Error:\t" << cli_result.message() << endl;
    return 0;
  }
  if (cli_show_help) {
    cout << cli << endl;
    return 0;
  }
  fs::path arg_path;
  fs::path opt_music_path = toNative(cli_opt_music_dir);
  //判断配置目录是否存在，不存在就创
  if (!fs::exists(platformdirs::user_config_path("xtp"))) {
    fs::create_directories(platformdirs::user_config_path("xtp"));
  }
  //实例化
  Config Config(platformdirs::user_config_path("xtp") / "config.json");
  PlayLists PlayLists(platformdirs::user_config_path("xtp") / "playlists.db");
  Audio Audio;

  // 无播放列表模式
  if (!cli_default_arg.empty()) {
    arg_path = cli_default_arg[0];
    if (fs::exists(arg_path)) {
      vector<fs::path> list;
      if (fs::is_directory(arg_path)) {
        for (auto entry : fs::directory_iterator(arg_path)) {
          if (f_check_is_music(entry)) {
            list.push_back(entry.path());
          }
        }
      } else {
        if (f_check_is_music(arg_path)) {
          list.push_back(arg_path);
        }
      }
      Audio.load(list);
    }
  }

  // 动画帧保存/回放（本分支功能）
  FrameRecorder frame_recorder(100); // 10fps 最多录 100 帧，约 10 秒
  FramePlayer frame_player;
  string frame_status;
  // TUI
  // 侧边栏
  vector<Component> song_select_buttons;
  for (size_t i = 0; i < Audio.music_list.size(); i++) {
    ButtonOption button_option = ButtonOption::Ascii();
    button_option.transform = [&, i](const EntryState &state) {
      Element e = text(state.label);
      if (i == Audio.play_id) {
        e = e | color(Color::Green);
      }
      if (state.focused) {
        e = e | inverted;
      }
      return e;
    };
    song_select_buttons.push_back(
        Button(Audio.music_list[i].title /* + "--" + music_list[i].artist*/,
               [&, i] { Audio.songPlayByID(i); }, button_option));
  }
  Component v_song_menu;
  if (!song_select_buttons.empty()) {
    v_song_menu = Container::Vertical(std::move(song_select_buttons));
  } else {
    v_song_menu = Container::Vertical({Button("无播放列表", []() {}, ButtonOption::Ascii())});
  }
  auto v_sidebar = Renderer(v_song_menu, [&] {
    return v_song_menu->Render() | yframe | size(WIDTH, ftxui::EQUAL, 30) | flex | border;
  });

  // 控制板
  auto control_menu = Container::Horizontal(
      {Button("上一首", [&]() { Audio.songPre(); }, ButtonOption::Ascii()),
       Button("暂停/播放", [&]() { Audio.audioToggle(); }, ButtonOption::Ascii()),
       Button("下一首", [&]() { Audio.songNext(); }, ButtonOption::Ascii())});
  auto v_control_menu =
      Renderer(control_menu, [&]() { return control_menu->Render() | size(HEIGHT, EQUAL, 1); });

  // 可视化
  auto v_music_visible = Renderer([&] {
    Elements v_gauges;
    auto data_col = frame_player.active() ? frame_player.bars() : Audio.getVisualizerBars();
    for (float i : data_col) {
      v_gauges.push_back(gaugeUp(i) | color(Color::Interpolate(i, Color::Grey100, Color::Green))
                         | flex);
    }
    return hbox(std::move(v_gauges));
  });

  // 歌词
  auto v_lyrics = Renderer([&] {
    if (Audio.status) {
      const auto &now_play = Audio.music_list[Audio.play_id].lyrics;
      Elements v_lyrics_ros;
      const uint32_t pos = Audio.getPositionMs();
      size_t current = 0;
      for (size_t i = 0; i < now_play.size(); ++i) {
        if (now_play[i].start_time <= pos) {
          current = i;
        } else {
          break;
        }
      }
      for (size_t i = 0; i < now_play.size(); i++) {
        if (i == current) {
          v_lyrics_ros.push_back(text(now_play[i].lyrc) | hcenter | color(Color::Green) | focus);
        } else {
          v_lyrics_ros.push_back(text(now_play[i].lyrc) | hcenter);
        }
      }
      return vbox(std::move(v_lyrics_ros)) | frame;
    } else {
      return vbox({text("NO FILE")});
    }
  });

  // 进度条
  auto v_progress_bar = Renderer([&] {
    if (Audio.status) {
      const auto &play_now = Audio.music_list[Audio.play_id];
      int data_progress = 0;
      if (play_now.length > 0) {
        data_progress = Audio.getPositionMs() * 100 / play_now.length;
      }
      return hbox({text(frame_status + " ") | color(Color::Yellow),
                   text(to_string(data_progress) + "%") | size(WIDTH, EQUAL, 3),
                   gaugeRight(data_progress / 100.0f)});
    } else {
      return hbox({text("0%") | size(WIDTH, EQUAL, 3), gaugeRight(0)});
    }
  });

  // 操作说明弹窗
  bool show_helper_layer = false;
  auto v_overlay_helper = [&]() {
    return vbox({text("操作说明：") | bold,
                 hbox({text("暂停播放"), text("<space>") | color(Color::Green)}),
                 hbox({text("录制/停止并保存动画帧"), text("<F>") | color(Color::Green)}),
                 hbox({text("回放/停止动画帧"), text("<R>") | color(Color::Green)})})
        | border | clear_under | center;
  };

  // 布局合并
  auto root_menu = Container::Vertical({v_sidebar, v_control_menu});
  auto v_root = Renderer(root_menu, [&] {
    auto page = window(text("xtp"),
                       vbox({hbox({vbox({v_sidebar->Render(), v_control_menu->Render()}),
                                   v_music_visible->Render(), v_lyrics->Render()})
                                 | yflex,
                             v_progress_bar->Render() | size(HEIGHT, EQUAL, 1)}));
    if (show_helper_layer) {
      return dbox({page, v_overlay_helper()});
    } else {
      return page;
    }
  });
  v_root = v_root | CatchEvent([&](Event e) {
    if (e == Event::Character(' ')) {
      Audio.audioToggle();
      return true;
    }
    if (e == Event::Character('?')) {
      show_helper_layer = !show_helper_layer;
      return true;
    }
    // F：第一次按开始录制，再按一次停止并保存到 frames.txt
    if (e == Event::Character('f') || e == Event::Character('F')) {
      if (!frame_recorder.active()) {
        frame_recorder.start();
        frame_status = "[录制中]";
      } else {
        frame_recorder.stop();
        const size_t frames = frame_recorder.count();
        if (frames == 0) {
          frame_status = "[没有录到帧]";
        } else if (frame_recorder.save("frames.txt")) {
          frame_status = "[已保存 " + to_string(frames) + " 帧到 frames.txt]";
        } else {
          frame_status = "[保存 frames.txt 失败]";
        }
      }
      return true;
    }
    // R：第一次按加载 frames.txt 并循环回放，再按一次停止
    if (e == Event::Character('r') || e == Event::Character('R')) {
      if (frame_player.active()) {
        frame_player.stop();
        frame_status = "[回放已停止]";
      } else if (frame_player.load("frames.txt")) {
        frame_player.start();
        frame_status = "[回放中，" + to_string(frame_player.count()) + " 帧]";
      } else {
        frame_status = "[回放失败：没有可用的 frames.txt]";
      }
      return true;
    }
    return false;
  });

  // 开启页面循环
  App v_app = App::Fullscreen();
  std::atomic<bool> quit = false;
  std::thread refresh_thread([&] {
    int frame_tick = 0;
    while (!quit) {
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
      // 每 100ms 采样/推进一次，约 10fps
      if (++frame_tick >= 10) {
        frame_tick = 0;
        if (frame_recorder.active()) {
          frame_recorder.push(Audio.getVisualizerBars());
        }
        if (frame_player.active()) {
          frame_player.tick();
        }
      }
      v_app.Post(Event::Custom);
    }
  });
  v_app.Loop(v_root);
  quit = true;
  refresh_thread.join();
  return 0;
}
