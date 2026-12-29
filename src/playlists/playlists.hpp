#pragma once
#include <bits/stdc++.h>
#include <filesystem>
#include <sqlite_modern_cpp.h>
using namespace std;
namespace fs = filesystem;
using uint = unsigned int;

class PlayLists {
private:
  sqlite::database db;

public:
  struct PlaylistTable {
    uint id; // 1开始
    string name;
    string create_at;
  };

  struct Song {
    uint id;
    string file_path;
    string title;
    string artist;
    string album;
    string lyrics = "[]"; // JSON 文本
    string tags = "[]";   // 标签（JSON 文本）
  };
  static string utf8Path(const fs::path& p) {
#ifdef _WIN32
    auto u8 = p.u8string();
    return string(reinterpret_cast<const char*>(u8.data()), u8.size());
#else
    return p.string();
#endif
  }
  PlayLists(fs::path database_path) : db(utf8Path(database_path)) {
    db << "PRAGMA foreign_keys = ON;";
    db << "CREATE TABLE IF NOT EXISTS songs ("
          "   id          INTEGER PRIMARY KEY AUTOINCREMENT,"
          "   file_path   TEXT NOT NULL UNIQUE,"
          "   title       TEXT NOT NULL,"
          "   artist      TEXT NOT NULL,"
          "   album       TEXT NOT NULL,"
          "   tags        TEXT NOT NULL DEFAULT '[]',"
          "   lyrics      TEXT NOT NULL DEFAULT '[]',"
          "   created_at  TEXT NOT NULL DEFAULT (datetime('now')),"
          "   updated_at  TEXT NOT NULL DEFAULT (datetime('now'))"
          ");";

    // 兼容旧数据库：移除旧版 songs 表的 genre 列
    int has_genre = 0;
    db << "SELECT COUNT(*) FROM pragma_table_info('songs') WHERE name = 'genre';" >> has_genre;
    if (has_genre > 0) {
      db << "ALTER TABLE songs DROP COLUMN genre;";
    }

    // 兼容旧数据库：老版本 songs 表没有 tags 列时补上
    int has_tags = 0;
    db << "SELECT COUNT(*) FROM pragma_table_info('songs') WHERE name = 'tags';" >> has_tags;
    if (has_tags == 0) {
      db << "ALTER TABLE songs ADD COLUMN tags TEXT NOT NULL DEFAULT '[]';";
    }

    db << "CREATE TABLE IF NOT EXISTS playlist ("
          "   id          INTEGER PRIMARY KEY AUTOINCREMENT,"
          "   name        TEXT NOT NULL UNIQUE,"
          "   created_at  TEXT NOT NULL DEFAULT (datetime('now'))"
          ");";
    db << "CREATE TABLE IF NOT EXISTS playlist_songs ("
          "   playlist_id INTEGER NOT NULL REFERENCES playlist(id) ON DELETE CASCADE,"
          "   song_id     INTEGER NOT NULL REFERENCES songs(id) ON DELETE CASCADE,"
          "   position    INTEGER NOT NULL,"
          "   added_at    TEXT NOT NULL DEFAULT (datetime('now')),"
          "   PRIMARY KEY (playlist_id, song_id),"
          "   UNIQUE (playlist_id, position)"
          ");";
    db << "CREATE INDEX IF NOT EXISTS idx_playlist_songs_song ON playlist_songs(song_id);";
  }
  // 函数定义部分
  // 查询歌单表
  vector<PlaylistTable> getPlaylistTable() {
    vector<PlaylistTable> tables;
    db << "SELECT id, name, created_at FROM playlist ORDER BY id;" >>
        [&](uint id, string name, string create_at) {
      tables.push_back(PlaylistTable{id, name, create_at});
    };
    return tables;
  }
  // 创建或查询歌单
  uint getOrCreatePlaylist(string playlist_name) {
    db << "INSERT OR IGNORE INTO playlist (name) VALUES (?);" << playlist_name;
    uint id = 0;
    db << "SELECT id FROM playlist WHERE name = ? LIMIT 1;" << playlist_name >> id;
    return id;
  }
  //删除歌单
  bool deletePlaylist(uint playlist_id) {
    uint count = 0;
    db << "SELECT COUNT(*) FROM playlist WHERE id = ?;" << playlist_id >> count;
    if (count == 0) {
      return false;
    }
    db << "DELETE FROM playlist WHERE id = ?;" << playlist_id;
    return true;
  }
  // 重命名歌单
  bool renamePlaylist(uint playlist_id, const string &new_name) {
    if (new_name.empty()) {
      return false;
    }
    uint count = 0;
    db << "SELECT COUNT(*) FROM playlist WHERE id = ?;" << playlist_id >> count;
    if (count == 0) {
      return false;
    }
    uint name_count = 0;
    db << "SELECT COUNT(*) FROM playlist WHERE name = ? AND id != ?;"
       << new_name << playlist_id >> name_count;
    if (name_count > 0) {
      return false;
    }
    try {
      db << "UPDATE playlist SET name = ? WHERE id = ?;" << new_name << playlist_id;
      return true;
    } catch (...) {
      return false;
    }
  }
  // 将歌曲加入歌单
  bool addSongToPlaylist(uint playlist_id, uint song_id) {
    uint count = 0;
    db << "SELECT COUNT(*) FROM playlist_songs WHERE playlist_id = ? AND song_id = ?;"
       << playlist_id << song_id
        >> count;
    if (count > 0) {
      return false;
    } else {
      db << "INSERT INTO playlist_songs (playlist_id, song_id, position) "
            "VALUES (?, ?, "
            "        (SELECT COALESCE(MAX(position), 0) + 1 "
            "         FROM playlist_songs WHERE playlist_id = ?));"
         << playlist_id << song_id << playlist_id;
      return true;
    }
  }
  // 从歌单移除歌曲
  bool removeSongFromPlaylist(uint playlist_id, uint song_id) {
    uint count = 0;
    db << "SELECT COUNT(*) FROM playlist_songs WHERE playlist_id = ? AND song_id = ?;"
       << playlist_id << song_id
        >> count;
    if (count == 0) {
      return false;
    } else {
      db << "DELETE FROM playlist_songs "
            "WHERE playlist_id = ? AND song_id = ?;"
         << playlist_id << song_id;
      return true;
    }
  }
  // 更新歌单中歌曲顺序
  bool updatePlaylistOrder(uint playlist_id, const vector<uint> &song_ids) {
    db << "BEGIN TRANSACTION;";
    try {
      db << "UPDATE playlist_songs SET position = -position WHERE playlist_id = ?;"
         << playlist_id;
      for (size_t i = 0; i < song_ids.size(); ++i) {
        db << "UPDATE playlist_songs SET position = ? WHERE playlist_id = ? AND song_id = ?;"
           << static_cast<int>(i + 1) << playlist_id << song_ids[i];
      }
      db << "COMMIT;";
      return true;
    } catch (...) {
      db << "ROLLBACK;";
      return false;
    }
  }

  // 添加歌曲
  uint addSong(const Song &song) {
    db << "INSERT INTO songs (file_path, title, artist, album, tags, lyrics) "
          "VALUES (?, ?, ?, ?, ?, ?) "
          "ON CONFLICT(file_path) DO UPDATE SET "
          "title = excluded.title, "
          "artist = excluded.artist, "
          "album = excluded.album, "
          "tags = excluded.tags, "
          "lyrics = excluded.lyrics, "
          "updated_at = datetime('now');"
       << song.file_path << song.title << song.artist << song.album << song.tags << song.lyrics;
    uint song_id = 0;
    db << "SELECT id FROM songs WHERE file_path = ? LIMIT 1;" << song.file_path >> song_id;
    return song_id;
  }
  // 歌曲查询
  // 所有
  vector<Song> getAllSongs() {
    vector<Song> songs;
    db << "SELECT id, file_path, title, artist, album, lyrics, tags FROM songs ORDER BY id;" >>
        [&](uint id, string file_path, string title, string artist, string album, string lyrics,
            string tags) {
      songs.push_back(Song{id, file_path, title, artist, album, lyrics, tags});
    };
    return songs;
  }
  // 按关键词搜索全部歌曲：歌名 / 歌手 / 专辑（忽略英文大小写）
  vector<Song> searchSongs(const string &keyword) {
    vector<Song> all = getAllSongs();
    string needle = keyword;
    while (!needle.empty() && std::isspace(static_cast<unsigned char>(needle.front()))) {
      needle.erase(needle.begin());
    }
    while (!needle.empty() && std::isspace(static_cast<unsigned char>(needle.back()))) {
      needle.pop_back();
    }
    auto lower = [](string value) {
      transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
      });
      return value;
    };
    if (needle.empty()) {
      return all;
    }
    needle = lower(needle);
    vector<Song> result;
    for (const auto &song : all) {
      const string haystack = lower(song.title + " " + song.artist + " " + song.album);
      if (haystack.find(needle) != string::npos) {
        result.push_back(song);
      }
    }
    return result;
  }
  // 歌单id
  vector<Song> getSongsInPlaylist(uint playlist_id) {
    vector<Song> songs;
    db << "SELECT s.id, s.file_path, s.title, s.artist, s.album, s.lyrics, s.tags "
          "FROM songs s "
          "JOIN playlist_songs ps ON ps.song_id = s.id "
          "WHERE ps.playlist_id = ? "
          "ORDER BY ps.position;"
       << playlist_id
        >>
        [&](uint id, string file_path, string title, string artist, string album, string lyrics,
            string tags) {
      songs.push_back(Song{id, file_path, title, artist, album, lyrics, tags});
    };
    return songs;
  }
  // 歌曲id
  optional<Song> getSongById(uint song_id) {
    optional<Song> song;
    db << "SELECT id, file_path, title, artist, album, lyrics, tags "
          "FROM songs WHERE id = ? LIMIT 1;"
       << song_id
       >> [&](uint id, string file_path, string title, string artist,
              string album, string lyrics, string tags) {
            song = Song{id, file_path, title, artist, album, lyrics, tags};
          };
    return song;
  }
  // 歌曲路径
  optional<Song> getSongByPath(const string &file_path) {
    optional<Song> song;
    db << "SELECT id, file_path, title, artist, album, lyrics, tags "
          "FROM songs WHERE file_path = ? LIMIT 1;"
       << file_path
       >> [&](uint id, string path, string title, string artist, string album,
              string lyrics, string tags) {
            song = Song{id, path, title, artist, album, lyrics, tags};
          };
    return song;
  }
  // 删除歌曲
  bool deleteSong(uint song_id) {
    uint count = 0;
    db << "SELECT COUNT(*) FROM songs WHERE id = ?;" << song_id >> count;
    if (count == 0) {
      return false;
    }
    db << "DELETE FROM songs WHERE id = ?;" << song_id;
    return true;
  }
  //默认歌单
  void ensurePlaylist(uint playlist_id, const string &name = "默认歌单") {
    uint count = 0;
    db << "SELECT COUNT(*) FROM playlist WHERE id = ?;" << playlist_id >> count;
    if (count > 0) {
      return;
    }
    uint name_count = 0;
    db << "SELECT COUNT(*) FROM playlist WHERE name = ?;" << name >> name_count;
    string final_name = name_count == 0 ? name : (name + " #" + to_string(playlist_id));
    db << "INSERT OR IGNORE INTO playlist (id, name) VALUES (?, ?);" << playlist_id << final_name;
  }
};
