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
  uint playid = 0;
  bool is_playing = false;
  float speed = 1.0f;
  vector<PlayLists::Song> music_list;

  bool toggle() {
    if (is_playing) {
      core_.stop();
      is_playing = false;
    } else {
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
  bool setSpeed(float s) {
    if (!core_.setSpeed(s)) {
      return false;
    }
    speed = s;
    return true;
  }
};
