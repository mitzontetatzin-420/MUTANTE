#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
namespace mt {
using Bits = uint64_t;
constexpr int tracks = 9;
constexpr const char *names[] = {"Kick", "Snare", "Closed", "Open",   "Clap",
                                 "Rim",  "Tom",   "Dust",   "Genesis"};
constexpr unsigned initial[] = {0x1111, 0x1010, 0x4444, 0x4000, 0x1000,
                                0x8280, 0x0800, 0x2022, 0x48c4};
constexpr int keys[] = {36, 38, 42, 46, 39, 37, 45, 51};
constexpr double tau = 6.283185307179586;
inline double wave(double phase) { return std::sin(tau * phase); }
inline unsigned hash(unsigned x) {
  x ^= x >> 16;
  x *= 0x7feb352du;
  x ^= x >> 15;
  x *= 0x846ca68bu;
  return x ^ (x >> 16);
}
inline float unit(unsigned x) { return float(hash(x) >> 8) / 16777216.f; }
struct Row {
  Bits a = 0, b = 0;
  int length = 16;
  float gain = .7f, prob = 1, tune = .5f, decay = .5f;
  bool locked = false;
  bool hit(int k, float morph) const {
    auto mask = unit(101 + k * 11) < morph ? b : a;
    return (mask >> k) & 1;
  }
  Bits mutate(float chaos, unsigned seed) const {
    Bits result = b;
    if (!locked)
      for (int i = 0; i < length; ++i)
        if (unit(seed + i) < chaos * .32f)
          result ^= Bits(1) << i;
    return result;
  }
};
inline constexpr int phrase[] = {0, 0, 0,  7, 0, 3, 0, 10,
                                 0, 0, 12, 7, 3, 0, 0, 5};
struct Patch {
  int notes[64]{};
  Row row[tracks];
  float chaos = .25f, level = .5f, morph = 0, swing = .15f, micro = .12f,
        fm = .28f, cut = .52f, resonance = .3f, link = .4f, delay = .14f,
        drive = .22f, lfo1 = .28f, lfo2 = .24f;
  int root = 36;
  bool run = true;
  Patch() {
    for (int k = 0; k < 64; k++)
      notes[k] = phrase[k % 16];
    for (int j = 0; j < tracks; j++)
      row[j].a = row[j].b = initial[j] * 0x0001000100010001ULL;
  }
};
struct Engine {
  double sr = 48000;
  struct Voice {
    double p = 0, q = 0, r = 0, e = 0, d = 0, f = 0, last = 0, age = 0;
  };
  Voice v[tracks];
  double low = 0, band = 0, gain = 0, prevNoise = 0;
  unsigned random = 54321;
  std::vector<float> echo;
  int write = 0;
  int64_t last = -9999999;
  double due[tracks]{}, velocity[tracks]{};
  int pitch = 36;
  Patch smooth;
  void prepare(double rate) {
    *this = Engine{};
    sr = rate;
    echo.assign(size_t(sr * 2) + 1, 0);
  }
  void trigger(int j, double vel, const Patch &p, int note = 36) {
    static constexpr double duration[] = {.135, .094, .023, .16, .081,
                                          .029, .142, .012, .155};
    static constexpr double base[] = {47,  177, 4673, 5987, 960,
                                      890, 101, 1780, 0};
    auto &t = v[j];
    auto &a = p.row[j];
    t.age = 0;
    t.e = vel;
    t.d = std::exp(-1 / (sr * duration[j] * std::exp2(4 * a.decay - 2)));
    t.f = (j == 8 ? 440 * std::exp2((note - 69) / 12.) : base[j]) *
          std::exp2(2 * a.tune - 1);
    t.f = std::min(sr * .19, t.f);
    if (j != 8)
      t.p = t.q = t.r = 0;
    if (j == 2 && p.row[2].gain > 0)
      v[3].d = std::exp(-1000 / sr);
  }
  void tick(int64_t s, const Patch &p) {
    last = s;
    for (int j = 0; j < tracks; j++) {
      auto &a = p.row[j];
      int k = int((s % a.length + a.length) % a.length);
      unsigned id = unsigned(s) * 67u + j;
      velocity[j] = a.hit(k, p.morph) && unit(id + 98) < a.prob
                        ? (j == 0 ? 1. : .72 + .27 * unit(k + 31 * j + 4))
                        : 0;
      due[j] =
          s +
          (j == 0 ? 0
                  : ((s & 1) * .42 * p.swing + .18 * p.micro * unit(id + 344)));
      if (j == 8)
        pitch = p.root + p.notes[k];
    }
  }
  std::array<float, 2> sample(double step, double bpm, bool playing,
                              const Patch &p) {
    if (playing && p.run) {
      int64_t s = int64_t(std::floor(step + 1e-9));
      if (s != last)
        tick(s, p);
      for (int j = 0; j < tracks; j++)
        if (velocity[j] && step + 1e-9 >= due[j]) {
          trigger(j, velocity[j], p, pitch);
          velocity[j] = 0;
        }
    } else
      last = -9999999;
    auto slew = [this](auto &a, double b) { a += (b - a) * (120 / sr); };
    slew(gain, p.level);
    slew(smooth.cut, p.cut);
    slew(smooth.fm, p.fm);
    slew(smooth.delay, p.delay);
    slew(smooth.drive, p.drive);
    random ^= random << 13;
    random ^= random >> 17;
    random ^= random << 5;
    double n = random / 2147483648. - 1, h = n - prevNoise;
    prevNoise = n;
    double l = 0, r = 0;
    const double kick = v[0].e * std::min(1.f, p.row[0].gain / .7f);
    double mod = wave(step / 16), slow = wave(step / 48);
    for (int j = 0; j < tracks; j++) {
      auto &t = v[j];
      auto &a = smooth.row[j];
      slew(a.gain, p.row[j].gain);
      if (t.e < .00001 && std::abs(t.last) < 1e-6)
        continue;
      double e = t.e, x = 0, inc = t.f / sr;
      t.p += inc * (j == 0   ? 1 + 3.8 * std::pow(e, 8)
                    : j == 6 ? 1 + .9 * e * e
                             : 1);
      t.q += inc * (j == 8 ? 2.003 : 1.43);
      t.r += inc * (j == 8 ? .5 : 1.87);
      t.p -= std::floor(t.p);
      t.q -= std::floor(t.q);
      t.r -= std::floor(t.r);
      switch (j) {
      case 0:
        x = .78 * wave(t.p) + .07 * h * std::pow(e, 14);
        break;
      case 1:
        x = .36 * wave(t.p) + .47 * h;
        break;
      case 2:
      case 3:
        x = .17 * h + .09 * wave(t.p) * wave(t.q);
        break;
      case 4:
        x = .41 * h *
                (t.age < .033 ? (std::fmod(t.age, .011) < .005 ? 1. : .13)
                              : .53) +
            .06 * wave(t.q);
        break;
      case 5:
        x = .26 * wave(t.p) + .15 * wave(t.r);
        break;
      case 6:
        x = .41 * wave(t.p);
        break;
      case 7:
        x = .17 * h + .15 * wave(t.p + v[8].e * p.link * wave(t.q));
        break;
      case 8: {
        double index = smooth.fm * (.74 + .25 * slow * p.lfo2);
        double source = .53 * wave(t.p + index * wave(t.q)) + .28 * wave(t.r) +
                        .19 * (2 * t.p - 1);
        double hz =
            std::clamp(75 * std::exp2(5 * smooth.cut + 1.6 * p.link * kick +
                                      mod * p.lfo1 + e),
                       40., sr * .12);
        double f = 2 * std::sin(3.14159265 * hz / sr);
        low += f * band;
        band += f * (source - low - (1.35 - 1.13 * p.resonance) * band);
        x = .64 * std::tanh(low) * (1 - .66 * p.link * kick);
        break;
      }
      }
      t.age += 1 / sr;
      t.e *= t.d;
      t.last += .84 * (x * e - t.last);
      double pan = j == 0 || j >= 8 ? 0 : (j % 2 ? .19 : -.19);
      l += t.last * a.gain * (1 - pan);
      r += t.last * a.gain * (1 + pan);
    }
    int size = int(echo.size()),
        tap = int(sr * 45 / std::clamp(bpm, 30., 300.));
    double wet = echo[(write + size - tap) % size],
           other = echo[(write + size - tap * 2 / 3) % size];
    echo[write] = float(.34 * (l + r) + .39 * wet);
    write = (write + 1) % size;
    auto out = [&](double dry, double fx) {
      return float(
          .91 * gain *
          std::tanh((dry + fx * smooth.delay) * (1 + 2 * smooth.drive)));
    };
    return {out(l, wet), out(r, other)};
  }
};
} // namespace mt
