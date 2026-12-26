#include "PanelEditor.h"

#include "WindowFloat.h"

#if JucePlugin_Build_Standalone
 #include <juce_audio_utils/juce_audio_utils.h>
 #include <juce_gui_extra/juce_gui_extra.h>
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

// Colours are written as literals: juce::Colours::* may not be initialised yet
// when these are created during static initialisation.
PanelTheme PanelTheme::bluescreen (const juce::String& title, const juce::String& subtitle)
{
    // Strudel's "bluescreen" theme
    return { juce::Colour (0xff051db5), juce::Colour (0xffffffff), juce::Colour (0x50000000),
             juce::Colour (0x668a9199), juce::Colour (0x8080cbc4), "Menlo", true, title, subtitle };
}

PanelTheme PanelTheme::minimalWhite (const juce::String& title, const juce::String& subtitle)
{
    return { juce::Colour (0xffffffff), juce::Colour (0xff000000), juce::Colour (0x0f000000),
             juce::Colour (0x66000000), juce::Colour (0x33000000), "Helvetica Neue", false, title, subtitle };
}

PanelTheme PanelTheme::minimalBlack (const juce::String& title, const juce::String& subtitle)
{
    return { juce::Colour (0xff000000), juce::Colour (0xffffffff), juce::Colour (0x17ffffff),
             juce::Colour (0x66ffffff), juce::Colour (0x4dffffff), "Helvetica Neue", false, title, subtitle };
}

//==============================================================================
PanelLookAndFeel::PanelLookAndFeel (const PanelTheme& t) : theme (t)
{
    const auto bg = t.background, fg = t.foreground;
    setColour (juce::ResizableWindow::backgroundColourId, bg);
    setColour (juce::Slider::textBoxTextColourId, fg);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0x00000000));
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0x00000000));
    setColour (juce::Slider::textBoxHighlightColourId, t.selection);
    setColour (juce::Label::textColourId, fg);
    setColour (juce::TextEditor::backgroundColourId, bg);
    setColour (juce::TextEditor::textColourId, fg);
    setColour (juce::TextEditor::highlightColourId, t.selection);
    setColour (juce::TextEditor::outlineColourId, juce::Colour (0x00000000));
    setColour (juce::TextEditor::focusedOutlineColourId, fg.withAlpha (0.5f));
    setColour (juce::CaretComponent::caretColourId, fg);
    setColour (juce::ComboBox::backgroundColourId, t.lineHighlight);
    setColour (juce::ComboBox::textColourId, fg);
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0x00000000));
    setColour (juce::ComboBox::arrowColourId, fg);
    setColour (juce::PopupMenu::backgroundColourId, bg);
    setColour (juce::PopupMenu::textColourId, fg);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, t.codeStyle ? t.lineHighlight : fg);
    setColour (juce::PopupMenu::highlightedTextColourId, t.codeStyle ? fg : bg);
    setColour (juce::TextButton::buttonColourId, t.lineHighlight);
    setColour (juce::TextButton::buttonOnColourId, t.lineHighlight);
    setColour (juce::TextButton::textColourOffId, fg);
    setColour (juce::TextButton::textColourOnId, fg);
}

void PanelLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float startAngle, float endAngle, juce::Slider&)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto lineW = juce::jmax (1.5f, radius * (theme.codeStyle ? 0.12f : 0.07f));
    const auto arcRadius = radius - lineW * 0.5f;
    const auto centre = bounds.getCentre();
    const auto angle = startAngle + pos * (endAngle - startAngle);

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
    g.setColour (theme.foreground.withAlpha (theme.codeStyle ? 0.18f : 0.12f));
    g.strokePath (track, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::butt));

    juce::Path value;
    value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, angle, true);
    g.setColour (theme.foreground);
    g.strokePath (value, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::butt));

    if (theme.codeStyle)
    {
        g.drawLine ({ centre.getPointOnCircumference (arcRadius * 0.25f, angle),
                      centre.getPointOnCircumference (arcRadius - lineW * 1.6f, angle) }, lineW * 0.8f);
    }
    else
    {
        // minimal: a small dot marks the value
        const auto dot = centre.getPointOnCircumference (arcRadius - lineW * 3.0f, angle);
        g.fillEllipse (juce::Rectangle<float> (lineW * 2.2f, lineW * 2.2f).withCentre (dot));
    }
}

void PanelLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                         juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (style != juce::Slider::LinearVertical)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, 0.0f, 0.0f, style, slider);
        return;
    }

    // minimal fader: hairline track, solid fill below the value, flat thumb
    const auto cx = (float) x + (float) w * 0.5f;
    const auto top = (float) y + 4.0f, bottom = (float) (y + h) - 4.0f;
    const auto trackW = juce::jmax (2.0f, (float) w * 0.05f);
    const auto value = juce::jlimit (top, bottom, pos);

    g.setColour (theme.foreground.withAlpha (0.15f));
    g.fillRect (juce::Rectangle<float> (cx - trackW * 0.5f, top, trackW, bottom - top));
    g.setColour (theme.foreground);
    g.fillRect (juce::Rectangle<float> (cx - trackW * 0.5f, value, trackW, bottom - value));

    const auto thumbW = juce::jmin ((float) w * 0.55f, 44.0f), thumbH = juce::jmax (4.0f, trackW * 2.0f);
    g.fillRect (juce::Rectangle<float> (thumbW, thumbH).withCentre ({ cx, value }));
}

void PanelLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto fill = theme.lineHighlight;
    if (box.isMouseOver (true))
        fill = theme.codeStyle ? juce::Colour (0x73000000) : theme.foreground.withAlpha (0.12f);
    g.setColour (fill);
    g.fillRect (0, 0, w, h);

    const auto a = juce::Rectangle<float> ((float) w - (float) h * 0.75f, (float) h * 0.38f, (float) h * 0.32f, (float) h * 0.22f);
    juce::Path arrow;
    arrow.startNewSubPath (a.getX(), a.getY());
    arrow.lineTo (a.getCentreX(), a.getBottom());
    arrow.lineTo (a.getRight(), a.getY());
    g.setColour (theme.foreground.withAlpha (0.8f));
    g.strokePath (arrow, juce::PathStrokeType (1.3f));
}

void PanelLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (4, 0, box.getWidth() - box.getHeight(), box.getHeight());
    label.setFont (getComboBoxFont (box));
}

void PanelLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    // on/off toggles show their state as a solid foreground fill
    if (b.getToggleState() && (bool) b.getProperties()["showsState"])
    {
        g.setColour (theme.foreground);
        g.fillRect (b.getLocalBounds());
        return;
    }

    auto colour = theme.lineHighlight;
    if (down)      colour = theme.foreground.withAlpha (0.25f);
    else if (over) colour = theme.codeStyle ? juce::Colour (0x73000000) : theme.foreground.withAlpha (0.12f);
    g.setColour (colour);
    g.fillRect (b.getLocalBounds());
}

//==============================================================================
PanelEditor::PanelEditor (juce::AudioProcessor& p, juce::AudioProcessorValueTreeState& state, const PanelTheme& t,
                          const std::vector<Section>& sections, Formatter fmt, StatusText status, int width, int height)
    : AudioProcessorEditor (p), apvts (state), theme (t), lookAndFeel (t),
      formatter (std::move (fmt)), statusText (std::move (status))
{
    setLookAndFeel (&lookAndFeel);

    for (const auto& section : sections)
    {
        auto group = std::make_unique<Group>();
        group->name = section.name;
        for (const auto& item : section.items)
            group->controls.push_back (makeControl (item));
        groups.push_back (std::move (group));
    }

    if (p.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
    {
        addAndMakeVisible (audioMidiButton);
        audioMidiButton.onClick = []
        {
           #if JucePlugin_Build_Standalone
            if (auto* holder = juce::StandalonePluginHolder::getInstance())
                holder->showAudioSettingsDialog();
           #endif
        };

        // "on top": float above other apps, including fullscreen Chrome
        addAndMakeVisible (onTopButton);
        onTopButton.setClickingTogglesState (true);
        onTopButton.getProperties().set ("showsState", true);
        onTopButton.setColour (juce::TextButton::textColourOnId, theme.background);
       #if JucePlugin_Build_Standalone
        if (auto* holder = juce::StandalonePluginHolder::getInstance())
            if (auto* props = holder->settings.get())
                onTopButton.setToggleState (props->getBoolValue ("floatOnTop", false), juce::dontSendNotification);
       #endif
        onTopButton.onClick = [this]
        {
           #if JucePlugin_Build_Standalone
            if (auto* holder = juce::StandalonePluginHolder::getInstance())
                if (auto* props = holder->settings.get())
                    props->setValue ("floatOnTop", onTopButton.getToggleState());
           #endif
            applyOnTop();
        };
    }

    setResizable (true, p.wrapperType != juce::AudioProcessor::wrapperType_Standalone);
    setResizeLimits (juce::jmin (620, width), 150, 4000, 2600); // short enough for a strip under Strudel
    setSize (width, height);
    startTimerHz (10);
}

PanelEditor::~PanelEditor()
{
    setLookAndFeel (nullptr);
}

juce::String PanelEditor::defaultText (const juce::String& id, double v) const
{
    if (formatter)
        if (auto text = formatter (id, v); text.isNotEmpty())
            return text;

    const auto range = apvts.getParameterRange (id);
    const auto isInt = range.interval >= 1.0f || dynamic_cast<juce::AudioParameterInt*> (apvts.getParameter (id)) != nullptr;
    if (! isInt && range.start >= 0.0f && range.end <= 1.0f)
        return juce::String (juce::roundToInt (v * 100.0)) + "%";
    if (isInt)
        return juce::String (juce::roundToInt (v));
    return juce::String (v, 2);
}

std::unique_ptr<PanelEditor::Control> PanelEditor::makeControl (const Item& item)
{
    auto c = std::make_unique<Control>();
    c->paramId = item.paramId;
    auto* param = apvts.getParameter (item.paramId);
    jassert (param != nullptr);

    if (item.kind == Kind::randomize)
    {
        c->button = std::make_unique<juce::TextButton> (item.caption);
        const auto id = item.paramId;
        c->button->onClick = [this, id]
        {
            if (auto* target = apvts.getParameter (id))
            {
                const auto range = apvts.getParameterRange (id);
                const auto value = range.snapToLegalValue (range.start + juce::Random::getSystemRandom().nextFloat() * (range.end - range.start));
                target->beginChangeGesture();
                target->setValueNotifyingHost (range.convertTo0to1 (value));
                target->endChangeGesture();
            }
        };
        addAndMakeVisible (*c->button);
        return c;
    }

    if (dynamic_cast<juce::AudioParameterBool*> (param) != nullptr)
    {
        c->button = std::make_unique<juce::TextButton> (item.caption);
        c->button->setClickingTogglesState (true);
        c->showsState = item.kind != Kind::clickButton;
        c->button->getProperties().set ("showsState", c->showsState);
        if (c->showsState)
            c->button->setColour (juce::TextButton::textColourOnId, theme.background);
        c->buttonAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, item.paramId, *c->button);
        addAndMakeVisible (*c->button);
        return c;
    }

    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param))
    {
        c->combo = std::make_unique<juce::ComboBox>();
        c->combo->addItemList (choice->choices, 1);
        c->comboAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, item.paramId, *c->combo);
        int longest = 0;
        for (const auto& s : choice->choices)
            longest = juce::jmax (longest, s.length());
        c->units = juce::jlimit (1.15f, 1.9f, 0.6f + 0.09f * (float) longest);
        addAndMakeVisible (*c->combo);
    }
    else
    {
        const auto isFader = item.kind == Kind::slider;
        c->slider = std::make_unique<juce::Slider> (isFader ? juce::Slider::LinearVertical : juce::Slider::RotaryHorizontalVerticalDrag,
                                                    juce::Slider::TextBoxBelow);
        if (isFader)
            c->units = 0.8f;
        c->slider->setTextBoxIsEditable (true);
        c->sliderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, item.paramId, *c->slider);

        const auto id = item.paramId;
        const auto range = apvts.getParameterRange (id);
        c->slider->textFromValueFunction = [this, id] (double v) { return defaultText (id, v); };
        c->slider->valueFromTextFunction = [range] (const juce::String& t)
        {
            auto v = t.getDoubleValue();
            if (t.containsIgnoreCase ("k")) v *= 1000.0;
            if (range.start >= 0.0f && range.end <= 1.0f && range.interval < 1.0f) v /= 100.0; // typed as percent
            return v;
        };
        c->slider->updateText();
        c->slider->setDoubleClickReturnValue (true, (double) range.convertFrom0to1 (apvts.getParameter (id)->getDefaultValue()));
        addAndMakeVisible (*c->slider);
    }

    c->label = std::make_unique<juce::Label> (juce::String(), item.caption);
    c->label->setJustificationType (juce::Justification::centred);
    c->label->setInterceptsMouseClicks (false, false);
    addAndMakeVisible (*c->label);
    return c;
}

int PanelEditor::layout (int c, bool apply)
{
    const auto header = juce::jlimit (30, 60, (int) ((float) c * 0.45f));
    const auto gutterW = theme.codeStyle ? juce::jmax (22, (int) ((float) c * 0.32f)) : juce::jmax (8, c / 8);
    const auto margin = juce::jmax (6, c / 10);
    const auto groupHeader = juce::jmax (18, (int) ((float) c * 0.26f));
    const auto caption = juce::jmax (14, (int) ((float) c * 0.17f));
    const auto textBox = juce::jmax (14, (int) ((float) c * 0.2f));
    const auto body = caption + c + textBox;
    const auto rowHeight = groupHeader + body + margin;
    const auto right = getWidth() - margin;

    int x = gutterW + margin, y = header + margin;
    if (apply)
        rowTops = { y };

    for (auto& gp : groups)
    {
        float units = 0.0f;
        for (auto& ctl : gp->controls)
            units += ctl->units;
        const auto w = (int) (units * (float) c) + margin;

        // a section wider than the whole window can't be placed: cells too big
        if (! apply && w > right - (gutterW + margin))
            return std::numeric_limits<int>::max() / 2;

        if (x + w > right && x > gutterW + margin)
        {
            x = gutterW + margin;
            y += rowHeight;
            if (apply)
                rowTops.push_back (y);
        }

        if (apply)
        {
            gp->bounds = { x, y, w, groupHeader + body };

            auto cx = (float) (x + margin / 2);
            const auto top = y + groupHeader;
            for (auto& ctl : gp->controls)
            {
                const auto cw = (int) (ctl->units * (float) c);
                const auto area = juce::Rectangle<int> ((int) cx, top, cw, body).reduced (2, 0);
                cx += (float) cw;

                if (ctl->label != nullptr)
                    ctl->label->setBounds (area.withHeight (caption));
                const auto rest = area.withTrimmedTop (caption);

                if (ctl->slider != nullptr)
                {
                    ctl->slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, rest.getWidth(), textBox);
                    ctl->slider->setBounds (rest);
                }
                else
                {
                    const auto h = juce::jmax (20, (int) ((float) c * 0.3f));
                    const auto box = rest.withSizeKeepingCentre (rest.getWidth() - 4, h).withY (rest.getY() + (c - h) / 2);
                    if (ctl->combo != nullptr)  ctl->combo->setBounds (box);
                    if (ctl->button != nullptr) ctl->button->setBounds (box);
                }
            }
        }

        x += w;
    }

    if (apply)
    {
        headerHeight = header;
        gutterWidth = gutterW;
        sectionHeader = groupHeader;
    }
    return y + rowHeight;
}

void PanelEditor::resized()
{
    // biggest cell size whose layout fits the window
    int best = 40;
    for (int c = 170; c >= 40; c -= 2)
        if (layout (c, false) <= getHeight())
        {
            best = c;
            break;
        }

    cell = best;
    lookAndFeel.setTextHeight (juce::jlimit (11.0f, 20.0f, (float) cell * 0.135f));
    layout (cell, true);

    const auto buttonH = juce::jmax (20, headerHeight - 16);
    const auto buttonW = juce::jmax (80, cell * 13 / 10);
    audioMidiButton.setBounds (getWidth() - 12 - buttonW, (headerHeight - buttonH) / 2, buttonW, buttonH);
    onTopButton.setBounds (audioMidiButton.getX() - 8 - buttonW * 4 / 5, (headerHeight - buttonH) / 2, buttonW * 4 / 5, buttonH);

    // fonts changed: refresh text boxes, combo text and captions
    for (auto& gp : groups)
        for (auto& ctl : gp->controls)
        {
            if (ctl->slider != nullptr) { ctl->slider->setLookAndFeel (nullptr); ctl->slider->setLookAndFeel (&lookAndFeel); }
            if (ctl->combo != nullptr)  ctl->combo->resized();
            if (ctl->label != nullptr)
            {
                ctl->label->setFont (theme.font (juce::jlimit (10.0f, 18.0f, (float) cell * 0.12f)));
                ctl->label->setColour (juce::Label::textColourId, theme.foreground.withAlpha (theme.codeStyle ? 1.0f : 0.6f));
            }
        }
    repaint();
}

void PanelEditor::applyOnTop()
{
    if (getPeer() == nullptr)
        return;
    setWindowFloatsOverFullscreen (*this, onTopButton.getToggleState());
    onTopApplied = true;
}

void PanelEditor::timerCallback()
{
    // the window only exists after construction: apply the saved "on top" once
    if (! onTopApplied && onTopButton.isVisible() && onTopButton.getToggleState())
        applyOnTop();

    if (! statusText)
        return;
    const auto status = statusText();
    if (status != lastStatus)
    {
        lastStatus = status;
        repaint (0, 0, getWidth(), headerHeight);
    }
}

void PanelEditor::paint (juce::Graphics& g)
{
    const auto fg = theme.foreground;
    g.fillAll (theme.background);

    // --- header: title, subtitle, status
    const auto titleH = (float) headerHeight * 0.5f;
    auto x = (float) (theme.codeStyle ? 12 : gutterWidth + juce::jmax (6, cell / 10));
    g.setColour (fg);
    g.setFont (theme.font (titleH, true));
    juce::GlyphArrangement titleGlyphs;
    titleGlyphs.addLineOfText (theme.font (titleH, true), theme.title, 0.0f, 0.0f);
    const auto titleW = titleGlyphs.getBoundingBox (0, -1, true).getWidth();
    g.drawText (theme.title, juce::Rectangle<float> (x, 0.0f, titleW + 4.0f, (float) headerHeight), juce::Justification::centredLeft);
    x += titleW + titleH * 0.5f;
    g.setColour (fg.withAlpha (0.55f));
    g.setFont (theme.font (titleH * 0.6f));
    g.drawText (theme.subtitle, juce::Rectangle<float> (x, 0.0f, titleH * 10.0f, (float) headerHeight), juce::Justification::centredLeft);

    if (statusText)
    {
        const auto statusRight = onTopButton.isVisible() ? onTopButton.getX() - 14 : getWidth() - 14;
        g.setColour (fg.withAlpha (0.8f));
        g.setFont (theme.font (titleH * 0.62f));
        g.drawText (lastStatus.isEmpty() ? statusText() : lastStatus,
                    juce::Rectangle<int> (statusRight - 320, 0, 320, headerHeight), juce::Justification::centredRight);
    }

    g.setColour (theme.codeStyle ? theme.lineHighlight : fg.withAlpha (0.12f));
    g.fillRect (0, headerHeight - 1, getWidth(), 1);

    // --- section lines
    const auto lineFont = theme.font (juce::jlimit (11.0f, 18.0f, (float) cell * 0.13f));
    if (theme.codeStyle)
    {
        for (size_t r = 0; r < rowTops.size(); ++r)
        {
            g.setColour (theme.lineHighlight);
            g.fillRect (0, rowTops[r], getWidth(), sectionHeader);
            g.setColour (theme.gutter);
            g.setFont (lineFont);
            g.drawText (juce::String ((int) r + 1), juce::Rectangle<int> (0, rowTops[r], gutterWidth, sectionHeader),
                        juce::Justification::centredRight);
        }
    }

    for (auto& gp : groups)
    {
        const auto headerArea = gp->bounds.withHeight (sectionHeader);
        if (theme.codeStyle)
        {
            g.setColour (fg.withAlpha (0.55f));
            g.setFont (lineFont);
            g.drawText ("// " + gp->name, headerArea.withTrimmedLeft (6), juce::Justification::centredLeft);
        }
        else
        {
            // minimal: section name over a hairline
            g.setColour (fg);
            g.setFont (theme.font (lineFont.getHeight(), true));
            g.drawText (gp->name, headerArea.withTrimmedLeft (4), juce::Justification::centredLeft);
            g.setColour (fg.withAlpha (0.15f));
            g.fillRect (headerArea.getX() + 4, headerArea.getBottom() - 1, headerArea.getWidth() - 12, 1);
        }
    }
}
