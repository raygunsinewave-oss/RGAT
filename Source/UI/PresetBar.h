#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class PresetManager;

/**
    Header preset browser:  [<] [>]  [ BANK   *Preset Name  v ]

    The name button opens the preset menu:
        Save / Save As... / Delete
        User >  (your presets)        Show Preset Folder
        Default
        <bank> >  (one submenu per factory bank, current preset ticked)
*/
class PresetBar : public juce::Component,
                  private juce::Timer
{
public:
    explicit PresetBar (PresetManager&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;

    /** Called after any preset change (the editor refreshes the theme from it). */
    std::function<void()> onPresetChanged;

private:
    void timerCallback() override   { refresh(); }
    void refresh();
    void showMenu();
    void saveAs();

    class ArrowButton : public juce::Button
    {
    public:
        explicit ArrowButton (bool pointsRight) : Button ("arrow"), right (pointsRight) {}
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    private:
        bool right;
    };

    PresetManager& presets;
    ArrowButton prevButton { false }, nextButton { true };
    juce::Rectangle<float> nameArea;
    juce::String shownName, shownBank;
    bool shownModified = false, hover = false;
};
