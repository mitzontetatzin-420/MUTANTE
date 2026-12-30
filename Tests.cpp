#include "Engine.h"
#include <cassert>
#include <iostream>
using namespace mt;
int main() {
  Patch p;
  {
    Engine e;
    e.prepare(48000);
    Patch q;
    q.row[8].length = 64;
    q.notes[63] = -12;
    e.tick(-1, q);
    assert(e.pitch == 24);
    q.notes[63] = 24;
    e.tick(63, q);
    assert(e.pitch == 60);
    for (int size : {64, 128, 256, 511}) {
      e.prepare(48000);
      int hits = 0;
      int64_t prev = -1;
      for (int b = 0; b < 96000; b += size)
        for (int i = 0; i < size && b + i < 96000; i++) {
          e.sample(b / 6000. + i / 6000., 120, true, p);
          if (e.last != prev) {
            ++hits;
            prev = e.last;
          }
        }
      assert(hits == 16);
    }
  }
  auto a = p.row[0];
  assert(a.mutate(0, 5) == a.b);
  a.locked = true;
  assert(a.mutate(1, 99) == a.b);
  a.a = 0;
  a.b = ~Bits(0);
  for (int k = 0; k < 64; k++) {
    assert(!a.hit(k, 0));
    assert(a.hit(k, 1));
  }
  for (int rate : {44100, 48000, 96000}) {
    Engine e;
    e.prepare(rate);
    for (int j = 0; j < 9; j++) {
      e.prepare(rate);
      e.trigger(j, 1, p);
      double energy = 0;
      for (int i = 0; i < rate / 5; i++) {
        auto x = e.sample(0, 123, false, p);
        energy += x[0] * x[0];
      }
      assert(energy > 0.001);
    }
    e.prepare(rate);
    Patch stress;
    stress.level = stress.delay = stress.drive = stress.fm = stress.cut =
        stress.resonance = stress.link = 1;
    for (int j = 0; j < 9; j++) {
      auto &r = stress.row[j];
      r.length = j == 0 ? 64 : 2 * j + 1;
      r.a = r.b = ~Bits(0);
      r.gain = r.decay = 1;
    }
    double peak = 0, step = 0;
    for (int i = 0; i < rate * 8; i++) {
      double tempo = i < rate * 2 ? 123 : i < rate * 5 ? 190 : 60;
      if (i == rate * 4)
        step = -4;
      auto y = e.sample(step, tempo, true, stress);
      step += tempo / (15 * rate);
      for (auto f : y) {
        assert(std::isfinite(f) && std::abs(f) < .911);
        peak = std::max(peak, double(std::abs(f)));
      }
    }
    assert(peak > .25);
    std::cout << rate << " Hz, 9 voices, stress peak " << peak << " OK\n";
    e.prepare(rate);
    Engine clone;
    clone.prepare(rate);
    for (int i = 0; i < rate * 2; i++) {
      auto x = e.sample(i * 8. / rate, 120, true, p);
      assert(x == clone.sample(i * 8. / rate, 120, true, p));
    }
    assert(e.last == 15);
    p.run = false;
    e.prepare(rate);
    for (int i = 0; i < rate; i++)
      assert(e.sample(i * 8. / rate, 120, true, p)[0] == 0);
    p.run = true;
  }
}
