// AIGC
#pragma once

#include <atomic>
#include <cstddef>
#include <mutex>
#include <string>
#include <vector>

// 一帧频谱数据：每个元素是一根柱子的高度（0.0f ~ 1.0f）
struct SpectrumFrame {
  std::vector<float> bars;
};

// 把帧序列保存成文本文件（可被 loadFrames 读回）
bool saveFrames(const std::string &path,
                const std::vector<SpectrumFrame> &frames);

// 从文本文件读取帧序列
bool loadFrames(const std::string &path, std::vector<SpectrumFrame> &frames);

// 帧录制器：start 后由采样线程 push 帧；最多录制 max_frames 帧
class FrameRecorder {
public:
  explicit FrameRecorder(size_t max_frames = 100);

  void start();  // 清空旧帧并开始录制
  void stop();   // 停止录制（保留已录的帧）
  bool active() const;
  void push(const std::vector<float> &bars);  // 非录制状态或已满时忽略
  bool save(const std::string &path) const;
  size_t count() const;

private:
  size_t max_frames_;
  std::atomic<bool> active_{false};
  mutable std::mutex mutex_;
  std::vector<SpectrumFrame> frames_;
};

// 帧回放器：循环播放读入的帧，由界面刷新线程按固定节奏调用 tick
class FramePlayer {
public:
  bool load(const std::string &path);
  void start();
  void stop();
  bool active() const;
  void tick();  // 前进一步（循环）
  std::vector<float> bars() const;
  size_t count() const;

private:
  std::vector<SpectrumFrame> frames_;
  std::atomic<bool> active_{false};
  std::atomic<size_t> index_{0};
  mutable std::mutex mutex_;
};
