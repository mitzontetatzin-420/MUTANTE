#include "Engine.h"
#include <juce_audio_processors/juce_audio_processors.h>
using namespace juce;
using namespace mt;
using Tree = AudioProcessorValueTreeState;
constexpr const char *knobs[] = {
    "chaos", "level", "morph", "swing", "micro", "fm",   "cutoff", "resonance",
    "link",  "delay", "drive", "lfo1",  "lfo2",  "root", "run",    "freeze"};
constexpr const char *channel[] = {"gain",   "chance", "tune", "decay",
                                   "length", "mute",   "lock"};
String id(int j, int k) {
  return "r" + String(j) + "_" +
         (k < 7 ? String(channel[k]) : "bits" + String(k - 7));
}
class Mutante final : public AudioProcessor, private Timer {
  static Tree::ParameterLayout layout() {
    Tree::ParameterLayout l;
    auto add = [&](String key, String title, float lo, float hi, float def,
                   float interval) {
      l.add(std::make_unique<AudioParameterFloat>(
          ParameterID(key, 1), title,
          NormalisableRange<float>(lo, hi, interval), def));
    };
    float init[] = {.25f, .5f,  0,    .15f, .12f, .28f, .52f, .3f,
                    .4f,  .14f, .22f, .28f, .24f, 36,   1,    0};
    for (int i = 0; i < 16; i++)
      add(knobs[i], String(knobs[i]).toUpperCase(), i == 13 ? 24 : 0,
          i == 13 ? 60 : 1, init[i], i >= 13 ? 1 : 0);
    for (int j = 0; j < 9; j++)
      for (int k = 0; k < 15; k++) {
        float defaults[] = {.7f, 1, .5f, .5f, 16, 0, float(j == 0)};
        add(id(j, k),
            String(names[j]) + " " +
                (k < 7
                     ? String(channel[k])
                     : String(k < 11 ? "A " : "B ") + String((k - 7) % 4 + 1)),
            k == 4 ? 1 : 0,
            k == 4   ? 64
            : k >= 7 ? 65535
                     : 1,
            k < 7 ? defaults[k] : initial[j], k >= 4 ? 1 : 0);
      }
    add("pads", "Drum pads", 0, 1, 0, 1);
    for (int k = 0; k < 64; k++)
      add("note" + String(k), "Genesis pitch " + String(k + 1), -12, 24,
          phrase[k % 16], 1);
    return l;
  }
  Engine engine;
  std::atomic<float> *pads = nullptr;
  std::atomic<float> *raw[151]{};
  std::atomic<unsigned> commands{0};
  std::atomic<bool> editing{false};
  Patch patch;
  Bits history[9]{};
  std::atomic<bool> undo{false};
  unsigned seed = 123;
  void timerCallback() override {
    auto c = commands.exchange(0);
    for (int i = 0; i < 5; i++)
      if (c & (1u << i))
        action(i);
  }

public:
  Tree state;
  std::atomic<float> *notes[64]{};
  std::atomic<int> cursor{-1};
  std::atomic<float> meter{0}, hostBpm{120};
  std::atomic<bool> hostPlaying{false};
  std::atomic<unsigned> variation{1};
  Mutante()
      : AudioProcessor(BusesProperties().withOutput(
            "Stereo", AudioChannelSet::stereo(), true)),
        state(*this, nullptr, "STATE", layout()) {
    for (int i = 0; i < 16; i++)
      raw[i] = state.getRawParameterValue(knobs[i]);
    for (int j = 0; j < 9; j++)
      for (int k = 0; k < 15; k++)
        raw[16 + j * 15 + k] = state.getRawParameterValue(id(j, k));
    pads = state.getRawParameterValue("pads");
    for (int k = 0; k < 64; k++)
      notes[k] = state.getRawParameterValue("note" + String(k));
    startTimerHz(50);
  }
  ~Mutante() override { stopTimer(); }
  float read(int j, int k) const { return raw[16 + j * 15 + k]->load(); }
  void put(String key, float value) {
    auto *p = state.getParameter(key);
    p->beginChangeGesture();
    p->setValueNotifyingHost(p->convertTo0to1(value));
    p->endChangeGesture();
  }
  Row row(int j) const {
    Row a;
    a.gain = read(j, 5) ? 0 : read(j, 0);
    a.prob = read(j, 1);
    a.tune = read(j, 2);
    a.decay = read(j, 3);
    a.length = std::clamp(int(read(j, 4)), 1, 64);
    a.locked = read(j, 6) > 0;
    for (int k = 0; k < 4; k++) {
      a.a |= Bits(read(j, 7 + k)) << (16 * k);
      a.b |= Bits(read(j, 11 + k)) << (16 * k);
    }
    return a;
  }
  void action(int op) {
    if (op == 6) {
      put("pads", 1 - pads->load());
      return;
    }
    if (op == 5) {
      if (raw[15]->load())
        return;
      editing = true;
      float blend = raw[2]->load();
      for (int j = 0; j < 9; ++j) {
        auto a = row(j);
        if (a.locked)
          continue;
        Bits capture = 0;
        for (int k = 0; k < 64; k++)
          if (a.hit(k, blend))
            capture |= Bits(1) << k;
        for (int k = 0; k < 4; k++)
          put(id(j, 7 + k), float((capture >> (16 * k)) & 65535));
      }
      editing = false;
      return;
    }
    if (op == 3 || op == 4) {
      int i = op == 3 ? 15 : 14;
      put(knobs[i], 1 - raw[i]->load());
      return;
    }
    if ((op == 0 && raw[0]->load() == 0) || raw[15]->load() ||
        (op == 1 && !undo))
      return;
    editing = true;
    for (int j = 0; j < 9; j++) {
      auto a = row(j);
      Bits next = op == 0   ? a.mutate(raw[0]->load(), hash(++seed))
                  : op == 1 ? history[j]
                            : a.a;
      history[j] = a.b;
      if (a.locked)
        continue;
      for (int k = 0; k < 4; k++)
        put(id(j, 11 + k), float((next >> (16 * k)) & 65535));
    }
    if (op == 0 && raw[2]->load() == 0)
      put("morph", 1);
    undo = true;
    if(op==0)variation.fetch_add(1, std::memory_order_relaxed);
    editing = false;
  }
  const String getName() const override { return "MUTANTE"; }
  bool acceptsMidi() const override { return true; }
  bool producesMidi() const override { return false; }
  double getTailLengthSeconds() const override { return 16; }
  int getNumPrograms() override { return 1; }
  int getCurrentProgram() override { return 0; }
  void setCurrentProgram(int) override {}
  const String getProgramName(int) override { return {}; }
  void changeProgramName(int, const String &) override {}
  bool isBusesLayoutSupported(const BusesLayout &b) const override {
    return b.getMainOutputChannelSet() == AudioChannelSet::stereo();
  }
  void prepareToPlay(double sr, int) override { engine.prepare(sr); }
  void releaseResources() override {}
  void processBlock(AudioBuffer<float> &b, MidiBuffer &midi) override {
    ScopedNoDenormals safe;
    auto *ph = getPlayHead();
    auto pos = ph ? ph->getPosition() : Optional<AudioPlayHead::PositionInfo>{};
    bool play = pos && pos->getIsPlaying() && pos->getPpqPosition().hasValue();
    double beat = pos ? pos->getPpqPosition().orFallback(0.) : 0;
    double bpm = pos ? pos->getBpm().orFallback(120.) : 120;
    if (!std::isfinite(bpm) || bpm <= 0)
      bpm = 120;
    if (!std::isfinite(beat) || std::abs(beat) > 1e12) {
      beat = 0;
      play = false;
    }
    hostBpm.store(float(bpm), std::memory_order_relaxed);
    hostPlaying.store(play, std::memory_order_relaxed);
    auto &p = patch;
    float *dest[] = {&p.chaos, &p.level, &p.morph,     &p.swing, &p.micro,
                     &p.fm,    &p.cut,   &p.resonance, &p.link,  &p.delay,
                     &p.drive, &p.lfo1,  &p.lfo2};
    for (int i = 0; i < 13; i++)
      *dest[i] = raw[i]->load();
    for (int k = 0; k < 64; k++)
      p.notes[k] = int(notes[k]->load());
    p.root = int(raw[13]->load());
    p.run = raw[14]->load() > 0;
    if (!editing.load())
      for (int j = 0; j < 9; j++)
        p.row[j] = row(j);
    auto it = midi.cbegin();
    float peak = 0;
    auto *left = b.getWritePointer(0);
    auto *right = b.getWritePointer(1);
    for (int i = 0; i < b.getNumSamples(); i++) {
      while (it != midi.cend() && (*it).samplePosition <= i) {
        auto m = *it;
        ++it;
        if (m.numBytes != 3 || (m.data[0] & 240) != 144 || !m.data[2])
          continue;
        int key = m.data[1];
        if (key >= 24 && key <= 28) {
          commands.fetch_or(1u << (key - 24));
          continue;
        }
        int j = 0;
        if ((m.data[0] & 15) != 9 && !pads->load())
          j = 8;
        else
          while (j < 8 && keys[j] != key)
            ++j;
        engine.trigger(j, m.data[2] / 127., p, key);
      }
      auto y =
          engine.sample(4 * beat + i * bpm / (15 * engine.sr), bpm, play, p);
      left[i] = y[0];
      right[i] = y[1];
      peak = std::max(peak, std::max(std::abs(y[0]), std::abs(y[1])));
    }
    midi.clear();
    meter = peak;
    cursor = play && p.run ? int(engine.last % 2147483647) : -1;
  }
  bool hasEditor() const override { return true; }
  AudioProcessorEditor *createEditor() override;
  void getStateInformation(MemoryBlock &d) override {
    if (auto x = state.copyState().createXml())
      copyXmlToBinary(*x, d);
  }
  void setStateInformation(const void *d, int n) override {
    if (auto x = getXmlFromBinary(d, n))
      if (x->hasTagName(state.state.getType())) {
        undo = false;
        state.replaceState(ValueTree::fromXml(*x));
      }
  }
};
#include "PremiumPanel.h"
AudioProcessorEditor *Mutante::createEditor() { return new Panel(*this); }
AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new Mutante(); }
