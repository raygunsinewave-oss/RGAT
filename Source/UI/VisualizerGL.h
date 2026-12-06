#pragma once

#include <juce_opengl/juce_opengl.h>
#include "SpectrumAnalyser.h"

/**
    The audio-reactive inner circle of the pitch HUD.

    The OpenGLContext is attached to the top-level editor (with component painting
    enabled), and this class renders only into its own circular viewport. Normal JUCE
    components are composited on top by JUCE, so the note readout overlays the shader.
    The editor leaves a transparent hole in its background where this circle sits.

    If OpenGL is unavailable or the shaders fail to compile, paint() draws a CPU version
    of the same visual language instead.

    Clicking the circle cycles the visualiser mode.
*/
class VisualizerGL : public juce::Component,
                     public juce::SettableTooltipClient,
                     private juce::OpenGLRenderer
{
public:
    VisualizerGL();
    ~VisualizerGL() override;

    /** Attach the GL context to the top-level component. Call once the editor is built. */
    void attachTo (juce::Component& topLevel);
    void detach();

    /** Message thread: refresh the viewport after layout changes. */
    void updateViewport();

    /** Message thread: hand over the newest frame state. */
    void setState (const VisualState&);

    bool isUsingGPU() const noexcept   { return gpuReady.load() && ! shaderFailed.load(); }

    /** Skip GPU work while the HUD is hidden (GRAPH mode). */
    void setRenderingActive (bool shouldRender) noexcept   { renderActive = shouldRender; }

    static juce::StringArray getModeNames()   { return { "Kaleido", "Spectral Bloom", "Tunnel", "Off/Classic" }; }

    std::function<void()> onClicked;

    void paint (juce::Graphics&) override;
    void resized() override   { updateViewport(); }
    void moved() override     { updateViewport(); }
    void mouseUp (const juce::MouseEvent&) override;
    bool hitTest (int x, int y) override;

private:
    void newOpenGLContextCreated() override;
    void renderOpenGL() override;
    void openGLContextClosing() override;

    void paintCpuFallback (juce::Graphics&);

    juce::OpenGLContext context;
    juce::Component* host = nullptr;

    std::unique_ptr<juce::OpenGLShaderProgram> sceneProgram, blitProgram;
    juce::OpenGLFrameBuffer frameBuffers[2];
    int currentBuffer = 0;
    GLuint vertexBuffer = 0;

    juce::SpinLock stateLock;
    VisualState state;

    std::atomic<int> viewX { 0 }, viewY { 0 }, viewW { 0 }, viewH { 0 }, hostH { 0 }, hostW { 0 };
    std::atomic<bool> gpuReady { false }, shaderFailed { false }, renderActive { true };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VisualizerGL)
};
