#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

// The About window: your About graphic at its exact size, an "Okay" button at the
// bottom centre, and the PayPal button + QR code are clickable donation links.
namespace milkify
{
    inline const char* donateUrl() { return "https://www.paypal.com/donate/?hosted_button_id=MZPWQF3GZW69N"; }

    struct OkayLookAndFeel : public juce::LookAndFeel_V4
    {
        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                   bool over, bool down) override
        {
            auto r = b.getLocalBounds().toFloat().reduced (1.5f);
            auto c = juce::Colour (0xffE58CE0);
            g.setColour (down ? c.darker (0.25f) : (over ? c.brighter (0.2f) : c));
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            g.setColour (juce::Colours::white);
            g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 2.0f);
        }

        juce::Font getTextButtonFont (juce::TextButton&, int) override
        {
            return juce::Font (juce::FontOptions ("Arial Black", 19.0f, juce::Font::plain));
        }
    };

    class AboutContent : public juce::Component
    {
    public:
        explicit AboutContent (std::function<void()> onOkay)
        {
            image = juce::ImageCache::getFromMemory (BinaryData::about_page_jpg, BinaryData::about_page_jpgSize);
            const int w = image.isValid() ? image.getWidth()  : 772;
            const int h = image.isValid() ? image.getHeight() : 1095;
            setSize (w, h);

            okay.setButtonText ("Okay");
            okay.setLookAndFeel (&laf);
            okay.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff2A0A2C));
            okay.setColour (juce::TextButton::textColourOnId,  juce::Colour (0xff2A0A2C));
            okay.onClick = std::move (onOkay);
            addAndMakeVisible (okay);
            okay.setBounds ((w - 120) / 2, h - 85, 120, 46);

            // Clickable donation areas (PayPal button with logo, and the QR code)
            linkAreas.add (juce::Rectangle<int> (210, 300, 375, 178));
            linkAreas.add (juce::Rectangle<int> (313, 485, 159, 162));
        }

        ~AboutContent() override { okay.setLookAndFeel (nullptr); }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (juce::Colours::black);
            if (image.isValid())
                g.drawImage (image, getLocalBounds().toFloat());
        }

        void mouseMove (const juce::MouseEvent& e) override
        {
            setMouseCursor (isOverLink (e.getPosition()) ? juce::MouseCursor::PointingHandCursor
                                                          : juce::MouseCursor::NormalCursor);
        }

        void mouseUp (const juce::MouseEvent& e) override
        {
            if (e.mouseWasClicked() && isOverLink (e.getPosition()))
                juce::URL (donateUrl()).launchInDefaultBrowser();
        }

    private:
        bool isOverLink (juce::Point<int> p) const
        {
            for (auto& r : linkAreas)
                if (r.contains (p)) return true;
            return false;
        }

        OkayLookAndFeel laf;
        juce::Image image;
        juce::TextButton okay;
        juce::Array<juce::Rectangle<int>> linkAreas;
    };

    class AboutWindow : public juce::DocumentWindow
    {
    public:
        explicit AboutWindow (std::function<void()> onClose)
            : DocumentWindow ("About Milkify", juce::Colours::black, juce::DocumentWindow::closeButton),
              closeCallback (onClose)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new AboutContent (onClose), true);
            setResizable (false, false);
            centreWithSize (getWidth(), getHeight());
            setAlwaysOnTop (true);
            setVisible (true);
        }

        void closeButtonPressed() override { if (closeCallback) closeCallback(); }

    private:
        std::function<void()> closeCallback;
    };
}
