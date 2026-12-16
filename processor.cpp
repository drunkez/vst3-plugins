#include <juce_audio_processors/juce_audio_processors.h>
#include "engine.hpp"

using U = uint32_t;
using ID = const char*;

// One atomic value per parameter is shared by the host, editor and DSP.
class AQParameter final : public juce::AudioProcessorParameterWithID {
    const Spec& scale;
    atomic<double>& value;

    static juce::String title(int index) {
        auto prefix = index < HP ? "Band " + juce::String(1 + index / Stride) + " "
                                 : juce::String();
        return prefix + spec(index).name;
    }

public:
    AQParameter(int index, atomic<double>& storage)
        : AudioProcessorParameterWithID(juce::ParameterID{"aq" + juce::String(index), 1},
                                        title(index)),
          scale(spec(index)), value(storage) {}

    float getValue() const override { return float(value.load()); }
    float getDefaultValue() const override { return float(scale.norm(scale.initial)); }
    void setValue(float x) override {
        if (!isfinite(x)) return;
        double v = clamp(double(x), 0., 1.);
        value = scale.steps ? scale.norm(scale.plain(v)) : v;
    }
    int getNumSteps() const override {
        return scale.steps ? scale.steps + 1 : juce::AudioProcessor::getDefaultNumParameterSteps();
    }
    bool isDiscrete() const override { return scale.steps > 0; }
    bool isBoolean() const override { return scale.steps == 1; }
    juce::String getText(float v, int maximum) const override {
        char result[64];
        scale.format(clamp(double(v), 0., 1.), result);
        juce::String text(result);
        return maximum > 0 ? text.substring(0, maximum) : text;
    }
    float getValueForText(const juce::String& text) const override {
        if (scale.steps) {
            for (int j = 0; j <= scale.steps; ++j)
                if (text.trim().equalsIgnoreCase(scale.labels[j]))
                    return float(scale.norm(j));
            return getValue();
        }
        return float(scale.norm(text.getDoubleValue()));
    }
};

struct Plugin : Engine {
    array<AQParameter*, Count> controls{}; // Owned by AudioProcessor.
    double get(int i) const { return params[i].load(); }
    void begin(int i) { controls[i]->beginChangeGesture(); }
    void change(int i, double v) { controls[i]->setValueNotifyingHost(float(clamp(v, 0., 1.))); }
    void end(int i) { controls[i]->endChangeGesture(); }
};

#include "juce_canvas.hpp"
#include "panel.hpp"

class Editor final : public juce::AudioProcessorEditor, private juce::Timer {
    Panel ui;
    void timerCallback() override { repaint(); }

public:
    Editor(juce::AudioProcessor& owner, Plugin& plugin)
        : AudioProcessorEditor(owner), ui(plugin) {
        setOpaque(true);
        setSize(W, H);
        startTimerHz(30);
    }
    ~Editor() override { stopTimer(); ui.finish(); }

    void paint(juce::Graphics& graphics) override {
        ui.g = &graphics;
        ui.draw();
        ui.g = nullptr;
    }
    void mouseDown(const juce::MouseEvent& e) override {
        ui.press(e.x, e.y, e.mods.isPopupMenu() ? 3 : 1);
        repaint();
    }
    void mouseDrag(const juce::MouseEvent& e) override { ui.move(e.x, e.y); repaint(); }
    void mouseUp(const juce::MouseEvent&) override { ui.finish(); }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override {
        if (w.deltaY != 0 && !e.mods.isAnyMouseButtonDown())
            ui.press(e.x, e.y, w.deltaY > 0 ? 4 : 5);
        repaint();
    }
};

class Processor final : public juce::AudioProcessor {
    Plugin plugin;
    using Set = juce::AudioChannelSet;

public:
    Processor() : AudioProcessor(BusesProperties()
        .withInput("Input", Set::stereo(), true)
        .withInput("Sidechain", Set::stereo(), false)
        .withOutput("Output", Set::stereo(), true)) {
        for (int i = 0; i < Count; ++i) {
            plugin.controls[i] = new AQParameter(i, plugin.params[i]);
            addParameter(plugin.controls[i]);
        }
    }

    bool isBusesLayoutSupported(const BusesLayout& layout) const override {
        if (layout.inputBuses.size() != 2 || layout.outputBuses.size() != 1) return false;
        auto allowed = [](const Set& s) { return s == Set::mono() || s == Set::stereo(); };
        auto main = layout.getMainInputChannelSet();
        auto key = layout.getChannelSet(true, 1);
        return allowed(main) && main == layout.getMainOutputChannelSet()
               && (key.isDisabled() || allowed(key));
    }

    void prepareToPlay(double sr, int) override { plugin.rate = sr; plugin.reset(); }
    void releaseResources() override {}
    void reset() override { plugin.reset(); }
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override {
        juce::ScopedNoDenormals noDenormals;
        int n = buffer.getNumSamples();
        if (n == 0) return;
        auto main = getBusBuffer(buffer, false, 0);
        int keys = getChannelCountOfBus(true, 1);
        // Input and output have the same layout. The aux bus follows the main input.
        auto channels = main.getNumChannels();
        if (channels < 1 || channels > 2) return;
        auto key = keys && buffer.getNumChannels() >= channels + keys
                 ? buffer.getArrayOfReadPointers() + channels : nullptr;
        plugin.render(main.getArrayOfReadPointers(), main.getArrayOfWritePointers(),
                      key, channels, keys, n);
    }

    juce::AudioProcessorParameter* getBypassParameter() const override {
        return plugin.controls[Bypass];
    }
    void getStateInformation(juce::MemoryBlock& data) override {
        juce::MemoryOutputStream stream(data, false);
        stream.writeInt(0x31415144);
        for (int i = 0; i < Count; ++i) stream.writeDouble(plugin.get(i));
    }
    void setStateInformation(const void* data, int bytes) override {
        if (!data || bytes != int(4 + Count * sizeof(double))) return;
        juce::MemoryInputStream stream(data, size_t(bytes), false);
        if (stream.readInt() != 0x31415144) return;
        Values state;
        for (auto& v : state) {
            v = stream.readDouble();
            if (!isfinite(v) || v < 0 || v > 1) return;
        }
        for (int i = 0; i < Count; ++i)
            plugin.controls[i]->setValueNotifyingHost(float(state[i]));
    }

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override { return new Editor(*this, plugin); }
    const juce::String getName() const override { return "Dynamic AQ"; }
    double getTailLengthSeconds() const override { return 2.; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
