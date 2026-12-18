#pragma once
#include "../playlists/playlists.hpp"
#include "lyrc/lyrc.hpp"
#include <bits/stdc++.h>
#include <nlohmann/json.hpp>
#include <taglib/fileref.h>
using namespace std;
using json = nlohmann::json;
namespace fs = filesystem;

namespace Tools {
inline bool isMusic(const fs::path &p) {
  TagLib::FileRef file(p.c_str());
  return !file.isNull();
}
inline PlayLists::Song pathToSong(fs::path path) {
  PlayLists::Song t;
  t.file_path = path.string();
  t.title = path.filename().string();

  TagLib::FileRef file(path.c_str());
  if (file.isNull()) {
    return t;
  }

  auto tag = file.tag();
  if (tag != nullptr) {
    if (!tag->title().isEmpty()) {
      t.title = tag->title().to8Bit(true);
    }
    t.artist = tag->artist().to8Bit(true);
    t.album = tag->album().to8Bit(true);
  }

  json lyrics = json::array();
  for (const auto &line : getLyrics(file)) {
    lyrics.push_back({{"start_time", line.start_time}, {"lyrc", line.lyrc}});
  }
  t.lyrics = lyrics.dump();
  return t;
}

// 将JSON歌词还原Lyrc列表
inline vector<Lyrc> jsonToLyrics(const string &text) {
  vector<Lyrc> lines;
  try {
    json parsed = json::parse(text);
    if (!parsed.is_array()) {
      return lines;
    }
    for (const auto &item : parsed) {
      if (!item.is_object())
        continue;
      Lyrc line;
      line.start_time = item.value("start_time", 0);
      line.lyrc = item.value("lyrc", string());
      lines.push_back(std::move(line));
    }
  } catch (const std::exception &) {
  }
  return lines;
}
inline uint getSumTimeFromSong(fs::path path) {
  TagLib::FileRef file(path.c_str());
  if (file.isNull() || file.audioProperties() == nullptr) {
    return 0;
  }
  return static_cast<uint>(file.audioProperties()->lengthInMilliseconds());
}
} // namespace Tools
