#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>
extern "C" {
#include <cavacore.h>
}
#include "audio_player.h"
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <mutex>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif
using namespace std;
#ifdef _WIN32
static std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) return std::wstring();
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    if (len <= 0) return std::wstring();
    std::wstring w((size_t)len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], len);
    return w;
}
#endif
// 按输出声道数和采样率打开解码器；两个为 0 时使用文件原始参数
static ma_result openDecoder(const string& file, ma_uint32 outputChannels,
                             ma_uint32 outputSampleRate, ma_decoder* dec) {
    ma_decoder_config cfg =
        ma_decoder_config_init(ma_format_f32, outputChannels, outputSampleRate);
#ifdef _WIN32
    std::wstring widePath = utf8ToWide(file);
    return ma_decoder_init_file_w(widePath.c_str(), &cfg, dec);
#else
    return ma_decoder_init_file(file.c_str(), &cfg, dec);
#endif
}
struct AudioPlayer::Impl {
    ma_decoder dec{};
    ma_device dev{};
    cava_plan* plan = nullptr;
    vector<double> in;    // 喂 cava数据
    vector<double> out;   // ca算出
    vector<float> bars;   // 界面
    mutex m;
    uint32_t pos = 0;
    float speed = 1.0f;
    ma_uint32 source_rate = 0;
    ma_uint32 source_channels = 0;
    string file;
    bool loaded = false;
    bool playing = false;
    std::atomic<bool> finished{false};
   static void onAudio(ma_device* d, void* output, const void*, ma_uint32 frames) {
        Impl* s = (Impl*)d->pUserData;
        int ch = s->dec.outputChannels;
        float* buf = (float*)output;
        // 输出 = 0
        for (int i = 0; i < (int)frames * ch; i++) buf[i] = 0;
        if (s->finished.load()) return;
        // J Ma
        ma_uint64 got = 0;
        if (ma_decoder_read_pcm_frames(&s->dec, output, frames, &got) != MA_SUCCESS || !got) {
            s->finished.store(true);
            return;
        }
        // 读到不足一帧缓冲说明已到文件末尾
        if (got < frames) s->finished.store(true);
        // f → double → ca
        int total = min((int)got * ch, (int)s->in.size());
        for (int i = 0; i < total; i++) s->in[i] = buf[i];
        // 算Ping谱
        cava_execute(s->in.data(), total, s->out.data(), s->plan);
        // 写结果
        s->m.lock();
        for (int i = 0; i < (int)s->bars.size(); i++) {
            double v = s->out[i];
            s->bars[i] = v < 0 ? 0 : v > 1 ? 1 : (float)v;}
        ma_uint64 cur = 0;
        ma_decoder_get_cursor_in_pcm_frames(&s->dec, &cur);
        s->pos = cur * 1000 / s->dec.outputSampleRate;
        s->m.unlock();}};
AudioPlayer::AudioPlayer() : impl_(new Impl()) {}
AudioPlayer::~AudioPlayer() {
    stop();
    if (impl_->plan) { cava_destroy(impl_->plan); free(impl_->plan); }
    if (impl_->loaded) ma_decoder_uninit(&impl_->dec);
}
bool AudioPlayer::load(const string& file, int numBars) {
    stop();
    impl_->finished.store(false);
    // 清上首
    if (impl_->plan) { cava_destroy(impl_->plan); free(impl_->plan); impl_->plan = nullptr; }
    if (impl_->loaded) { ma_decoder_uninit(&impl_->dec); impl_->loaded = false; }
    // 先以原始采样率打开一次，记录文件原始采样率
    if (openDecoder(file, 0, 0, &impl_->dec) != MA_SUCCESS) return false;
    const ma_uint32 native_rate = impl_->dec.outputSampleRate;
    const ma_uint32 native_channels = impl_->dec.outputChannels;
    // 按倍速设置解码器输出采样率（重采样即变速，会变调）
    if (impl_->speed != 1.0f) {
        ma_uint32 out_rate = (ma_uint32)(native_rate / impl_->speed + 0.5f);
        if (out_rate < 1000) out_rate = 1000;
        ma_decoder_uninit(&impl_->dec);
        if (openDecoder(file, native_channels, out_rate, &impl_->dec) != MA_SUCCESS) return false;
    }
    // 初始ca
    impl_->plan = cava_init(numBars, native_rate, native_channels,
                            1, 0.77, 50, 10000);
    if (!impl_->plan || impl_->plan->status) {
        free(impl_->plan); impl_->plan = nullptr;
        ma_decoder_uninit(&impl_->dec);
        return false;}
    // 分缓冲
    impl_->bars.resize(impl_->plan->number_of_bars);
    impl_->out.resize(impl_->plan->number_of_bars * impl_->plan->audio_channels);
    impl_->in.resize(impl_->plan->input_buffer_size);
    impl_->pos = 0;
    impl_->source_rate = native_rate;
    impl_->source_channels = native_channels;
    impl_->file = file;
    impl_->loaded = true;
    impl_->finished.store(false);
    return true;}
bool AudioPlayer::start() {
    if (!impl_->loaded || impl_->playing) return false;
    impl_->finished.store(false);
    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format   = ma_format_f32;
    cfg.playback.channels = impl_->dec.outputChannels;
    // 设备用原始采样率播放，解码器输出用原始采样率/倍速，实现变速
    cfg.sampleRate        = impl_->source_rate;
    cfg.dataCallback      = Impl::onAudio;
    cfg.pUserData         = impl_.get();
    if (ma_device_init(nullptr, &cfg, &impl_->dev) != MA_SUCCESS) return false;
    if (ma_device_start(&impl_->dev) != MA_SUCCESS) {
        ma_device_uninit(&impl_->dev);
        return false;}
    impl_->playing = true;
    return true;}
void AudioPlayer::stop() {
    if (impl_->playing) { ma_device_uninit(&impl_->dev); impl_->playing = false; }
}
bool AudioPlayer::setSpeed(float speed) {
    if (speed < 0.5f) speed = 0.5f;
    if (speed > 3.0f) speed = 3.0f;
    if (std::fabs(speed - impl_->speed) < 0.001f) return true;
    const bool was_playing = impl_->playing;
    uint32_t position = 0;
    if (impl_->loaded) {
        lock_guard<mutex> lk(impl_->m);
        position = impl_->pos;
    }
    if (was_playing) stop();
    const float old_speed = impl_->speed;
    impl_->speed = speed;
    if (!impl_->loaded) return true;
    const string file = impl_->file;
    const ma_uint32 source_rate = impl_->source_rate;
    const ma_uint32 source_channels = impl_->source_channels;
    ma_uint32 out_rate = (ma_uint32)(source_rate / speed + 0.5f);
    if (out_rate < 1000) out_rate = 1000;
    ma_decoder_uninit(&impl_->dec);
    if (openDecoder(file, source_channels, out_rate, &impl_->dec) != MA_SUCCESS) {
        ma_uint32 restore_rate = (ma_uint32)(source_rate / old_speed + 0.5f);
        if (restore_rate < 1000) restore_rate = 1000;
        openDecoder(file, source_channels, restore_rate, &impl_->dec);
        impl_->speed = old_speed;
        if (was_playing) start();
        return false;
    }
    // 保持原来的播放位置（按新的输出采样率换算帧数）
    ma_uint64 target = (ma_uint64)((double)position / 1000.0 * impl_->dec.outputSampleRate);
    ma_decoder_seek_to_pcm_frame(&impl_->dec, target);
    impl_->finished.store(false);
    {
        lock_guard<mutex> lk(impl_->m);
        impl_->pos = position;
    }
    if (was_playing) return start();
    return true;
}
float AudioPlayer::getSpeed() const {
    return impl_->speed;
}
bool AudioPlayer::seekToMs(uint32_t positionMs) {
    if (!impl_->loaded || impl_->dec.outputSampleRate == 0) return false;
    const bool was_playing = impl_->playing;
    if (was_playing) stop();
    // 按当前解码器的输出采样率把毫秒换算成帧位置
    ma_uint64 target = (ma_uint64)((double)positionMs / 1000.0 *
                                   impl_->dec.outputSampleRate);
    if (ma_decoder_seek_to_pcm_frame(&impl_->dec, target) != MA_SUCCESS) {
        if (was_playing) start();
        return false;
    }
    impl_->finished.store(false);
    {
        lock_guard<mutex> lk(impl_->m);
        impl_->pos = positionMs;
        for (auto &b : impl_->bars) b = 0.0f;
    }
    if (was_playing) return start();
    return true;
}
bool AudioPlayer::isFinished() const {
    return impl_->finished.load();
}
vector<float> AudioPlayer::getVisualizerBars() const {
    lock_guard<mutex> lk(impl_->m);
    return impl_->bars;
}
uint32_t AudioPlayer::getPositionMs() const {
    lock_guard<mutex> lk(impl_->m);
    return impl_->pos;
}
