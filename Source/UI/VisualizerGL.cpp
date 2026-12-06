#include "VisualizerGL.h"
#include "Shaders.h"
#include "Theme.h"

using namespace juce;

VisualizerGL::VisualizerGL()
{
    setOpaque (false);
    setRepaintsOnMouseActivity (false);
}

VisualizerGL::~VisualizerGL()
{
    detach();
}

void VisualizerGL::attachTo (Component& topLevel)
{
    host = &topLevel;
    context.setRenderer (this);
    context.setComponentPaintingEnabled (true);
    context.setContinuousRepainting (true);
    context.attachTo (topLevel);
    updateViewport();
}

void VisualizerGL::detach()
{
    if (context.isAttached())
        context.detach();
}

void VisualizerGL::updateViewport()
{
    if (host == nullptr)
        return;

    const auto r = host->getLocalArea (this, getLocalBounds());
    viewX = r.getX();
    viewY = r.getY();
    viewW = r.getWidth();
    viewH = r.getHeight();
    hostW = host->getWidth();
    hostH = host->getHeight();
}

void VisualizerGL::setState (const VisualState& s)
{
    {
        const SpinLock::ScopedLockType lock (stateLock);
        state = s;
    }
    if (! isUsingGPU())
        repaint();
}

bool VisualizerGL::hitTest (int x, int y)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    return c.getDistanceFrom ({ (float) x, (float) y }) <= (float) getWidth() * 0.5f;
}

void VisualizerGL::mouseUp (const MouseEvent& e)
{
    if (hitTest (e.x, e.y) && onClicked)
        onClicked();
}

//==============================================================================
void VisualizerGL::newOpenGLContextCreated()
{
    using namespace juce::gl;

    auto build = [this] (const char* fragment) -> std::unique_ptr<OpenGLShaderProgram>
    {
        auto p = std::make_unique<OpenGLShaderProgram> (context);
        if (p->addVertexShader (OpenGLHelpers::translateVertexShaderToV3 (Shaders::vertex))
            && p->addFragmentShader (OpenGLHelpers::translateFragmentShaderToV3 (fragment))
            && p->link())
            return p;

        DBG ("Raygun visualiser shader error: " << p->getLastError());
        return nullptr;
    };

    sceneProgram = build (Shaders::sceneFragment);
    blitProgram  = build (Shaders::blitFragment);
    shaderFailed = (sceneProgram == nullptr || blitProgram == nullptr);

    const GLfloat quad[] = { -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f };
    glGenBuffers (1, &vertexBuffer);
    glBindBuffer (GL_ARRAY_BUFFER, vertexBuffer);
    glBufferData (GL_ARRAY_BUFFER, sizeof (quad), quad, GL_STATIC_DRAW);
    glBindBuffer (GL_ARRAY_BUFFER, 0);

    gpuReady = true;

    // Let the message thread know which renderer is active (CPU fallback repaints).
    MessageManager::callAsync ([safe = Component::SafePointer<VisualizerGL> (this)]
    {
        if (safe != nullptr)
            safe->repaint();
    });
}

void VisualizerGL::openGLContextClosing()
{
    using namespace juce::gl;
    sceneProgram.reset();
    blitProgram.reset();
    for (auto& fb : frameBuffers)
        fb.release();
    if (vertexBuffer != 0)
        glDeleteBuffers (1, &vertexBuffer);
    vertexBuffer = 0;
    gpuReady = false;
}

void VisualizerGL::renderOpenGL()
{
    using namespace juce::gl;

    const float scale = (float) context.getRenderingScale();
    const int fullW = roundToInt (scale * (float) hostW.load());
    const int fullH = roundToInt (scale * (float) hostH.load());

    glViewport (0, 0, fullW, fullH);
    OpenGLHelpers::clear (Colours::black);

    if (shaderFailed || sceneProgram == nullptr || blitProgram == nullptr || ! renderActive)
        return;

    const int w = roundToInt ((float) viewW.load() * scale);
    const int h = roundToInt ((float) viewH.load() * scale);
    if (w < 4 || h < 4)
        return;

    const int x = roundToInt ((float) viewX.load() * scale);
    const int y = fullH - roundToInt ((float) (viewY.load() + viewH.load()) * scale);

    // Off-screen resolution (capped for performance; the result is smooth anyway).
    const int fw = jmin (w, 900), fh = jmin (h, 900);
    for (auto& fb : frameBuffers)
    {
        if (fb.getWidth() != fw || fb.getHeight() != fh)
        {
            fb.initialise (context, fw, fh);
            fb.clear (Colours::black);
        }
    }

    VisualState s;
    {
        const SpinLock::ScopedLockType lock (stateLock);
        s = state;
    }

    auto drawQuad = [this] (OpenGLShaderProgram& program)
    {
        const GLint loc = glGetAttribLocation (program.getProgramID(), "aPosition");
        if (loc < 0)
            return;
        glBindBuffer (GL_ARRAY_BUFFER, vertexBuffer);
        glEnableVertexAttribArray ((GLuint) loc);
        glVertexAttribPointer ((GLuint) loc, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        glDrawArrays (GL_TRIANGLE_STRIP, 0, 4);
        glDisableVertexAttribArray ((GLuint) loc);
        glBindBuffer (GL_ARRAY_BUFFER, 0);
    };

    // ---- Pass 1: scene with feedback into the next framebuffer ------------------------
    const int prev = currentBuffer, next = 1 - currentBuffer;
    frameBuffers[next].makeCurrentRenderingTarget();
    glViewport (0, 0, fw, fh);
    glDisable (GL_BLEND);

    sceneProgram->use();
    const auto time = (float) std::fmod (Time::getMillisecondCounterHiRes() * 0.001, 3600.0);
    sceneProgram->setUniform ("uTime", time);
    sceneProgram->setUniform ("uRMS", s.rms);
    sceneProgram->setUniform ("uPeak", s.peak);
    sceneProgram->setUniform ("uBands", s.bands.data(), VisualState::numBands);
    sceneProgram->setUniform ("uPitchHue", s.pitchHue);
    sceneProgram->setUniform ("uHasPitch", s.hasPitch);
    sceneProgram->setUniform ("uCents", s.cents);
    sceneProgram->setUniform ("uCorrection", s.correction);
    sceneProgram->setUniform ("uRipples", s.ripples[0], s.ripples[1], s.ripples[2], s.ripples[3]);
    sceneProgram->setUniform ("uMode", (float) s.mode);
    sceneProgram->setUniform ("uIntensity", s.intensity);
    sceneProgram->setUniform ("uActive", s.active);
    sceneProgram->setUniform ("uRetro", s.retro);
    sceneProgram->setUniform ("uBaseCentre", s.baseCentre[0], s.baseCentre[1], s.baseCentre[2]);
    sceneProgram->setUniform ("uBaseEdge", s.baseEdge[0], s.baseEdge[1], s.baseEdge[2]);
    sceneProgram->setUniform ("uAccent", s.accent[0], s.accent[1], s.accent[2]);
    sceneProgram->setUniform ("uAccent2", s.accent2[0], s.accent2[1], s.accent2[2]);

    glActiveTexture (GL_TEXTURE0);
    glBindTexture (GL_TEXTURE_2D, frameBuffers[prev].getTextureID());
    sceneProgram->setUniform ("uPrev", (GLint) 0);
    drawQuad (*sceneProgram);
    frameBuffers[next].releaseAsRenderingTarget();
    currentBuffer = next;

    // ---- Pass 2: draw into the circle with a soft edge --------------------------------
    glViewport (x, y, w, h);
    glEnable (GL_BLEND);
    glBlendFunc (GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    blitProgram->use();
    glActiveTexture (GL_TEXTURE0);
    glBindTexture (GL_TEXTURE_2D, frameBuffers[next].getTextureID());
    blitProgram->setUniform ("uTexture", (GLint) 0);
    blitProgram->setUniform ("uEdge", jlimit (0.002f, 0.05f, 3.0f / ((float) w * 0.5f)));
    drawQuad (*blitProgram);

    glBindTexture (GL_TEXTURE_2D, 0);
    glUseProgram (0);
    glViewport (0, 0, fullW, fullH);
}

//==============================================================================
void VisualizerGL::paint (Graphics& g)
{
    if (! isUsingGPU())
        paintCpuFallback (g);
}

void VisualizerGL::paintCpuFallback (Graphics& g)
{
    VisualState s;
    {
        const SpinLock::ScopedLockType lock (stateLock);
        s = state;
    }

    const auto b = getLocalBounds().toFloat();
    const auto c = b.getCentre();
    const float R = jmin (b.getWidth(), b.getHeight()) * 0.5f;

    Path circle;
    circle.addEllipse (b.withSizeKeepingCentre (R * 2.0f, R * 2.0f));
    Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (circle);

    g.setGradientFill (ColourGradient (Theme::visCentre, c.x, c.y, Theme::visEdge, c.x + R, c.y, true));
    g.fillPath (circle);

    const float act = s.active * s.intensity;
    if (act < 0.01f || s.mode == 3)
        return;

    // Palette: note hue blended with the cyan / orange tint
    const auto noteColour = Colour::fromHSV (std::fmod (0.54f + s.pitchHue, 1.0f), 0.72f, 1.0f, 1.0f);
    const auto tint = Theme::cyan.interpolatedWith (Theme::orange, jlimit (0.0f, 1.0f, -s.cents / 0.7f));
    const auto pal = tint.interpolatedWith (noteColour, 0.55f * s.hasPitch);

    const float dir = s.cents < 0.0f ? -1.0f : 1.0f;
    const float spin = s.time * (0.08f + 0.55f * std::abs (s.cents)) * dir;
    const int folds = s.mode == 1 ? 6 : 8;
    const int perFold = VisualState::numBands / 4;
    const float energy = jlimit (0.0f, 1.0f, s.rms * 5.0f);

    // Radial petals / bars from the spectrum (mirrored inside each fold)
    for (int fold = 0; fold < folds; ++fold)
    {
        for (int i = 0; i < perFold * 2; ++i)
        {
            const int idx = i < perFold ? i : (perFold * 2 - 1 - i);
            const float v = s.bands[(size_t) jmin (VisualState::numBands - 1, idx * 4)];
            const float a0 = spin + MathConstants<float>::twoPi * ((float) fold + (float) i / (float) (perFold * 2)) / (float) folds;
            const float a1 = a0 + MathConstants<float>::twoPi / (float) (folds * perFold * 2) * 0.7f;
            const float len = R * (0.12f + 0.8f * v);
            Path wedge;
            wedge.addPieSegment (c.x - len, c.y - len, len * 2.0f, len * 2.0f, a0, a1, 0.1f);
            g.setColour (pal.withAlpha (act * (0.25f + 0.6f * v)));
            g.fillPath (wedge);
        }
    }

    // Ripples
    for (auto age : s.ripples)
    {
        if (age > 2.5f) continue;
        const float rr = R * age * 0.85f;
        g.setColour (pal.withAlpha (act * 0.6f * std::exp (-age * 2.2f)));
        g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, R * 0.02f);
    }

    // Soft bloom at the centre with energy
    g.setGradientFill (ColourGradient (pal.withAlpha (0.35f * energy * act), c.x, c.y, Colours::transparentBlack, c.x + R * 0.6f, c.y, true));
    g.fillPath (circle);
}
