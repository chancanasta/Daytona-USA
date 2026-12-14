#include "app/Diag.h"

#include "app/AudioOut.h"
#include "app/Game.h"
#include "core/AudioQueue.h"
#include "tools/common/input_script.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace dusa {
namespace {

uint32_t crc32(const uint8_t* d, size_t n, uint32_t crc = 0) {
    static uint32_t table[256];
    static bool init = false;
    if (!init) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        init = true;
    }
    crc = ~crc;
    for (size_t i = 0; i < n; ++i) crc = table[(crc ^ d[i]) & 0xff] ^ (crc >> 8);
    return ~crc;
}

void be32(std::vector<uint8_t>& o, uint32_t v) { for (int s = 24; s >= 0; s -= 8) o.push_back(uint8_t(v >> s)); }

void chunk(std::vector<uint8_t>& o, const char* type, const std::vector<uint8_t>& data) {
    be32(o, uint32_t(data.size()));
    std::vector<uint8_t> td(type, type + 4);
    td.insert(td.end(), data.begin(), data.end());
    o.insert(o.end(), td.begin(), td.end());
    be32(o, crc32(td.data(), td.size()));
}

} // namespace

bool writePng(const std::string& path, const uint32_t* argb, int w, int h) {
    std::vector<uint8_t> raw;
    raw.reserve(size_t(h) * (1 + size_t(w) * 3));
    for (int y = 0; y < h; ++y) {
        raw.push_back(0); // filter: none
        for (int x = 0; x < w; ++x) {
            const uint32_t p = argb[size_t(y) * size_t(w) + size_t(x)];
            raw.push_back(uint8_t(p >> 16)); raw.push_back(uint8_t(p >> 8)); raw.push_back(uint8_t(p));
        }
    }
    std::vector<uint8_t> z{0x78, 0x01};
    for (size_t pos = 0; pos < raw.size() || pos == 0;) {
        const size_t n = std::min<size_t>(65535, raw.size() - pos);
        const bool last = pos + n >= raw.size();
        z.push_back(last ? 1 : 0);
        z.push_back(uint8_t(n)); z.push_back(uint8_t(n >> 8));
        z.push_back(uint8_t(~n)); z.push_back(uint8_t((~n) >> 8));
        z.insert(z.end(), raw.begin() + long(pos), raw.begin() + long(pos + n));
        pos += n;
        if (last) break;
    }
    uint32_t a = 1, b = 0;
    for (uint8_t c : raw) { a = (a + c) % 65521; b = (b + a) % 65521; }
    be32(z, (b << 16) | a);

    std::vector<uint8_t> out{0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a};
    std::vector<uint8_t> ihdr;
    be32(ihdr, uint32_t(w)); be32(ihdr, uint32_t(h));
    ihdr.push_back(8); ihdr.push_back(2); ihdr.push_back(0); ihdr.push_back(0); ihdr.push_back(0);
    chunk(out, "IHDR", ihdr);
    chunk(out, "IDAT", z);
    chunk(out, "IEND", {});
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    f.write(reinterpret_cast<const char*>(out.data()), std::streamsize(out.size()));
    return bool(f);
}

struct Diag::Impl {
    tools::Script script;
    uint64_t frames = 3000;
    std::vector<uint64_t> shots;
    std::vector<std::pair<uint64_t, int>> aspects, overlays;
    std::vector<uint64_t> windowShots, tickShots;
    struct PadEv { uint64_t tick, len; uint32_t bits; };
    std::vector<PadEv> pads;
    uint64_t ticks = 0;
    std::string usb;
    struct Shot { uint64_t frame; int width; uint64_t hash; size_t nonblack; };
    std::vector<Shot> taken;
    struct Asp { uint64_t frame; int width; };
    std::vector<Asp> widths;
    std::vector<std::pair<uint64_t, double>> queued;
};

bool Diag::load(const std::string& dir) {
    dir_ = dir;
    const std::string path = dir + "selftest.txt";
    std::ifstream probe(path);
    if (!probe) return false;
    auto p = std::make_shared<Impl>();
    try { p->script.load(path); } catch (...) { return false; }
    std::string line;
    while (std::getline(probe, line)) {
        std::istringstream in(line);
        std::string k;
        in >> k;
        if (k == "frames") in >> p->frames;
        else if (k == "shot") { uint64_t f; if (in >> f) p->shots.push_back(f); }
        else if (k == "overlay") { uint64_t f; int on; if (in >> f >> on) p->overlays.push_back({f, on}); }
        else if (k == "ticks") in >> p->ticks;
        else if (k == "tickshot") { uint64_t f; if (in >> f) p->tickShots.push_back(f); }
        else if (k == "usb") in >> p->usb;
        else if (k == "pad") {
            uint64_t t; std::string name; uint64_t len = 4;
            if (in >> t >> name) {
                in >> len;
                static const struct { const char* n; Pad p; } names[] = {{"a", Pad::A}, {"b", Pad::B}, {"x", Pad::X}, {"y", Pad::Y}, {"lb", Pad::LB}, {"rb", Pad::RB},
                    {"menu", Pad::Start}, {"view", Pad::View}, {"up", Pad::Up}, {"down", Pad::Down}, {"left", Pad::Left}, {"right", Pad::Right}};
                for (auto& n : names) if (name == n.n) p->pads.push_back({t, len, padBit(n.p)});
            }
        }
        else if (k == "windowshot") { uint64_t f; if (in >> f) p->windowShots.push_back(f); }
        else if (k == "aspect") { uint64_t f; int a; if (in >> f >> a) p->aspects.push_back({f, a}); }
    }
    p_ = p;
    active_ = true;
    return true;
}

rt::Inputs Diag::inputs(uint64_t frame) const { return p_->script.at(frame); }

int Diag::aspectAt(uint64_t frame) const {
    for (auto& a : p_->aspects) if (a.first == frame) return a.second;
    return -1;
}

int Diag::overlayAt(uint64_t frame) const {
    for (auto& o : p_->overlays) if (o.first == frame) return o.second;
    return -1;
}

bool Diag::windowShotAt(uint64_t frame) const {
    for (uint64_t f : p_->windowShots) if (f == frame) return true;
    return false;
}

void Diag::saveWindowShot(uint64_t frame, const std::vector<uint32_t>& argb, int w, int h) {
    if (argb.size() < size_t(w) * size_t(h)) return;
    const std::string name = "selftest-window-" + std::to_string(frame) + ".png";
    writePng(dir_ + name, argb.data(), w, h);
    shots_.push_back(name);
}

bool Diag::hasPadScript() const { return active_ && !p_->pads.empty(); }

PadState Diag::scriptedPad(uint64_t tick, double now) {
    PadState s;
    s.id = 0x5E1F;
    s.connected = true;
    for (auto& e : p_->pads) if (tick >= e.tick && tick < e.tick + e.len) s.buttons |= e.bits;
    if (s.buttons) lastPadActive_ = now;
    s.lastActive = lastPadActive_;
    return s;
}

bool Diag::tickShotAt(uint64_t tick) const {
    for (uint64_t t : p_->tickShots) if (t == tick) return true;
    return false;
}

void Diag::saveTickShot(uint64_t tick, const std::vector<uint32_t>& argb, int w, int h) {
    if (argb.size() < size_t(w) * size_t(h)) return;
    const std::string name = "selftest-tick-" + std::to_string(tick) + ".png";
    writePng(dir_ + name, argb.data(), w, h);
    shots_.push_back(name);
}

std::string Diag::usbFolder() const { return active_ && !p_->usb.empty() ? p_->usb : std::string(); }

bool Diag::onTick(uint64_t tick, double wall) {
    if (finished_) return true;
    if (!p_->ticks || tick < p_->ticks) return false;
    std::ostringstream o;
    o << "ticks=" << tick << "\n" << "wall_seconds=" << wall - (t0_ < 0 ? wall : t0_) << "\n";
    for (auto& n : notes_) o << "note " << n << "\n";
    for (auto& s : shots_) o << "file " << s << "\n";
    const std::string tmp = dir_ + "selftest-result.tmp", fin = dir_ + "selftest-result.txt";
    { std::ofstream r(tmp, std::ios::trunc); r << o.str(); }
    std::remove(fin.c_str());
    std::rename(tmp.c_str(), fin.c_str());
    finished_ = true;
    return true;
}

bool Diag::onFrame(const Game& g, const AudioOut& out, const AudioQueue& q, double wall, uint64_t rel) {
    if (finished_) return true;
    const uint64_t f = rel;
    if (t0_ < 0) { t0_ = wall; lastT_ = wall; run0_ = f; }
    else {
        const double dt = wall - lastT_;
        lastT_ = wall;
        if (f > run0_ + 600) { worst_ = std::max(worst_, dt); sum_ += dt; ++n_; } // settled frames only (not the cold start)
    }
    auto& I = *p_;
    for (uint64_t s : I.shots) if (s == f) {
        const auto& scr = g.screen();
        uint64_t h = 1469598103934665603ull;
        size_t nb = 0;
        for (uint32_t px : scr) { h = (h ^ px) * 1099511628211ull; nb += (px & 0xffffff) != 0; }
        I.taken.push_back({f, g.width(), h, nb});
        const std::string name = "selftest-frame-" + std::to_string(f) + ".png";
        writePng(dir_ + name, scr.data(), g.width(), 384);
        shots_.push_back(name);
    }
    if (f % 300 == 0) { I.widths.push_back({f, g.width()}); I.queued.push_back({f, q.queuedMs()}); }
    if (f < I.frames) return false;

    const double wallTotal = wall - t0_;
    std::ostringstream o;
    o << "frames=" << f << "\n";
    o << "wall_seconds=" << wallTotal << "\n";
    o << "fps_average=" << (wallTotal > 0 ? double(f - run0_) / wallTotal : 0) << "\n";
    if (n_) o << "settled_frame_ms_average=" << 1000.0 * sum_ / double(n_) << "\nsettled_frame_ms_worst=" << 1000.0 * worst_ << "\n";
    o << "audio_frames_played=" << out.framesPlayed() << "\naudio_peak=" << out.peak() << "\naudio_silent_buffers=" << out.silentBuffers()
      << "\naudio_silent_runs=" << out.silentRuns() << "\naudio_underruns=" << q.underruns() << "\naudio_queued_ms=" << q.queuedMs() << "\naudio_ratio=" << q.ratio() << "\n";
    for (auto& s : I.taken) o << "shot frame=" << s.frame << " width=" << s.width << " hash=" << s.hash << " nonblack=" << s.nonblack << "\n";
    for (auto& w : I.widths) o << "width frame=" << w.frame << " w=" << w.width << "\n";
    for (auto& e : I.queued) o << "queued_ms frame=" << e.first << " " << e.second << "\n";
    for (auto& n : notes_) o << "note " << n << "\n";
    const std::string tmp = dir_ + "selftest-result.tmp", fin = dir_ + "selftest-result.txt";
    { std::ofstream r(tmp, std::ios::trunc); r << o.str(); }
    std::remove(fin.c_str());
    std::rename(tmp.c_str(), fin.c_str());
    finished_ = true;
    return true;
}

} // namespace dusa
