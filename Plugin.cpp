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
  std::atomic<float> meter{0};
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
      peak = std::max(peak, std::abs(y[0]));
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
class Panel final : public AudioProcessorEditor, private Timer {
  Mutante &m;
  Slider dial[19];
  std::unique_ptr<Tree::SliderAttachment> links[19];
  int bank = 0, page = 0, selected = 8;
  float pulse = 0, angle = 0;
  Colour bg{0xff0b0c11}, pad{0xff22252e}, mint{0xffbaff53}, purple{0xffb399ff},
      ink{0xfff4f3ff};
  void timerCallback() override {
    pulse = std::max(m.meter.load(), pulse * .84f);
    angle += .043f;
    repaint();
  }
  void connect(int i, String key) {
    links[i].reset();
    links[i] = std::make_unique<Tree::SliderAttachment>(m.state, key, dial[i]);
  }
  void select(int j) {
    selected = j;
    for (int i = 0; i < 5; i++)
      connect(14 + i, id(j, i));
  }

public:
  explicit Panel(Mutante &proc) : AudioProcessorEditor(proc), m(proc) {
    setSize(1000, 704);
    for (int i = 0; i < 19; i++) {
      auto &d = dial[i];
      addAndMakeVisible(d);
      d.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
      d.setTextBoxStyle(Slider::TextBoxBelow, false, 61, 17);
      d.setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
      d.setColour(Slider::rotarySliderFillColourId, i < 7 ? mint : purple);
      d.setColour(Slider::rotarySliderOutlineColourId, pad);
      d.setColour(Slider::thumbColourId, ink);
      if (i < 14) {
        d.setBounds(20 + i * 69, 114, 66, 79);
        connect(i, knobs[i]);
      } else
        d.setBounds(184 + (i - 14) * 106, 599, 90, 82);
      d.setNumDecimalPlacesToDisplay(i == 13 || i == 18 ? 0 : 2);
    }
    select(8);
    startTimerHz(30);
  }
  void paint(Graphics &g) override {
    g.fillAll(bg);
    auto text = [&](String s, int x, int y, int w, int h, Colour c,
                    float size = 13) {
      g.setFont(Font(FontOptions(size, Font::bold)));
      g.setColour(c);
      g.drawText(s, x, y, w, h, Justification::centred);
    };
    auto box = [&](int x, int y, int w, int h, Colour c) {
      g.setColour(c);
      g.fillRoundedRectangle(float(x), float(y), float(w), float(h), 4);
    };
    text("MUTANTE", 15, 11, 197, 48, ink, 36);
    text("by Natural Waves", 21, 55, 180, 19, purple, 14);
    text("SYNTH / RHYTHM  0.4", 21, 75, 180, 14, ink.withAlpha(.65f), 9);
    for (int j = 0; j < 6; j++) {
      Path path;
      for (int k = 0; k <= 100; k++) {
        float a = float(tau * k / 100),
              radius =
                  11 + 3 * j +
                  float(wave(a * 5 / tau + angle + j * .07)) * (2 + 12 * pulse);
        float x = 274 + radius * std::cos(a), y = 45 + radius * std::sin(a);
        if (k == 0)
          path.startNewSubPath(x, y);
        else
          path.lineTo(x, y);
      }
      g.setColour((j % 2 ? purple : mint).withAlpha(.72f));
      g.strokePath(path, PathStrokeType(1.3f));
    }
    const char *ops[] = {"MUTATE B", "REWIND", "A > B", "FREEZE", "RUN"};
    for (int i = 0; i < 5; i++) {
      bool on =
          i >= 3 &&
          m.state.getRawParameterValue(i == 3 ? "freeze" : "run")->load() > 0;
      box(348 + i * 126, 24, 118, 42, on ? mint : pad);
      text(ops[i], 348 + i * 126, 24, 118, 42, on ? bg : ink);
    }
    for (int i = 0; i < 14; i++)
      text(String(knobs[i]).toUpperCase(), 20 + i * 69, 94, 66, 20, ink, 11);
    for (int i = 0; i < 6; i++) {
      bool on = i < 2 ? i == bank : i - 2 == page;
      box(21 + 80 * i, 205, 74, 27, on ? purple : pad);
      text(i < 2 ? (i ? "EDIT B" : "EDIT A")
                 : String(1 + (i - 2) * 16) + " - " + String((i - 1) * 16),
           21 + 80 * i, 205, 74, 27, on ? bg : ink);
    }
    text("M  mute     L  lock       /       MORPH   0 = A     1 = B", 552, 205,
         420, 27, purple);
    int s = m.cursor.load();
    for (int j = 0; j < 9; j++) {
      auto a = m.row(j);
      int y = 248 + 36 * j;
      box(21, y, 89, 30, selected == j ? mint : pad);
      text(names[j], 21, y, 89, 30, selected == j ? bg : ink);
      for (int t = 0; t < 2; t++) {
        bool on = m.read(j, 5 + t) > 0;
        box(115 + t * 32, y, 28, 30, on ? purple : pad);
        text(t ? "L" : "M", 115 + t * 32, y, 28, 30, on ? bg : ink);
      }
      for (int k = 0; k < 16; k++) {
        int b = 16 * page + k, x = 187 + k * 49;
        bool active = ((bank ? a.b : a.a) >> b) & 1;
        Colour c = active ? (bank ? purple : mint)
                          : (k % 4 ? pad : Colour(0xff383b46));
        box(x, y, 44, 30, b < a.length ? c : c.withAlpha(.23f));
        if (j == 8)
          text(MidiMessage::getMidiNoteName(
                   int(m.notes[b]->load() +
                       m.state.getRawParameterValue("root")->load()),
                   true, true, 3),
               x, y, 44, 24, active && b < a.length ? bg : ink, 11);
        if (s >= 0 && s % a.length == b)
          box(x, y + 24, 44, 5, Colour(0xffff7855));
      }
    }
    text(String(names[selected]).toUpperCase(), 21, 604, 150, 42, mint, 20);
    for (int i = 0; i < 5; i++)
      text(String(channel[i]).toUpperCase(), 184 + i * 106, 579, 90, 21, ink);
    box(740, 601, 110, 32, purple);
    text("DNA > A", 740, 601, 110, 32, bg);
    bool pads = m.state.getRawParameterValue("pads")->load() > 0;
    box(858, 601, 110, 32, pads ? mint : pad);
    text(pads ? "ALL PADS" : "CH 10 PADS", 858, 601, 110, 32, pads ? bg : ink);
    text("GENESIS   /   SHIFT +1     ALT -1", 710, 640, 274, 22, ink, 12);
  }
  void mouseDown(const MouseEvent &ev) override {
    int x = ev.x, y = ev.y;
    if (y >= 601 && y < 633 && x >= 740 && x < 968) {
      m.action(x < 854 ? 5 : 6);
      return;
    }
    if (y >= 24 && y < 66 && x >= 348 && x < 978) {
      int op = (x - 348) / 126;
      m.action(op);
      if (op < 3)
        bank = 1;
      return;
    }
    if (y >= 205 && y < 232 && x >= 21 && x < 501) {
      int k = (x - 21) / 80;
      if (k < 2)
        bank = k;
      else
        page = k - 2;
      return;
    }
    if (y < 248 || y >= 572)
      return;
    int j = (y - 248) / 36;
    if (x < 115) {
      select(j);
      return;
    }
    if (x < 179) {
      int t = x < 147 ? 5 : 6;
      m.put(id(j, t), 1 - m.read(j, t));
      return;
    }
    if (x < 187 || x >= 971 || m.read(j, 6) ||
        m.state.getRawParameterValue("freeze")->load())
      return;
    if (j == 8 && (ev.mods.isShiftDown() || ev.mods.isAltDown())) {
      int n = 16 * page + (x - 187) / 49;
      m.put(
          "note" + String(n),
          std::clamp(m.notes[n]->load() + (ev.mods.isShiftDown() ? 1.f : -1.f),
                     -12.f, 24.f));
      return;
    }
    int k = 7 + bank * 4 + page;
    m.put(id(j, k), float(int(m.read(j, k)) ^ (1 << ((x - 187) / 49))));
  }
};
AudioProcessorEditor *Mutante::createEditor() { return new Panel(*this); }
AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new Mutante(); }
