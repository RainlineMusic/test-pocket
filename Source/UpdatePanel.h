#pragma once
#include "UIStyle.h"
#include "UpdateService.h"

// In-editor overlay, never a native/modal dialog. Displaying it does not focus
// the host window and does not run a nested message loop.
class PocketUpdatePanel final : public juce::Component {
public:
    std::function<void(pocket::updates::Action)> onChoice;
    PocketUpdatePanel() {
        setWantsKeyboardFocus(true);
        setFocusContainerType(juce::Component::FocusContainerType::keyboardFocusContainer);
        for (auto* button : {&download, &later, &never}) {
            addAndMakeVisible(button);
            button->getProperties().set("pocket.activationText", true);
            button->getProperties().set("pocket.activationScale", 1.f);
            button->setWantsKeyboardFocus(true);
        }
        download.getProperties().set("action",true);
        download.onClick = [this] { choose(pocket::updates::Action::download); };
        later.onClick = [this] { choose(pocket::updates::Action::later); };
        never.onClick = [this] { choose(pocket::updates::Action::never); };
        addAndMakeVisible(close);
        close.setTitle("Close update notification");
        close.onClick = [this] { choose(pocket::updates::Action::later); };
    }
    void setVersion(const juce::String& value) { if (version != value) { version = value; repaint(); } }
    void choose(pocket::updates::Action action) { setVisible(false); if (onChoice) onChoice(action); }
    bool keyPressed(const juce::KeyPress& key) override {
        if (key == juce::KeyPress::escapeKey) { choose(pocket::updates::Action::later); return true; }
        return false;
    }
    void resized() override {
        const int width = juce::jmin(420, getWidth() - 32);
        card = juce::Rectangle<int>(width, 254).withCentre(getLocalBounds().getCentre());
        const int left = card.getX() + 24, content = card.getWidth() - 48;
        close.setBounds(card.getRight() - 32, card.getY() + 12, 20, 20);
        download.setBounds(left, card.getY() + 102, content, 36);
        later.setBounds(left, card.getY() + 148, content, 36);
        never.setBounds(left, card.getY() + 194, content, 36);
    }
    void paint(juce::Graphics& g) override {
        const auto t = PocketTokens::forTheme(PocketTheme::SolidDark);
        g.fillAll(t.glass.withAlpha(.78f));
        juce::DropShadow(juce::Colours::black.withAlpha(.45f), 16, {0, 6}).drawForRectangle(g, card);
        g.setColour(t.chassis); g.fillRoundedRectangle(card.toFloat(), 12.f);
        g.setColour(t.border); g.drawRoundedRectangle(card.toFloat().reduced(.5f), 12.f, 1.f);
        g.setColour(t.ink); g.setFont(pocketFont(17.f, false, true));
        g.drawFittedText("Update available - v" + version, card.withTrimmedTop(28).withHeight(46).reduced(24, 0), juce::Justification::centredLeft, 2);
        g.setFont(pocketFont(12.f)); g.setColour(t.muted);
        g.drawText("Download from your Rainline Music account.", card.withTrimmedTop(72).withHeight(18).reduced(24, 0), juce::Justification::centredLeft);
    }
private:
    struct CloseButton final : juce::Button {
        CloseButton() : Button("Close") {}
        void paintButton(juce::Graphics& g, bool hover, bool) override {
            const auto t = PocketTokens::forTheme(PocketTheme::SolidDark);
            g.setColour(hover ? t.ink : t.muted);
            g.drawLine(6, 6, float(getWidth()-6), float(getHeight()-6), 1.4f);
            g.drawLine(float(getWidth()-6), 6, 6, float(getHeight()-6), 1.4f);
        }
    } close;
    juce::TextButton download{"Download"}, later{"Remind me later"}, never{juce::String::fromUTF8("Don\xe2\x80\x99t remind me again")};
    juce::Rectangle<int> card;
    juce::String version;
};
