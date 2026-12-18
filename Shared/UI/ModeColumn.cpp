#include "ModeColumn.h"
#include "Motifs.h"

namespace lrc::ui
{
    ModeColumn::Key::Key (ModeColumn& o, int i, const juce::String& name)
        : juce::Button (name), owner (o), index (i)
    {
        setTitle (name);
        setTooltip (name);
        setWantsKeyboardFocus (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        onClick = [this] { owner.select (index); };
    }

    void ModeColumn::Key::paintButton (juce::Graphics& g, bool highlighted, bool down)
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = owner.selected == index;
        if (on)
        {
            g.setColour (theme::surfaceRaised);
            g.fillRoundedRectangle (r, theme::radius + 2.0f);
            g.setColour (theme::textPrimary);   // (espresso by day; light at night)
            g.drawRoundedRectangle (r.reduced (0.75f), theme::radius + 2.0f, 1.5f);
        }
        else if (highlighted)
        {
            g.setColour (theme::surfaceRaised.withAlpha (0.6f));
            g.fillRoundedRectangle (r, theme::radius + 2.0f);
        }
        if (hasKeyboardFocus (false))
        {
            g.setColour (theme::espresso.withAlpha (0.6f));
            g.drawRoundedRectangle (r.reduced (2.5f), theme::radius, 1.0f);
        }
        const float alpha = on || highlighted ? 1.0f : 0.72f;
        juce::Graphics::ScopedSaveState save (g);
        if (down) g.addTransform (juce::AffineTransform::scale (0.96f, 0.96f, r.getCentreX(), r.getCentreY()));
        g.beginTransparencyLayer (alpha);
        if (auto& p = owner.modes[(size_t) index].picture) p (g, r.reduced (5.0f), 0.0f, 0.0f);
        g.endTransparencyLayer();
    }

    ModeColumn::Picture ModeColumn::svgPicture (const void* svgData, size_t svgSize)
    {
        std::shared_ptr<juce::Drawable> art = juce::Drawable::createFromImageData (svgData, svgSize);
        jassert (art != nullptr);
        return [art] (juce::Graphics& g, juce::Rectangle<float> r, float tide, float swell)
        {
            if (art == nullptr) return;
            const auto t = motifs::fitSquare (r);
            // Breathe about the centre: a slight sway and swell while the sound runs
            const auto breathe = juce::AffineTransform::rotation (juce::degreesToRadians (2.5f * tide * swell), 100.0f, 100.0f)
                                     .scaled (1.0f + 0.035f * swell, 1.0f + 0.035f * swell, 100.0f, 100.0f);
            art->draw (g, 1.0f, breathe.followedBy (t));
        };
    }

    ModeColumn::ModeColumn (const EffectUiContext& ctx, const std::string& paramId, juce::String t, juce::Colour a,
                            std::vector<Mode> m, std::function<float()> act)
        : attachment (ctx.param (paramId), [this] (float v) { setSelectedFromHost ((int) std::lround (v)); }, ctx.undoManager),
          title (std::move (t)), accent (a), modes (std::move (m)), activity (std::move (act))
    {
        for (auto& c : ctx.def (paramId).choices) names.add (juce::String (c).toUpperCase());
        jassert (names.size() == (int) modes.size());
        setTitle (ctx.def (paramId).name);
        setTooltip (ctx.def (paramId).description);
        for (int i = 0; i < (int) modes.size(); ++i)
        {
            keys.push_back (std::make_unique<Key> (*this, i, names[i].isNotEmpty() ? names[i] : juce::String (i + 1)));
            addAndMakeVisible (*keys.back());
        }
        attachment.sendInitialUpdate();
        fade = 1.0f;
        previous = -1;
        startTimerHz (30);
    }

    ModeColumn::~ModeColumn() { stopTimer(); }

    void ModeColumn::select (int index)
    {
        index = juce::jlimit (0, (int) modes.size() - 1, index);
        if (index != selected) attachment.setValueAsCompleteGesture ((float) index);
    }

    void ModeColumn::setSelectedFromHost (int index)
    {
        index = juce::jlimit (0, juce::jmax (0, (int) modes.size() - 1), index);
        if (index == selected) return;
        previous = selected;
        selected = index;
        fade = 0.0f;
        for (auto& k : keys) k->repaint();
        repaint();
    }

    void ModeColumn::timerCallback()
    {
        const float dt = 1.0f / 30.0f;
        bool dirty = false;
        if (fade < 1.0f)
        {
            fade = juce::jmin (1.0f, fade + dt / 0.22f);
            dirty = true;
        }
        // Breathing, as MotifEmblem: gentle attack, longer tail, still when silent
        const float target = juce::jlimit (0.0f, 1.0f, activity ? activity() : 0.0f);
        const float tau = target > swell ? 0.25f : 0.8f;
        const float before = swell;
        swell += (target - swell) * (1.0f - std::exp (-dt / tau));
        if (swell < 1.0e-3f && target <= 0.0f) swell = 0.0f;
        if (swell > 0.0f) phase += dt * 0.85f * juce::MathConstants<float>::twoPi / 3.0f;
        dirty = dirty || swell > 0.0f || before > 0.0f;
        if (dirty) repaint (pictureArea.getSmallestIntegerContainer().expanded (2));
    }

    void ModeColumn::resized()
    {
        auto r = getLocalBounds().reduced (14, 0);
        auto top = r.removeFromTop (54);
        backArea = hasBack ? top.removeFromLeft (28).withSizeKeepingCentre (28, 32) : juce::Rectangle<int>();
        if (hasBack) top.removeFromLeft (6);
        switchArea = top.removeFromRight (44).withSizeKeepingCentre (44, 22);
        titleArea = top;

        // One row of keys for up to four modes, two rows (smaller keys) for more
        const int n = juce::jmax (1, (int) keys.size());
        const int gap = 8;
        const int perRow = n <= 4 ? n : (n + 1) / 2;
        const int rows = (n + perRow - 1) / perRow;
        const int keySize = juce::jmin (rows > 1 ? 52 : 64, (r.getWidth() - gap * (perRow - 1)) / perRow);
        auto keyArea = r.removeFromBottom (rows * keySize + (rows - 1) * gap + 14).withTrimmedBottom (14);
        for (int row = 0; row < rows; ++row)
        {
            const int inRow = juce::jmin (perRow, n - row * perRow);
            auto keyRow = keyArea.removeFromTop (keySize).withSizeKeepingCentre (keySize * inRow + gap * (inRow - 1), keySize);
            keyArea.removeFromTop (gap);
            for (int i = 0; i < inRow; ++i)
            {
                keys[(size_t) (row * perRow + i)]->setBounds (keyRow.removeFromLeft (keySize));
                keyRow.removeFromLeft (gap);
            }
        }

        // The picture takes what is left above the name, blurb and extra area
        const float side = (float) juce::jmax (40, juce::jmin (r.getWidth() - 16, 192, r.getHeight() - (10 + 24 + 32 + 8 + 32)));
        pictureArea = juce::Rectangle<float> (side, side).withCentre ({ (float) r.getCentreX(), (float) r.getY() + side * 0.5f + 2.0f });
        r.removeFromTop ((int) side + 10);
        auto nameRow = r.removeFromTop (24);
        lockArea = nameRow.removeFromRight (28).withSizeKeepingCentre (28, 28);
        nameArea = nameRow.withTrimmedLeft (28);
        blurbArea = r.removeFromTop (32);
        r.removeFromTop (8);
        extraArea = r.removeFromTop (juce::jmin (32, r.getHeight()));
    }

    void ModeColumn::paint (juce::Graphics& g)
    {
        // The column is a card on the ivory body, a shade deeper than the plates
        g.setColour (theme::surface);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), theme::cardRadius);

        g.setColour (theme::textPrimary);
        g.setFont (theme::headline (27.0f));
        g.drawFittedText (title, titleArea.translated (0, 1), juce::Justification::centredLeft, 1, 0.8f);

        // The big picture, cross-faded when the mode changes
        const float tide = std::sin (phase);
        auto draw = [&] (int index, float alpha)
        {
            if (index < 0 || alpha <= 0.0f) return;
            if (auto& p = modes[(size_t) index].picture)
            {
                if (alpha >= 1.0f) { p (g, pictureArea, tide, swell); return; }
                g.beginTransparencyLayer (alpha);
                p (g, pictureArea, tide, swell);
                g.endTransparencyLayer();
            }
        };
        if (fade < 1.0f) draw (previous, 1.0f - fade);
        draw (selected, fade);

        g.setColour (theme::textPrimary);
        g.setFont (theme::caps (13.0f, 0.3f));
        g.drawText (names[selected], nameArea, juce::Justification::centred, false);
        g.setColour (accent);
        g.fillRoundedRectangle (juce::Rectangle<float> (22.0f, 2.0f).withCentre ({ (float) nameArea.getCentreX(), (float) nameArea.getBottom() }), 1.0f);
        g.setColour (theme::textSecondary);
        g.setFont (theme::text (11.5f));
        g.drawFittedText (modes[(size_t) selected].blurb, blurbArea, juce::Justification::centredTop, 2, 0.9f);
    }
}
