#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// A themeable, resizable plugin GUI built from a list of sections. Every
// parameter becomes a knob (float/int), a dropdown (choice) or a button
// (bool). The layout scales to any window size, so it works fullscreen and
// in macOS Split View.
struct PanelTheme
{
    juce::Colour background, foreground, lineHighlight, gutter, selection;
    juce::String fontName;
    bool codeStyle = false; // Strudel look: "// section" lines, line numbers
    juce::String title, subtitle;

    juce::Font font (float height, bool bold = false) const
    {
        return juce::Font (juce::FontOptions (fontName, height, bold ? juce::Font::bold : juce::Font::plain));
    }

    static PanelTheme bluescreen (const juce::String& title, const juce::String& subtitle);
    static PanelTheme minimalWhite (const juce::String& title, const juce::String& subtitle);
    static PanelTheme minimalBlack (const juce::String& title, const juce::String& subtitle);
};

class PanelLookAndFeel : public juce::LookAndFeel_V4
{
public:
    explicit PanelLookAndFeel (const PanelTheme&);

    void setTextHeight (float h) { textHeight = h; }

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;

    juce::Font getLabelFont (juce::Label&) override                { return theme.font (textHeight); }
    juce::Font getComboBoxFont (juce::ComboBox&) override          { return theme.font (textHeight); }
    juce::Font getPopupMenuFont() override                         { return theme.font (textHeight * 1.1f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return theme.font (textHeight); }

private:
    PanelTheme theme;
    float textHeight = 13.0f;
};

class PanelEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    enum class Kind
    {
        automatic,   // knob / dropdown / on-off toggle, picked from the parameter type
        slider,      // vertical slider instead of a knob
        clickButton, // bool parameter used as a trigger: every click flips it
        randomize    // button that sets the parameter to a random value
    };

    struct Item { juce::String paramId, caption; Kind kind = Kind::automatic; };
    struct Section { juce::String name; std::vector<Item> items; };

    // return {} to use the default text (percent for 0..1, else the number)
    using Formatter = std::function<juce::String (const juce::String& paramId, double value)>;
    using StatusText = std::function<juce::String()>;

    PanelEditor (juce::AudioProcessor&, juce::AudioProcessorValueTreeState&, const PanelTheme&,
                 const std::vector<Section>&, Formatter, StatusText, int width, int height);
    ~PanelEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Control
    {
        juce::String paramId;
        float units = 1.0f; // width in cells
        bool showsState = false;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::ComboBox> combo;
        std::unique_ptr<juce::TextButton> button;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAttachment;
    };

    struct Group
    {
        juce::String name;
        std::vector<std::unique_ptr<Control>> controls;
        juce::Rectangle<int> bounds;
    };

    std::unique_ptr<Control> makeControl (const Item&);
    int layout (int cell, bool apply); // returns the height needed
    void timerCallback() override;
    juce::String defaultText (const juce::String& paramId, double value) const;

    juce::AudioProcessorValueTreeState& apvts;
    PanelTheme theme;
    PanelLookAndFeel lookAndFeel;
    Formatter formatter;
    StatusText statusText;
    std::vector<std::unique_ptr<Group>> groups;
    juce::TextButton audioMidiButton { "audio/midi" };
    juce::TextButton onTopButton { "on top" };
    bool onTopApplied = false;

    void applyOnTop();

    int cell = 90, headerHeight = 40, gutterWidth = 30, sectionHeader = 20;
    std::vector<int> rowTops;
    juce::String lastStatus;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PanelEditor)
};
