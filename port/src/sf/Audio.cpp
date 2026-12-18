#include "Audio.hpp"
#include "../log.h"
#include "../vra.h"
#include "../resources.h"
#include <vector>

extern Vra* g_vra;

namespace sf {
const Time Time::Zero;

Clock::Clock() : start_(logNowUs()) {}
Time Clock::getElapsedTime() const { return Time((int64_t)(logNowUs() - start_)); }
Time Clock::restart() { uint64_t n = logNowUs(); Time t((int64_t)(n - start_)); start_ = n; return t; }

static std::string vraPath(const std::string& n) { return n.compare(0, 2, "./") == 0 ? n.substr(2) : n; }

bool SoundBuffer::loadFromFile(const std::string& name) {
    std::vector<uint8_t> b;
    if (!g_vra || !g_vra->read(vraPath(name), b)) { LOGE("[I/O] sonido no está en data.vra: %s", name.c_str()); return false; }
    ext_ = nullptr;
    return sb_.loadWav(b.data(), b.size());
}
bool SoundBuffer::fromResource(const std::string& name) {
    const ::SoundBuffer* s = res::sound(name);
    if (!s) return false;
    ext_ = s;
    return true;
}

void Sound::play() {
    if (!buf_) return;
    stop();
    voice_ = audio::play(&buf_->native(), vol_ / 100.f, pan_, pitch_);
    startUs_ = logNowUs();
}
SoundSource::Status Sound::getStatus() const {
    if (voice_ < 0 || !buf_) return Stopped;
    // La voz se libera sola al acabar; basta con comparar la duración (ajustada al tono).
    float dur = buf_->getDuration().asSeconds() / (pitch_ > 0 ? pitch_ : 1);
    return (logNowUs() - startUs_) / 1e6f < dur ? Playing : Stopped;
}

bool Music::openFromFile(const std::string& name) { name_ = vraPath(name); return g_vra && g_vra->find(name_); }
void Music::play() {
    std::string aac = "ux0:data/vagante/music/";
    for (char c : name_.substr(0, name_.size() - 4)) { if (c == '/') aac += "__"; else aac += c; }
    aac += ".aac";
    playing_ = audio::playMusicAac(aac.c_str(), loop_, vol_ / 100.f);
    if (!playing_) {
        LOGE("[audio] sin AAC para %s: OGG por software [CPU-bound si dura]", name_.c_str());
        std::vector<uint8_t> b;
        if (g_vra && g_vra->read(name_, b)) playing_ = audio::playMusic(b, loop_, vol_ / 100.f);
    }
}
void Music::stop() { if (playing_) audio::stopMusic(); playing_ = false; }

}  // namespace sf
