#include "audio/audio_player.h"
#include "frames/frames.h"
#include "lyrc/lyrc.hpp"
#include <bits/stdc++.h>
#include <cstdint>
#include <ftxui/ftxui.hpp>
#include <lyra/lyra.hpp>
#include <taglib/fileref.h>

#ifdef _WIN32
#include <windows.h>
#endif

using namespace std;
using namespace ftxui;
namespace fs = filesystem;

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
  int n = WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, nullptr, 0, nullptr,
                              nullptr);
  string s(n > 0 ? n - 1 : 0, '\0');
  if (n > 0)
    WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, s.data(), n, nullptr,
                        nullptr);
  return s;
}
#else
static fs::path fromNative(const string &s) { return fs::path(s); }
static string toNative(const fs::path &p) { return p.string(); }
#endif
// AIGC end

struct MusicFile {
  string path;
  string name;
  string title = "Unknown";
  string artist = "Unknown";
  string album = "Unknown";
  vector<Lyrc> lyrics;
  uint32_t length = 0;
};

bool f_check_is_music(const fs::path &p) {
  TagLib::FileRef file(toNative(p).c_str());
  if (file.isNull()) {
    return false;
  } else {
    return true;
  }
}

vector<MusicFile> music_list;

void addToMusicList(const fs::path &p) {
  TagLib::FileRef file(toNative(p).c_str());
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

// 播放组件初始化
AudioPlayer audio_player;
bool song_play_toggle = true;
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

size_t ringNum(size_t n, size_t now, int x) {
  // 数字列表内循环工具
  if (n == 0) {
    return 0;
  }
  return (x + now) % n;
}

int main(int argc, char *argv[]) {

  // 解析参数
  string cli_opt_music_dir;
  vector<string> cli_default_arg;
  bool cli_show_help = false;
  auto cli =
      lyra::cli() |
      lyra::arg(cli_default_arg,
                "file or dir")("你需要播放的音频的目录或音频文件") |
      lyra::opt(cli_opt_music_dir, "dir")["-d"]["--dir"]("你音乐的目录") |
      lyra::help(cli_show_help)("显示帮助文档");
  auto cli_result = cli.parse({argc, argv});
  if (!cli_result) {
    cerr << "Error:\t" << cli_result.message() << endl;
    return 0;
  }
  if (cli_show_help) {
    cout << cli << endl;
    return 0;
  }
  if (cli_default_arg.size() < 1) {
    cerr << "缺少参数" << endl;
    return 0;
  }

  // 解析文件路径
  fs::path f_music_path = cli_default_arg[0];
  if (!fs::exists(f_music_path)) {
    cerr << "路径错误" << endl;
    return 0;
  }

  if (fs::is_regular_file(f_music_path)) {
    addToMusicList(f_music_path);
  } else if (fs::is_directory(f_music_path)) {
    for (const auto &entry : fs::directory_iterator(f_music_path)) {
      if (fs::is_regular_file(entry)) {
        addToMusicList(entry.path().string());
      }
    }
  }

  // 播放
  size_t play_id = 0;
  if (!music_list.empty()) {
    if (!audio_player.load(music_list[0].path)) {
      cerr << "音频加载失败" << endl;
    }
    if (!audio_player.start()) {
      cerr << "播放失败" << endl;
    }
  }

  // 动画帧保存/回放（本分支功能）
  FrameRecorder frame_recorder(100);  // 10fps 最多录 100 帧，约 10 秒
  FramePlayer frame_player;
  string frame_status;

  // TUI
  // 侧边栏
  vector<Component> song_select_buttons;
  for (size_t i = 0; i < music_list.size(); i++) {
    ButtonOption button_option = ButtonOption::Ascii();
    button_option.transform = [&, i](const EntryState &state) {
      Element e = text(state.label);
      if (i == play_id) {
        e = e | color(Color::Green);
      }
      if (state.focused) {
        e = e | inverted;
      }
      return e;
    };
    song_select_buttons.push_back(Button(
        music_list[i].title /* + "--" + music_list[i].artist*/,
        [&, i] {
          audio_player.stop();
          audio_player.load(music_list[i].path);
          audio_player.start();
          play_id = i;
        },
        button_option));
  }
  auto v_song_menu = Container::Vertical(std::move(song_select_buttons));
  auto v_sidebar = Renderer(v_song_menu, [&] {
    return v_song_menu->Render() | yframe | size(WIDTH, ftxui::EQUAL, 30) |
           flex | border;
  });

  // 控制板
  auto control_menu = Container::Horizontal(
      {Button(
           "上一首",
           [&]() {
             audio_player.stop();
             play_id = ringNum(music_list.size(), play_id, -1);
             audio_player.load(music_list[play_id].path);
             audio_player.start();
           },
           ButtonOption::Ascii()),
       Button(
           "暂停/播放", [&]() { audioToggle(); }, ButtonOption::Ascii()),
       Button(
           "下一首",
           [&]() {
             audio_player.stop();
             play_id = ringNum(music_list.size(), play_id, 1);
             audio_player.load(music_list[play_id].path);
             audio_player.start();
           },
           ButtonOption::Ascii())});
  auto v_control_menu = Renderer(control_menu, [&]() {
    return control_menu->Render() | size(HEIGHT, EQUAL, 1);
  });

  // 可视化
  auto v_music_visible = Renderer([&] {
    Elements v_gauges;
    // 回放时显示保存过的帧，否则显示当前音频的实时频谱
    auto data_col = frame_player.active() ? frame_player.bars()
                                          : audio_player.getVisualizerBars();
    for (float i : data_col) {
      v_gauges.push_back(
          gaugeUp(i) |
          color(Color::Interpolate(i, Color::Grey100, Color::Green)) | flex);
    }
    return hbox(std::move(v_gauges));
  });

  // 歌词
  auto v_lyrics = Renderer([&] {
    const auto &now_play = music_list[play_id].lyrics;
    Elements v_lyrics_ros;
    const uint32_t pos = audio_player.getPositionMs();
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
        v_lyrics_ros.push_back(text(now_play[i].lyrc) | hcenter |
                               color(Color::Green) | focus);
      } else {
        v_lyrics_ros.push_back(text(now_play[i].lyrc) | hcenter);
      }
    }
    return vbox(std::move(v_lyrics_ros)) | frame;
  });

  // 进度条
  auto v_progress_bar = Renderer([&] {
    const auto &play_now = music_list[play_id];
    int data_progress = 0;
    if (play_now.length > 0) {
      data_progress = audio_player.getPositionMs() * 100 / play_now.length;
    }
    return hbox({text(frame_status + " ") | color(Color::Yellow),
                 text(to_string(data_progress) + "%") | size(WIDTH, EQUAL, 3),
                 gaugeRight(data_progress / 100.0f)});
  });

  // 操作说明弹窗
  bool show_helper_layer = false;
  auto v_overlay_helper = [&]() {
    return vbox({text("操作说明：") | bold,
                 hbox({text("暂停播放"),
                       text("<space>") | color(Color::Green)}),
                 hbox({text("录制/停止并保存动画帧"),
                       text("<F>") | color(Color::Green)}),
                 hbox({text("回放/停止动画帧"),
                       text("<R>") | color(Color::Green)})}) |
           border | clear_under | center;
  };

  // 布局合并
  auto root_menu = Container::Vertical({v_sidebar, v_control_menu});
  auto v_root = Renderer(root_menu, [&] {
    auto page = window(
        text("xtp"),
        vbox({hbox({vbox({v_sidebar->Render(), v_control_menu->Render()}),
                    v_music_visible->Render(), v_lyrics->Render()}) |
                  yflex,
              v_progress_bar->Render() | size(HEIGHT, EQUAL, 1)}));
    if (show_helper_layer) {
      return dbox({page, v_overlay_helper()});
    } else {
      return page;
    }
  });
  v_root = v_root | CatchEvent([&](Event e) {
             if (e == Event::Character(' ')) {
               audioToggle();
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
                   frame_status = "[已保存 " + to_string(frames) +
                                  " 帧到 frames.txt]";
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
                 frame_status =
                     "[回放中，" + to_string(frame_player.count()) + " 帧]";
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
          frame_recorder.push(audio_player.getVisualizerBars());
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
