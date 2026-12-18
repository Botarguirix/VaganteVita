// sf::SoundBuffer, sf::Sound, sf::Music propios sobre el mezclador (audio.h).
// Música: si existe ux0:data/vagante/music/<ruta con / → __>.aac se usa el chip AAC; si no, OGG por software.
#pragma once
#include "../audio.h"
#include <string>

namespace sf {

class Time {
public:
    Time() = default;
    float asSeconds() const { return us_ / 1e6f; }
    int32_t asMilliseconds() const { return (int32_t)(us_ / 1000); }
    int64_t asMicroseconds() const { return us_; }
    bool operator<(const Time& o) const { return us_ < o.us_; }
    bool operator>(const Time& o) const { return us_ > o.us_; }
    bool operator<=(const Time& o) const { return us_ <= o.us_; }
    bool operator>=(const Time& o) const { return us_ >= o.us_; }
    bool operator==(const Time& o) const { return us_ == o.us_; }
    Time operator+(const Time& o) const { return Time(us_ + o.us_); }
    Time operator-(const Time& o) const { return Time(us_ - o.us_); }
    Time& operator+=(const Time& o) { us_ += o.us_; return *this; }
    static const Time Zero;
    explicit Time(int64_t us) : us_(us) {}
private:
    int64_t us_ = 0;
};
inline Time seconds(float s) { return Time((int64_t)(s * 1e6f)); }
inline Time milliseconds(int32_t ms) { return Time((int64_t)ms * 1000); }
inline Time microseconds(int64_t us) { return Time(us); }

class Clock {
public:
    Clock();
    Time getElapsedTime() const;
    Time restart();
private:
    uint64_t start_;
};

class SoundSource {
public:
    enum Status { Stopped, Paused, Playing };
    virtual ~SoundSource() = default;
    void setVolume(float v) { vol_ = v; apply(); }   // 0..100 como SFML
    float getVolume() const { return vol_; }
    void setPitch(float p) { pitch_ = p; }
    float getPitch() const { return pitch_; }
    void setPan(float p) { pan_ = p; }
    void setRelativeToListener(bool) {}
    void setPosition(float, float, float) {}
    void setMinDistance(float) {}
    void setAttenuation(float) {}
protected:
    virtual void apply() {}
    float vol_ = 100, pitch_ = 1, pan_ = 0;
};

class SoundBuffer {
public:
    bool loadFromFile(const std::string& vraName);
    bool loadFromMemory(const void* d, size_t n) { ext_ = nullptr; return sb_.loadWav((const uint8_t*)d, n); }
    bool fromResource(const std::string& vraName);   // el del ResourceManager, sin copiarlo; false si aún no está
    unsigned getChannelCount() const { return native().channels; }
    unsigned getSampleRate() const { return native().rate; }
    Time getDuration() const { const ::SoundBuffer& b = native();
                               return Time(b.channels && b.rate ? (int64_t)b.pcm.size() * 1000000 / b.channels / b.rate : 0); }
    const ::SoundBuffer& native() const { return ext_ ? *ext_ : sb_; }
private:
    ::SoundBuffer sb_;
    const ::SoundBuffer* ext_ = nullptr;
};

class Sound : public SoundSource {
public:
    Sound() = default;
    explicit Sound(const SoundBuffer& b) : buf_(&b) {}
    void setBuffer(const SoundBuffer& b) { buf_ = &b; }
    const SoundBuffer* getBuffer() const { return buf_; }
    void play();
    void stop() { audio::stop(voice_); voice_ = -1; }
    void pause() { stop(); }
    void setLoop(bool) {}
    Status getStatus() const;
private:
    const SoundBuffer* buf_ = nullptr;
    int voice_ = -1;
    uint64_t startUs_ = 0;
};

class Music : public SoundSource {
public:
    bool openFromFile(const std::string& vraName);
    void play();
    void stop();
    void pause() { stop(); }
    void setLoop(bool l) { loop_ = l; }
    bool getLoop() const { return loop_; }
    Status getStatus() const { return playing_ ? Playing : Stopped; }
    Time getDuration() const { return Time(0); }
    Time getPlayingOffset() const { return Time(0); }
    void setPlayingOffset(Time) {}
    unsigned getChannelCount() const { return 2; }
protected:
    void apply() override { if (playing_) audio::setMusicVolume(vol_ / 100.f); }
private:
    std::string name_;
    bool loop_ = false, playing_ = false;
};

}  // namespace sf
