#pragma once
#include <bits/stdc++.h>
#include <lyra/lyra.hpp>
using namespace std;
class CommandLine {
private:
  string music_add_;
  // vector<string> input_paths_;
  bool show_help_ = false;
  string error_;

  lyra::cli makeCli() {
    return lyra::cli()
        | lyra::opt(music_add_,"add")["-a"]["-add"]("将指定文件夹的音乐加入目录")
        // | lyra::arg(input_paths_, "file or dir")("你需要播放的音频的目录或音频文件（无歌单模式）")
        | lyra::help(show_help_)("显示帮助文档");
  }

public:
  bool parse(int argc, char *argv[]) {
    music_add_.clear();
    // input_paths_.clear();
    show_help_ = false;
    error_.clear();

    auto cli = makeCli();
    auto result = cli.parse({argc, argv});
    if (!result) {
      error_ = result.message();
      cerr << error_ << endl;
      return false;
    }
    if (show_help_) {
      cout << makeCli() << endl;
      return false;
    }
    return true;
  }
  // 拿数据
  const string &musicAdd() const { return music_add_; }
  // const vector<string> &inputPaths() const { return input_paths_; }
};
