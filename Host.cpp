#include <iostream>
#include <juce_audio_processors/juce_audio_processors.h>
using namespace juce;
struct Clock final : AudioPlayHead {
  double beat = 0;
  Optional<PositionInfo> getPosition() const override {
    PositionInfo p;
    p.setBpm(120);
    p.setPpqPosition(beat);
    p.setIsPlaying(true);
    return p;
  }
};
int main(int argc, char **argv) {
  if (argc != 2)
    return 1;
  ScopedJuceInitialiser_GUI gui;
  VST3PluginFormat format;
  OwnedArray<PluginDescription> descriptions;
  format.findAllTypesForFile(descriptions, String::fromUTF8(argv[1]));
  if (descriptions.size() != 1)
    return 2;
  Clock clock;
  String error;
  auto p =
      format.createInstanceFromDescription(*descriptions[0], 48000, 128, error);
  if (!p) {
    std::cerr << error << std::endl;
    return 3;
  }
  p->setPlayHead(&clock);
  p->prepareToPlay(48000, 128);
  if (p->getTotalNumOutputChannels() != 2)
    return 4;
  MemoryBlock state;
  p->getStateInformation(state);
  if (state.getSize() == 0)
    return 5;
  p->setStateInformation(state.getData(), int(state.getSize()));
  std::unique_ptr<AudioProcessorEditor> editor(p->createEditorIfNeeded());
  if (!editor || editor->getWidth() <= 0 || editor->getHeight() <= 0)
    return 6;
  std::cout << "VST3 editor " << editor->getWidth() << " x " << editor->getHeight() << std::endl;
  editor.reset();
  AudioBuffer<float> buffer(2, 128);
  MidiBuffer midi;
  float peak = 0;
  for (int k = 0; k < 750; k++) {
    clock.beat = k * 128 / 24000.;
    buffer.clear();
    midi.clear();
    p->processBlock(buffer, midi);
    for (int j = 0; j < 2; j++)
      for (int i = 0; i < 128; i++) {
        float value = std::abs(buffer.getSample(j, i));
        if (!std::isfinite(value) || value > 1)
          return 7;
        peak = std::max(peak, value);
      }
  }
  p->releaseResources();
  p->setPlayHead(nullptr);
  std::cout << "MUTANTE VST3, stereo peak " << peak << std::endl;
  return peak > .001f ? 0 : 8;
}
