// AIGC
#include "frames.h"

#include <cmath>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace {

// 文件头里的版本号
constexpr int kFrameFileVersion = 1;

}  // namespace

bool saveFrames(const std::string &path,
                const std::vector<SpectrumFrame> &frames) {
  std::ofstream out(path, std::ios::binary);
  if (!out) {
    return false;
  }
  out << "XTPFRAMES " << kFrameFileVersion << '\n';
  if (frames.empty()) {
    out << "BARS 0\n";
    out << "FRAMES 0\n";
    return static_cast<bool>(out);
  }
  const size_t bar_count = frames.front().bars.size();
  // 所有帧的柱子数量必须一致
  for (const auto &frame : frames) {
    if (frame.bars.size() != bar_count) {
      return false;
    }
  }
  out << "BARS " << bar_count << '\n';
  out << "FRAMES " << frames.size() << '\n';
  out << std::fixed << std::setprecision(4);
  for (const auto &frame : frames) {
    for (size_t i = 0; i < frame.bars.size(); ++i) {
      if (i > 0) {
        out << ' ';
      }
      // 限制在 0~1 之间，防止写出脏数据
      float value = frame.bars[i];
      if (!(value == value)) {  // NaN
        value = 0.0f;
      }
      if (value < 0.0f) {
        value = 0.0f;
      }
      if (value > 1.0f) {
        value = 1.0f;
      }
      out << value;
    }
    out << '\n';
  }
  return static_cast<bool>(out);
}

bool loadFrames(const std::string &path, std::vector<SpectrumFrame> &frames) {
  frames.clear();
  std::ifstream in(path);
  if (!in) {
    return false;
  }
  std::string magic;
  int version = 0;
  if (!(in >> magic) || magic != "XTPFRAMES" || !(in >> version) ||
      version != kFrameFileVersion) {
    return false;
  }
  std::string bars_keyword;
  std::string frames_keyword;
  size_t bar_count = 0;
  size_t frame_count = 0;
  if (!(in >> bars_keyword) || bars_keyword != "BARS" || !(in >> bar_count) ||
      !(in >> frames_keyword) || frames_keyword != "FRAMES" ||
      !(in >> frame_count)) {
    return false;
  }
  // 防止损坏的文件占用过多内存
  if (bar_count > 4096 || frame_count > 100000) {
    return false;
  }
  std::vector<SpectrumFrame> loaded;
  loaded.reserve(frame_count);
  for (size_t f = 0; f < frame_count; ++f) {
    SpectrumFrame frame;
    frame.bars.resize(bar_count);
    for (size_t i = 0; i < bar_count; ++i) {
      float value = 0.0f;
      if (!(in >> value)) {
        return false;
      }
      if (!(value == value)) {
        value = 0.0f;
      }
      if (value < 0.0f) {
        value = 0.0f;
      }
      if (value > 1.0f) {
        value = 1.0f;
      }
      frame.bars[i] = value;
    }
    loaded.push_back(std::move(frame));
  }
  frames = std::move(loaded);
  return true;
}

FrameRecorder::FrameRecorder(size_t max_frames) : max_frames_(max_frames) {}

void FrameRecorder::start() {
  std::lock_guard<std::mutex> lock(mutex_);
  frames_.clear();
  active_ = true;
}

void FrameRecorder::stop() { active_ = false; }

bool FrameRecorder::active() const { return active_.load(); }

void FrameRecorder::push(const std::vector<float> &bars) {
  if (!active_.load()) {
    return;
  }
  std::lock_guard<std::mutex> lock(mutex_);
  if (!active_.load() || frames_.size() >= max_frames_) {
    return;
  }
  frames_.push_back(SpectrumFrame{bars});
}

size_t FrameRecorder::count() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return frames_.size();
}

bool FrameRecorder::save(const std::string &path) const {
  std::vector<SpectrumFrame> copy;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    copy = frames_;
  }
  return saveFrames(path, copy);
}

bool FramePlayer::load(const std::string &path) {
  std::lock_guard<std::mutex> lock(mutex_);
  std::vector<SpectrumFrame> loaded;
  if (!loadFrames(path, loaded) || loaded.empty()) {
    return false;
  }
  frames_ = std::move(loaded);
  index_ = 0;
  return true;
}

void FramePlayer::start() {
  if (count() == 0) {
    return;
  }
  index_ = 0;
  active_ = true;
}

void FramePlayer::stop() { active_ = false; }

bool FramePlayer::active() const { return active_.load(); }

void FramePlayer::tick() {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!active_.load() || frames_.empty()) {
    return;
  }
  index_ = (index_ + 1) % frames_.size();
}

std::vector<float> FramePlayer::bars() const {
  std::lock_guard<std::mutex> lock(mutex_);
  if (frames_.empty()) {
    return {};
  }
  return frames_[index_.load() % frames_.size()].bars;
}

size_t FramePlayer::count() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return frames_.size();
}
