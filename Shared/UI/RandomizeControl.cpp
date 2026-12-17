#include "RandomizeControl.h"
#include "Motifs.h"

namespace lrc::ui
{
    namespace
    {
        constexpr float diceWidth = 34.0f;
        constexpr int menuWidth = 320;

        // Leaf colour of each sound character (cycles through the website palette)
        juce::Colour profileColour (int i)
        {
            const juce::Colour c[] = { theme::sage, theme::mustard, theme::terracotta, theme::motifInk.brighter (0.6f) };
            return c[(size_t) (i % 4)];
        }

        void drawDiceFace (juce::Graphics& g, juce::Rectangle<float> r, int face, juce::Colour c)
        {
            const float s = juce::jmin (r.getWidth(), r.getHeight());
            r = r.withSizeKeepingCentre (s, s);
            g.setColour (c);
            g.drawRoundedRectangle (r.reduced (s * 0.08f), s * 0.16f, juce::jmax (1.3f, s * 0.08f));
            auto P = [&] (float x, float y) { return juce::Point<float> (r.getX() + x * s, r.getY() + y * s); };
            const float lo = 0.32f, mid = 0.5f, hi = 0.68f;
            std::vector<juce::Point<float>> pips;
            if (face % 2 == 1) pips.push_back (P (mid, mid));
            if (face >= 2) { pips.push_back (P (lo, lo)); pips.push_back (P (hi, hi)); }
            if (face >= 4) { pips.push_back (P (hi, lo)); pips.push_back (P (lo, hi)); }
            if (face == 6) { pips.push_back (P (lo, mid)); pips.push_back (P (hi, mid)); }
            const float d = s * 0.13f;
            for (auto p : pips) g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (p));
        }

        // One sound character in the menu: a leaf, the name and its description
        class ProfileItem : public juce::PopupMenu::CustomComponent
        {
        public:
            ProfileItem (juce::String n, juce::String d, juce::Colour c, bool sel)
                : name (std::move (n)), description (std::move (d)), colour (c), selected (sel) {}

            void getIdealSize (int& w, int& h) override { w = menuWidth; h = description.isEmpty() ? 34 : 64; }

            void paint (juce::Graphics& g) override
            {
                auto r = getLocalBounds().toFloat();
                if (isItemHighlighted())
                {
                    g.setColour (theme::display.brighter (0.22f));
                    g.fillRoundedRectangle (r.reduced (4.0f, 1.0f), theme::radius);
                }
                motifs::fleck (g, 24.0f, r.getY() + 32.0f, 18.0f, 0.36f, colour, selected);
                auto text = r.withTrimmedLeft (44.0f).withTrimmedRight (30.0f);
                const bool twoLines = description.isNotEmpty();
                g.setColour (theme::textOnDark);
                g.setFont (theme::headline (15.0f, -0.02f));
                g.drawText (name, text.withHeight (twoLines ? 26.0f : r.getHeight()).translated (0.0f, twoLines ? 3.0f : 0.0f),
                            twoLines ? juce::Justification::bottomLeft : juce::Justification::centredLeft, true);
                if (twoLines)
                {
                    g.setColour (theme::textOnDarkDim);
                    g.setFont (theme::text (12.0f));
                    g.drawFittedText (description, text.withTrimmedTop (30.0f).withTrimmedBottom (4.0f).toNearestInt(),
                                      juce::Justification::topLeft, 2, 1.0f);
                }
                if (selected)
                {
                    g.setColour (colour);
                    g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ r.getRight() - 18.0f, r.getY() + 20.0f }));
                }
            }

        private:
            juce::String name, description;
            juce::Colour colour;
            bool selected;
        };

        // Intensity: four joined keys in one menu row
        class IntensityRow : public juce::PopupMenu::CustomComponent
        {
        public:
            IntensityRow (float current, std::function<void (float)> onPick)
                : juce::PopupMenu::CustomComponent (false), value (current), pick (std::move (onPick)) {}

            void getIdealSize (int& w, int& h) override { w = menuWidth; h = 46; }

            void paint (juce::Graphics& g) override
            {
                auto r = getLocalBounds().toFloat().reduced (16.0f, 8.0f);
                g.setColour (theme::textOnDarkDim);
                g.setFont (theme::caps (10.5f, 0.16f));
                g.drawText ("INTENSITY", r.removeFromLeft (84.0f), juce::Justification::centredLeft, false);
                keys = r;
                for (int i = 0; i < 4; ++i)
                {
                    const auto k = key (i);
                    const bool on = std::abs (value - steps[i]) < 0.01f;
                    const bool over = k.contains (mouse);
                    const auto shape = theme::keyShape (k.reduced (0.5f), i > 0, i < 3);
                    if (on) { g.setColour (theme::mustard); g.fillPath (shape); }
                    else if (over) { g.setColour (theme::display.brighter (0.22f)); g.fillPath (shape); }
                    g.setColour (on ? theme::mustard : theme::textOnDarkFaint);
                    g.strokePath (shape, juce::PathStrokeType (1.0f));
                    g.setColour (on ? theme::espresso : theme::textOnDark);
                    g.setFont (theme::mono (11.5f));
                    g.drawText (juce::String ((int) std::round (steps[i] * 100.0f)) + "%", k, juce::Justification::centred, false);
                }
            }

            void mouseMove (const juce::MouseEvent& e) override { mouse = e.position; repaint(); }
            void mouseExit (const juce::MouseEvent&) override { mouse = { -1, -1 }; repaint(); }
            void mouseUp (const juce::MouseEvent& e) override
            {
                for (int i = 0; i < 4; ++i)
                    if (key (i).contains (e.position))
                    {
                        value = steps[i];
                        if (pick) pick (value);
                        repaint();
                    }
            }

        private:
            static constexpr float steps[4] = { 0.25f, 0.5f, 0.75f, 1.0f };
            juce::Rectangle<float> key (int i) const
            {
                const float w = keys.getWidth() / 4.0f;
                return { keys.getX() + w * (float) i, keys.getY(), w, keys.getHeight() };
            }
            float value;
            std::function<void (float)> pick;
            juce::Rectangle<float> keys;
            juce::Point<float> mouse { -1, -1 };
        };
    }

    RandomizeControl::RandomizeControl (Model m) : model (std::move (m))
    {
        setWantsKeyboardFocus (true);
        setTitle ("Randomize");
        setTooltip ("Dice: randomize within the selected sound character (locked controls stay). "
                    "Name: choose the character and intensity.");
        face = 5;
        refresh();
    }

    RandomizeControl::~RandomizeControl() { stopTimer(); }

    void RandomizeControl::refresh()
    {
        juce::String n ("Random");
        if (model.profileNames && model.profileIndex)
        {
            const auto names = model.profileNames();
            const int i = model.profileIndex();
            if (juce::isPositiveAndBelow (i, names.size())) n = names[i];
        }
        if (n != profileName) { profileName = n; repaint(); }
    }

    int RandomizeControl::getPreferredWidth() const
    {
        return (int) std::ceil (diceWidth + 14.0f + theme::textWidth (theme::caps (11.0f, 0.14f), profileName.toUpperCase()) + 8.0f + 11.0f + 12.0f);
    }

    juce::Rectangle<float> RandomizeControl::diceArea() const
    {
        return getLocalBounds().toFloat().removeFromLeft (diceWidth);
    }

    RandomizeControl::Part RandomizeControl::partAt (juce::Point<int> p) const
    {
        if (! getLocalBounds().contains (p)) return Part::none;
        return diceArea().contains (p.toFloat()) ? Part::dice : Part::profile;
    }

    void RandomizeControl::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        const auto outline = theme::keyShape (r);

        // Profile half: an ivory key
        auto fill = hover == Part::profile ? theme::surface : theme::surfaceRaised;
        if (pressed == Part::profile) fill = theme::surfaceSunken;
        g.setColour (fill);
        g.fillPath (outline);

        // Dice half: mustard, joined on the right
        const auto dice = diceArea().reduced (0.5f);
        auto mustard = theme::mustard;
        if (hover == Part::dice) mustard = mustard.brighter (0.07f);
        if (pressed == Part::dice) mustard = mustard.darker (0.08f);
        g.setColour (mustard);
        g.fillPath (theme::keyShape (dice, false, true));

        g.setColour (theme::textPrimary.withAlpha (0.55f));
        g.strokePath (outline, juce::PathStrokeType (1.0f));
        g.fillRect (dice.getRight(), r.getY(), 1.0f, r.getHeight());

        // The dice turns a quarter and settles on a new face
        {
            const float t = rollProgress;
            const float ease = 1.0f - std::pow (1.0f - t, 3.0f);
            const auto c = dice.getCentre();
            juce::Graphics::ScopedSaveState save (g);
            g.addTransform (juce::AffineTransform::rotation ((1.0f - ease) * juce::MathConstants<float>::halfPi, c.x, c.y));
            drawDiceFace (g, dice.withSizeKeepingCentre (17.0f, 17.0f), face, theme::textPrimary);
        }

        // Profile name and a small chevron
        auto text = r.withTrimmedLeft (diceWidth + 12.0f).withTrimmedRight (10.0f);
        const auto font = theme::caps (11.0f, 0.14f);
        g.setColour (theme::textPrimary);
        g.setFont (font);
        g.drawText (profileName.toUpperCase(), text.withTrimmedRight (17.0f), juce::Justification::centredLeft, true);
        icons::draw (g, icons::Icon::chevronDown, text.removeFromRight (11.0f).withSizeKeepingCentre (11.0f, 11.0f), theme::textPrimary);
    }

    void RandomizeControl::mouseMove (const juce::MouseEvent& e)
    {
        const auto p = partAt (e.getPosition());
        if (p != hover) { hover = p; repaint(); }
    }

    void RandomizeControl::mouseExit (const juce::MouseEvent&) { hover = Part::none; repaint(); }

    void RandomizeControl::mouseDown (const juce::MouseEvent& e) { pressed = partAt (e.getPosition()); repaint(); }

    void RandomizeControl::mouseUp (const juce::MouseEvent& e)
    {
        const auto p = partAt (e.getPosition());
        const auto was = pressed;
        pressed = Part::none;
        repaint();
        if (p != was) return;
        if (p == Part::dice) roll();
        if (p == Part::profile) showMenu();
    }

    bool RandomizeControl::keyPressed (const juce::KeyPress& k)
    {
        if (k == juce::KeyPress::returnKey || k == juce::KeyPress::spaceKey) { roll(); return true; }
        if (k == juce::KeyPress::downKey) { showMenu(); return true; }
        return false;
    }

    void RandomizeControl::roll()
    {
        if (model.randomize) model.randomize();
        int next = face;
        while (next == face) next = 1 + rng.nextInt (6);
        face = next;
        rollProgress = 0.0f;
        startTimerHz (60);
        repaint();
    }

    void RandomizeControl::timerCallback()
    {
        rollProgress = juce::jmin (1.0f, rollProgress + 1.0f / 12.0f);   // 200 ms
        if (rollProgress >= 1.0f) stopTimer();
        repaint (diceArea().toNearestInt());
    }

    void RandomizeControl::showMenu()
    {
        if (! model.profileNames) return;
        const auto names = model.profileNames();
        const auto descriptions = model.profileDescriptions ? model.profileDescriptions() : juce::StringArray();
        const int current = model.profileIndex ? model.profileIndex() : -1;

        juce::PopupMenu menu;
        menu.addSectionHeader ("Sound character");
        for (int i = 0; i < names.size(); ++i)
        {
            juce::PopupMenu::Item item (names[i]);
            item.itemID = i + 1;
            item.customComponent = new ProfileItem (names[i], descriptions[i], profileColour (i), i == current);
            menu.addItem (std::move (item));
        }
        menu.addSeparator();
        juce::PopupMenu::Item intensity ("Intensity");
        intensity.itemID = 0;
        intensity.isEnabled = true;
        intensity.customComponent = new IntensityRow (model.intensity ? model.intensity() : 0.75f,
                                                      [sp = juce::Component::SafePointer<RandomizeControl> (this)] (float v)
                                                      {
                                                          if (sp != nullptr && sp->model.setIntensity) sp->model.setIntensity (v);
                                                      });
        menu.addItem (std::move (intensity));

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (menuWidth),
                            [sp = juce::Component::SafePointer<RandomizeControl> (this)] (int r)
                            {
                                if (sp != nullptr && r > 0 && sp->model.setProfile) { sp->model.setProfile (r - 1); sp->refresh(); }
                            });
    }

    std::unique_ptr<juce::Component> RandomizeControl::createMenuPreview (const Model& model)
    {
        struct Preview : juce::Component
        {
            juce::OwnedArray<juce::PopupMenu::CustomComponent> rows;
            void paint (juce::Graphics& g) override
            {
                g.fillAll (theme::espresso);
                g.setColour (theme::textOnDarkDim);
                g.setFont (theme::caps (10.5f, 0.16f));
                g.drawText ("SOUND CHARACTER", 16, 6, getWidth() - 32, 24, juce::Justification::centredLeft, false);
                g.setColour (theme::displayLine);
                g.fillRect (12, getHeight() - 52, getWidth() - 24, 1);
            }
        };
        auto p = std::make_unique<Preview>();
        const auto names = model.profileNames ? model.profileNames() : juce::StringArray();
        const auto descriptions = model.profileDescriptions ? model.profileDescriptions() : juce::StringArray();
        const int current = model.profileIndex ? model.profileIndex() : -1;
        int y = 30;
        for (int i = 0; i < names.size(); ++i)
        {
            auto* row = p->rows.add (new ProfileItem (names[i], descriptions[i], profileColour (i), i == current));
            int w = 0, h = 0;
            row->getIdealSize (w, h);
            p->addAndMakeVisible (row);
            row->setBounds (0, y, menuWidth, h);
            y += h;
        }
        y += 6;
        auto* intensity = p->rows.add (new IntensityRow (model.intensity ? model.intensity() : 0.75f, {}));
        p->addAndMakeVisible (intensity);
        intensity->setBounds (0, y, menuWidth, 46);
        p->setSize (menuWidth, y + 46 + 4);
        return p;
    }

    std::unique_ptr<juce::AccessibilityHandler> RandomizeControl::createAccessibilityHandler()
    {
        return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::button,
            juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press, [this] { roll(); })
                                        .addAction (juce::AccessibilityActionType::showMenu, [this] { showMenu(); }));
    }
}
