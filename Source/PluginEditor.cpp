#include "PluginEditor.h"

using namespace juce;

static const char* knobBase[5]   = { "vol", "pan", "tune", "decay", "tone" };
static const char* knobTitle[5]  = { "VOL", "PAN", "TUNE", "DECAY", "TONE" };
static const char* globalId[3]   = { "master", "vcurve", "human" };
static const char* globalTitle[3] = { "MASTER", "VELOC.", "HUMANIZE" };

void CristianKnobLAF::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, Slider&)
{
    auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.f);
    const auto c = r.getCentre();
    const float rad = jmin (r.getWidth(), r.getHeight()) * 0.5f;

    g.setColour (Colours::black.withAlpha (0.6f));
    g.fillEllipse (c.x - rad - 2, c.y - rad, 2 * rad + 4, 2 * rad + 4);

    g.setGradientFill (ColourGradient (Colour (0xffb9bcc0), c.x, c.y - rad, Colour (0xff2a2b2d), c.x, c.y + rad, false));
    g.fillEllipse (c.x - rad, c.y - rad, 2 * rad, 2 * rad);

    g.setGradientFill (ColourGradient (Colour (0xff4a4c50), c.x, c.y - rad * 0.7f, Colour (0xff17181a), c.x, c.y + rad * 0.8f, false));
    g.fillEllipse (c.x - rad * 0.78f, c.y - rad * 0.78f, rad * 1.56f, rad * 1.56f);

    const float a = startAngle + pos * (endAngle - startAngle);
    Path p;
    p.addRoundedRectangle (-2.2f, -rad * 0.74f, 4.4f, rad * 0.42f, 1.8f);
    g.setColour (Colour (0xffff8a1f));
    g.fillPath (p, AffineTransform::rotation (a).translated (c.x, c.y));
}

//==============================================================================
CristianPercusAudioProcessorEditor::CristianPercusAudioProcessorEditor (CristianPercusAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    auto setup = [this] (Slider& s)
    {
        s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (Slider::TextBoxBelow, false, 80, 16);
        s.setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
        s.setLookAndFeel (&laf);
        s.setColour (Slider::textBoxTextColourId, Colours::white);
        s.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        addAndMakeVisible (s);
    };
    for (auto& k : knobs)   setup (k);
    for (auto& k : globals) setup (k);

    for (int i = 0; i < 3; ++i)
        gatt[i] = std::make_unique<Att> (proc.apvts, globalId[i], globals[i]);

    selectVoice (0);

    addAndMakeVisible (loadButton);
    loadButton.onClick = [this]
    {
        chooser = std::make_unique<FileChooser> (String::fromUTF8 ("Elige la carpeta de muestras"),
                                                 File::getSpecialLocation (File::userMusicDirectory));
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories,
                              [this] (const FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f.isDirectory())
            {
                const int n = proc.loadSamplesFromFolder (f);
                status.setText (n > 0 ? String (n) + " muestras cargadas"
                                      : String::fromUTF8 ("Sin muestras: usando sonido sintético"),
                                dontSendNotification);
            }
        });
    };

    status.setColour (Label::textColourId, Colours::white.withAlpha (0.85f));
    status.setFont (Font (FontOptions (13.f)));
    status.setText (proc.getSamplesLoaded() > 0 ? String (proc.getSamplesLoaded()) + " muestras cargadas"
                                                : String::fromUTF8 ("Sonido sintético (sin muestras)"),
                    dontSendNotification);
    addAndMakeVisible (status);

    setSize (900, 540);
    startTimerHz (30);
}

CristianPercusAudioProcessorEditor::~CristianPercusAudioProcessorEditor()
{
    for (auto& k : knobs)   k.setLookAndFeel (nullptr);
    for (auto& k : globals) k.setLookAndFeel (nullptr);
}

void CristianPercusAudioProcessorEditor::selectVoice (int v)
{
    selected = v;
    for (int i = 0; i < 5; ++i)
    {
        att[i].reset();
        att[i] = std::make_unique<Att> (proc.apvts, cp::paramId (knobBase[i], v), knobs[i]);
    }
    repaint();
}

void CristianPercusAudioProcessorEditor::timerCallback()
{
    for (int i = 0; i < cp::numVoices; ++i)
    {
        const float v = proc.hitLevel[i].exchange (0.f);
        flash[i] = jmax (flash[i] * 0.82f, v);
    }
    repaint (Rectangle<int> (0, 100, 590, 400));
}

void CristianPercusAudioProcessorEditor::mouseDown (const MouseEvent& e)
{
    for (int i = 0; i < cp::numVoices; ++i)
    {
        if (padBounds[i].contains (e.position))
        {
            // Centro del parche = golpe fuerte, borde = golpe suave
            const auto c = padBounds[i].getCentre();
            const float d = jlimit (0.f, 1.f, e.position.getDistanceFrom (c) / (padBounds[i].getWidth() * 0.5f));
            proc.triggerFromUI (i, (int) jmap (d, 0.f, 1.f, 127.f, 35.f));
            selectVoice (i);
            return;
        }
    }
}

//==============================================================================
void CristianPercusAudioProcessorEditor::resized()
{
    for (int i = 0; i < cp::numVoices; ++i)
    {
        const int col = i % 4, row = i / 4;
        padBounds[i] = Rectangle<float> (20.f + col * 140.f, 108.f + row * 128.f, 140.f, 128.f)
                           .withTrimmedBottom (22.f).reduced (8.f);
    }
    for (int k = 0; k < 5; ++k)
        knobs[k].setBounds (610 + (k % 3) * 90, (k / 3 == 0 ? 164 : 278), 80, 95);
    for (int k = 0; k < 3; ++k)
        globals[k].setBounds (610 + k * 90, 396, 80, 95);

    loadButton.setBounds (20, 508, 170, 26);
    status.setBounds (200, 508, 380, 26);
}

void CristianPercusAudioProcessorEditor::paint (Graphics& g)
{
    const auto W = (float) getWidth(), H = (float) getHeight();

    // Fieltro verde
    g.setGradientFill (ColourGradient (Colour (0xff437332), W * 0.35f, H * 0.5f, Colour (0xff122210), 0.f, 0.f, true));
    g.fillAll();

    // Cabecera metálica
    g.setGradientFill (ColourGradient (Colour (0xff8a8d92), 0.f, 0.f, Colour (0xff1a1b1d), 0.f, 92.f, false));
    g.fillRect (0.f, 0.f, W, 92.f);
    g.setColour (Colours::black.withAlpha (0.6f));
    g.drawLine (0.f, 92.f, W, 92.f, 2.f);

    g.setFont (Font (FontOptions (50.f, Font::bold | Font::italic)));
    g.setColour (Colours::black.withAlpha (0.7f));
    g.drawText ("CristianPercus", 304, 12, 340, 56, Justification::centred);
    g.setColour (Colours::white);
    g.drawText ("CristianPercus", 300, 8, 340, 56, Justification::centred);

    g.setColour (Colour (0xff2f5f95));
    g.fillRoundedRectangle (360.f, 62.f, 220.f, 22.f, 11.f);
    g.setColour (Colours::white);
    g.setFont (Font (FontOptions (14.f, Font::bold)));
    g.drawText ("LATIN PERCUSSION", 360, 62, 220, 22, Justification::centred);

    // Madera naranja bajo la cabecera y barra inferior
    auto wood = [&] (float y, float h)
    {
        g.setGradientFill (ColourGradient (Colour (0xffc9741f), 0.f, y, Colour (0xff6a3210), 0.f, y + h, false));
        g.fillRect (0.f, y, W, h);
    };
    wood (92.f, 10.f);
    wood (500.f, 40.f);

    // Pads
    for (int i = 0; i < cp::numVoices; ++i)
    {
        const auto b = padBounds[i];
        const auto c = b.getCentre();

        if (i < 2) // cajón
        {
            g.setGradientFill (ColourGradient (Colour (0xffdcab66), b.getX(), b.getY(), Colour (0xff7e4b20), b.getRight(), b.getBottom(), false));
            g.fillRoundedRectangle (b.reduced (6.f), 8.f);
            g.setColour (Colour (0xff3a2410));
            g.drawRoundedRectangle (b.reduced (6.f), 8.f, 2.f);
            g.setColour (Colour (0xff2a1a0c).withAlpha (0.85f));
            g.fillRoundedRectangle (b.reduced (b.getWidth() * 0.22f, b.getHeight() * 0.18f), 5.f);
            if (i == 0) { g.setColour (Colours::black); g.fillEllipse (c.x - 9, c.y + b.getHeight() * 0.18f, 18, 18); }
        }
        else if (i < 8) // conga / bongó
        {
            const float s = (i >= 6 ? 0.82f : 1.f);
            const auto r = Rectangle<float> (b.getWidth() * s, b.getWidth() * s).withCentre (c);
            g.setGradientFill (ColourGradient (Colour (0xffe0953a), r.getX(), r.getY(), Colour (0xff6d3811), r.getRight(), r.getBottom(), false));
            g.fillEllipse (r);
            g.setGradientFill (ColourGradient (Colour (0xfffbf3df), c.x, c.y, Colour (0xffc9b68f), r.getRight(), r.getBottom(), true));
            g.fillEllipse (r.reduced (r.getWidth() * 0.13f));
        }
        else // percusión menor
        {
            const auto r = Rectangle<float> (b.getWidth() * 0.62f, b.getWidth() * 0.62f).withCentre (c);
            g.setGradientFill (ColourGradient (Colour (0xff8d9096), r.getX(), r.getY(), Colour (0xff1c1d1f), r.getRight(), r.getBottom(), false));
            g.fillEllipse (r);
            g.setColour (Colour (0xff0d0d0e));
            g.drawEllipse (r, 2.f);
        }

        if (flash[i] > 0.02f)
        {
            g.setColour (Colour (0xffffa030).withAlpha (jmin (1.f, flash[i])));
            g.drawRoundedRectangle (b, 14.f, 4.f);
        }
        if (i == selected)
        {
            g.setColour (Colours::white.withAlpha (0.85f));
            g.drawRoundedRectangle (b.expanded (2.f), 14.f, 2.f);
        }

        g.setColour (Colours::white.withAlpha (0.92f));
        g.setFont (Font (FontOptions (13.f, Font::bold)));
        g.drawText (String::fromUTF8 (cp::voiceInfo[i].name),
                    Rectangle<float> (b.getX(), b.getBottom() + 4.f, b.getWidth(), 18.f), Justification::centred);
    }

    // Panel derecho
    g.setColour (Colour (0xdd0f1011));
    g.fillRoundedRectangle (596.f, 108.f, 290.f, 388.f, 10.f);
    g.setColour (Colour (0xffff8a1f));
    g.setFont (Font (FontOptions (20.f, Font::bold)));
    g.drawText (String::fromUTF8 (cp::voiceInfo[selected].name), 606, 114, 270, 28, Justification::centredLeft);

    g.setColour (Colours::white.withAlpha (0.8f));
    g.setFont (Font (FontOptions (12.f, Font::bold)));
    for (int k = 0; k < 5; ++k)
        g.drawText (knobTitle[k], 610 + (k % 3) * 90, (k / 3 == 0 ? 148 : 262), 80, 16, Justification::centred);

    g.setColour (Colour (0xff6cb4ff));
    for (int k = 0; k < 3; ++k)
        g.drawText (globalTitle[k], 610 + k * 90, 380, 80, 16, Justification::centred);
}
