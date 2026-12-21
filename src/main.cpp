#include "audio/audio.hpp"
#include "playlists/playlists.hpp"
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

  ViewPagePlaying view_page(Audio, Config);
  auto v_root = view_page.load();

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
        view_page.refreshFrames();
      }
      v_app.Post(ftxui::Event::Custom);
    }
  });
  v_app.Loop(v_root);
  quit = true;
  refresh_thread.join();
  return 0;
}
