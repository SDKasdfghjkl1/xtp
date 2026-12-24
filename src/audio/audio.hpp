#pragma once
#include "../playlists/playlists.hpp"
#include "audio_player/audio_player.h"
#include <bits/stdc++.h>
#include <nlohmann/json.hpp>
#include <taglib/fileref.h>

using namespace std;
using uint = unsigned int;

class Audio {
private:
  AudioPlayer core_;

  bool load_() {
    if (playid < music_list.size()) {
      return core_.load(music_list[playid].file_path);
    }
    return false;
  }

public:
  enum class PlayMode {
    Sequential, // 顺序播放：播完整张列表后停止
    LoopAll,    // 列表循环
    LoopOne,    // 单曲循环
    Shuffle,    // 随机播放
  };

  uint playid = 0;
  bool is_playing = false;
  float speed = 1.0f;
  PlayMode play_mode = PlayMode::Sequential;
  vector<PlayLists::Song> music_list;
  std::mt19937 rng{std::random_device{}()};

  const char *playModeName() const {
    switch (play_mode) {
    case PlayMode::Sequential:
      return "顺序播放";
    case PlayMode::LoopAll:
      return "列表循环";
    case PlayMode::LoopOne:
      return "单曲循环";
    case PlayMode::Shuffle:
      return "随机播放";
    }
    return "";
  }

  void cyclePlayMode() {
    switch (play_mode) {
    case PlayMode::Sequential:
      play_mode = PlayMode::LoopAll;
      break;
    case PlayMode::LoopAll:
      play_mode = PlayMode::LoopOne;
      break;
    case PlayMode::LoopOne:
      play_mode = PlayMode::Shuffle;
      break;
    case PlayMode::Shuffle:
      play_mode = PlayMode::Sequential;
      break;
    }
  }

  // 当前歌曲是否已经播完（由界面线程调用）
  bool hasFinishedTrack() const {
    return is_playing && core_.isFinished();
  }

  // 歌曲播完后按当前播放模式切换下一首/重播；返回是否处理了结束事件
  bool handleTrackFinished() {
    if (!hasFinishedTrack()) {
      return false;
    }
    if (music_list.empty()) {
      core_.stop();
      is_playing = false;
      return true;
    }
    switch (play_mode) {
    case PlayMode::Sequential:
      if (playid + 1 < music_list.size()) {
        return switchById(playid + 1);
      }
      // 顺序播放到列表末尾：停止
      core_.stop();
      is_playing = false;
      return true;
    case PlayMode::LoopAll:
      return switchById(static_cast<uint>((playid + 1) % music_list.size()));
    case PlayMode::LoopOne:
      return switchById(playid);
    case PlayMode::Shuffle: {
      if (music_list.size() == 1) {
        return switchById(0);
      }
      std::uniform_int_distribution<size_t> dist(0, music_list.size() - 1);
      size_t next = dist(rng);
      while (next == playid) {
        next = dist(rng);
      }
      return switchById(static_cast<uint>(next));
    }
    }
    return false;
  }

  bool toggle() {
    if (is_playing) {
      core_.stop();
      is_playing = false;
    } else {
      // 顺序播放到末尾停止后，再按播放从头开始当前歌曲
      if (core_.isFinished()) {
        core_.stop();
        if (!load_()) {
          return false;
        }
      }
      is_playing = core_.start();
    }
    return is_playing;
  }

  void clear() {
    core_.stop();
    is_playing = false;
    music_list.clear();
    playid = 0;
  }

  bool load(vector<PlayLists::Song> list, bool autoplay = true, uint start_id = 0) {
    clear();
    music_list = std::move(list);
    if (music_list.empty()) {
      return true;
    }
    if (start_id >= music_list.size()) {
      start_id = 0;
    }
    playid = start_id;
    if (!load_()) {
      return false;
    }
    if (autoplay) {
      is_playing = core_.start();
      return is_playing;
    }
    return true;
  }

  bool switchById(uint id) {
    if (id >= music_list.size()) {
      return false;
    }
    core_.stop();
    is_playing = false;
    playid = id;
    if (!load_()) {
      return false;
    }
    is_playing = core_.start();
    return is_playing;
  }

  uint next() {
    if (music_list.empty()) {
      return playid;
    }
    switchById(static_cast<uint>((playid + 1) % music_list.size()));
    return playid;
  }

  uint pre() {
    if (music_list.empty()) {
      return playid;
    }
    switchById(static_cast<uint>((playid + music_list.size() - 1) % music_list.size()));
    return playid;
  }

  vector<float> getVisualizerBars() { return core_.getVisualizerBars(); }
  float getPositionMs() { return core_.getPositionMs(); }
  bool seekToMs(uint32_t ms) { return core_.seekToMs(ms); }
  bool setSpeed(float s) {
    if (!core_.setSpeed(s)) {
      return false;
    }
    speed = s;
    return true;
  }
};
