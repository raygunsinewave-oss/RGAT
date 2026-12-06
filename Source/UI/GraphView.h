#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

/**
    GRAPH mode: scrolling piano-roll pitch graph.
    Detected pitch in orange, corrected pitch in cyan, horizontal note lanes with the
    scale notes labelled (out-of-scale lanes darker, bypassed labels orange).
    The vertical range follows the singer smoothly.
*/
class GraphView : public juce::Component
{
public:
    GraphView();

    /** Called once per GUI frame (~60 Hz). */
    void push (bool voiced, float inputMidi, float outputMidi);
    void setScale (uint16_t allowedMask, uint16_t bypassMask);

    void paint (juce::Graphics&) override;

private:
    static constexpr int historySize = 480;   // ~8 s at 60 fps
    static constexpr float noPitch = -1000.0f;  // marker for unvoiced frames
    std::vector<float> input, output;
    int writePos = 0;
    float centre = 60.0f;
    uint16_t allowed = 0xfff, bypassed = 0;
};
