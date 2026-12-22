#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>
extern "C" {
#include <cavacore.h>
}
#include "audio_player.h"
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
struct AudioPlayer::Impl {
    ma_decoder dec{};
    ma_device dev{};
    cava_plan* plan = nullptr;
    vector<double> in;    // 喂 cava数据
    vector<double> out;   // ca算出
    vector<float> bars;   // 界面
    mutex m;
    uint32_t pos = 0;
    bool loaded = false;
    bool playing = false;
   static void onAudio(ma_device* d, void* output, const void*, ma_uint32 frames) {
        Impl* s = (Impl*)d->pUserData;
        int ch = s->dec.outputChannels;
        float* buf = (float*)output;
        // 输出 = 0
        for (int i = 0; i < (int)frames * ch; i++) buf[i] = 0;
        // J Ma
        ma_uint64 got = 0;
        if (ma_decoder_read_pcm_frames(&s->dec, output, frames, &got) != MA_SUCCESS || !got)
            return;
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
    // 清上首
    if (impl_->plan) { cava_destroy(impl_->plan); free(impl_->plan); impl_->plan = nullptr; }
    if (impl_->loaded) { ma_decoder_uninit(&impl_->dec); impl_->loaded = false; }
    // 打 W Jian
    ma_decoder_config cfg = ma_decoder_config_init(ma_format_f32, 0, 0);
#ifdef _WIN32
    std::wstring widePath = utf8ToWide(file);
    ma_result initResult = ma_decoder_init_file_w(widePath.c_str(), &cfg, &impl_->dec);
#else
    ma_result initResult = ma_decoder_init_file(file.c_str(), &cfg, &impl_->dec);
#endif
    if (initResult != MA_SUCCESS) return false;
    // 初始ca
    impl_->plan = cava_init(numBars, impl_->dec.outputSampleRate, impl_->dec.outputChannels,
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
    impl_->loaded = true;
    return true;}
bool AudioPlayer::start() {
    if (!impl_->loaded || impl_->playing) return false;
    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format   = ma_format_f32;
    cfg.playback.channels = impl_->dec.outputChannels;
    cfg.sampleRate        = impl_->dec.outputSampleRate;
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
vector<float> AudioPlayer::getVisualizerBars() const {
    lock_guard<mutex> lk(impl_->m);
    return impl_->bars;
}
uint32_t AudioPlayer::getPositionMs() const {
    lock_guard<mutex> lk(impl_->m);
    return impl_->pos;
}
