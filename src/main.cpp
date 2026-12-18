#include "audio/audio.hpp"
#include "playlists/playlists.hpp"
#include "frames/frames.h"
#include "views/play_page.hpp"
#include "tools/command_line.hpp"
#include "tools/config.hpp"
#include "tools/tools.hpp"
#include <bits/stdc++.h>
#include <platformdirs.h>

using namespace std;
using namespace ftxui;
namespace fs = filesystem;
using uint = unsigned int;

int main(int argc, char *argv[]) {
  // 处理命令行输入
  CommandLine Cli_args;
  if (!Cli_args.parse(argc, argv)) {
    return 0;
  }
  // 处理配置文件
  fs::path config_path = platformdirs::user_config_path("xtp");
  if (!fs::exists(config_path)) {
    fs::create_directories(config_path);
  }
  Config Config(config_path / "config.json");
  PlayLists PlayLists(config_path / "playlists.db");
  Audio Audio;

  // 确保默认歌单存在，避免 addSongToPlaylist 触发外键失败
  PlayLists.ensurePlaylist(Config.default_playlist, "默认歌单");

  // 处理add模式：导入歌曲并加入默认歌单
  auto add_song = [&](const fs::path &p) {
    if (!Tools::isMusic(p)) {
      return;
    }
    uint song_id = PlayLists.addSong(Tools::pathToSong(p));
    if (song_id != 0) {
      PlayLists.addSongToPlaylist(Config.default_playlist, song_id);
    }
  };

  if (!Cli_args.musicAdd().empty()) {
    fs::path path = Cli_args.musicAdd();
    if (fs::exists(path)) {
      if (fs::is_directory(path)) {
        for (const auto &entry : fs::directory_iterator(path)) {
          if (fs::is_regular_file(entry.path())) {
            add_song(entry.path());
          }
        }
      } else {
        add_song(path);
      }
    }
  }

  // 加载默认歌单
  Audio.load(PlayLists.getSongsInPlaylist(Config.default_playlist), true, 0);

  // 动画帧保存/回放（本分支功能）
  FrameRecorder frame_recorder(100); // 10fps 最多录 100 帧，约 10 秒
  FramePlayer frame_player;
  string frame_status;
  ViewPagePlay view_page(Audio, Config, frame_player, frame_status);
  auto v_root = view_page.load();
  v_root = v_root | CatchEvent([&](Event e) {
    if (e == Event::Character(' ')) {
      Audio.toggle();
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
  ftxui::App v_app = ftxui::App::Fullscreen();
  std::atomic<bool> quit = false;
  std::thread refresh_thread([&] {
    int frame_tick = 0;
    while (!quit) {
      std::this_thread::sleep_for(std::chrono::milliseconds(33));
      // 约每 100ms 采样/推进一次，约 10fps
      if (++frame_tick >= 3) {
        frame_tick = 0;
        if (frame_recorder.active()) {
          frame_recorder.push(Audio.getVisualizerBars());
        }
        if (frame_player.active()) {
          frame_player.tick();
        }
      }
      v_app.Post(ftxui::Event::Custom);
    }
  });
  v_app.Loop(v_root);
  quit = true;
  refresh_thread.join();
  return 0;
}
