#include "PresetBar.h"
#include "Theme.h"
#include "Fonts.h"
#include "../PresetManager.h"

using namespace juce;

PresetBar::PresetBar (PresetManager& pm) : presets (pm)
{
    prevButton.setTooltip ("Previous preset");
    nextButton.setTooltip ("Next preset");
    prevButton.onClick = [this] { presets.loadPrevious(); refresh(); if (onPresetChanged) onPresetChanged(); };
    nextButton.onClick = [this] { presets.loadNext(); refresh(); if (onPresetChanged) onPresetChanged(); };
    addAndMakeVisible (prevButton);
    addAndMakeVisible (nextButton);
    setRepaintsOnMouseActivity (true);
    refresh();
    startTimerHz (8);   // picks up host program changes, edits ("*") and state recalls
}

void PresetBar::refresh()
{
    const auto name = presets.getCurrentPresetName();
    const auto bank = presets.getCurrentBank();
    const bool modified = presets.isModified();
    if (name != shownName || bank != shownBank || modified != shownModified)
    {
        shownName = name;
        shownBank = bank;
        shownModified = modified;
        repaint();
    }
}

void PresetBar::resized()
{
    auto b = getLocalBounds();
    const int h = b.getHeight();
    prevButton.setBounds (b.removeFromLeft (h));
    b.removeFromLeft (h / 6);
    nextButton.setBounds (b.removeFromLeft (h));
    b.removeFromLeft (h / 3);
    nameArea = b.toFloat();
}

void PresetBar::paint (Graphics& g)
{
    auto r = nameArea.reduced (0.5f);
    const float corner = r.getHeight() * 0.5f;
    const bool over = isMouseOver (true) && nameArea.contains (getMouseXYRelative().toFloat());

    Path p;
    p.addRoundedRectangle (r, corner);
    g.setColour (Theme::pill);
    g.fillPath (p);
    Theme::drawInnerShadow (g, p, r.getHeight() * 0.12f, 0.9f);
    g.setColour (over ? Theme::cyan.withAlpha (0.6f) : Theme::panelHighlight.withAlpha (0.6f));
    g.strokePath (p, PathStrokeType (1.0f));

    auto inner = r.reduced (r.getHeight() * 0.45f, 0.0f);

    // caret
    const float cs = r.getHeight() * 0.18f;
    const float cx = inner.getRight() - cs, cy = r.getCentreY() + cs * 0.2f;
    Path caret;
    caret.addTriangle (cx - cs, cy - cs * 0.55f, cx + cs, cy - cs * 0.55f, cx, cy + cs * 0.6f);
    g.setColour (Theme::cyan);
    g.fillPath (caret);
    inner.removeFromRight (cs * 3.0f);

    if (shownBank.isNotEmpty())
    {
        const auto bankFont = Fonts::label (r.getHeight() * 0.3f);
        const float bw = jmin (inner.getWidth() * 0.4f, Fonts::textWidth (bankFont, shownBank.toUpperCase()) + 4.0f);
        g.setFont (bankFont);
        g.setColour (Theme::dim.brighter (0.3f));
        g.drawFittedText (shownBank.toUpperCase(), inner.removeFromLeft (bw).toNearestInt(), Justification::centredLeft, 1, 0.7f);
        inner.removeFromLeft (r.getHeight() * 0.3f);
    }

    g.setFont (Theme::retro ? Fonts::get (Fonts::Weight::pixel, r.getHeight() * 0.32f) : Fonts::value (r.getHeight() * 0.48f));
    g.setColour (Theme::cyan);
    g.drawFittedText ((shownModified ? "*" : "") + shownName, inner.toNearestInt(), Justification::centred, 1, 0.6f);
}

void PresetBar::mouseUp (const MouseEvent& e)
{
    if (nameArea.contains (e.position))
        showMenu();
}

void PresetBar::showMenu()
{
    enum { idSave = 1, idSaveAs, idDelete, idShowFolder, idDefault, idUserBase = 1000, idFactoryBase = 5000 };

    PopupMenu menu;
    const bool userCurrent = presets.getCurrentUserFile().existsAsFile();
    menu.addItem (idSave, "Save", userCurrent);
    menu.addItem (idSaveAs, "Save As...");
    menu.addItem (idDelete, "Delete", userCurrent);
    menu.addSeparator();

    const auto userFiles = presets.getUserPresetFiles();
    PopupMenu user;
    for (int i = 0; i < userFiles.size(); ++i)
        user.addItem (idUserBase + i, userFiles[i].getFileNameWithoutExtension(), true, userFiles[i] == presets.getCurrentUserFile());
    if (userFiles.isEmpty())
        user.addItem (-1, "No user presets yet", false);
    menu.addSubMenu ("User", user);
    menu.addItem (idShowFolder, "Show Preset Folder");
    menu.addSeparator();
    menu.addItem (idDefault, "Default", true, presets.getCurrentFactoryIndex() < 0 && ! userCurrent && presets.getCurrentPresetName() == "Default");

    const auto& factory = PresetManager::getFactoryPresets();
    for (const auto& bank : PresetManager::getBankNames())
    {
        PopupMenu sub;
        for (int i = 0; i < (int) factory.size(); ++i)
            if (factory[(size_t) i].bank == bank)
                sub.addItem (idFactoryBase + i, factory[(size_t) i].name, true, presets.getCurrentFactoryIndex() == i);
        menu.addSubMenu (bank, sub, true, nullptr, presets.getCurrentBank() == bank);
    }

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withMinimumWidth (roundToInt (nameArea.getWidth())),
                        [safe = Component::SafePointer<PresetBar> (this), userFiles] (int result)
    {
        if (safe == nullptr || result <= 0)
            return;
        auto& pm = safe->presets;

        if (result == idSave)              pm.saveCurrentUserPreset();
        else if (result == idSaveAs)       { safe->saveAs(); return; }
        else if (result == idDelete)       pm.deleteCurrentUserPreset();
        else if (result == idShowFolder)   pm.revealPresetFolder();
        else if (result == idDefault)      pm.loadDefault();
        else if (result >= idFactoryBase)  pm.loadFactoryPreset (result - idFactoryBase);
        else if (result >= idUserBase)     pm.loadUserPreset (userFiles[result - idUserBase]);

        safe->refresh();
        if (safe->onPresetChanged)
            safe->onPresetChanged();
    });
}

void PresetBar::saveAs()
{
    auto* alert = new AlertWindow ("Save Preset As", "Name your preset:", MessageBoxIconType::NoIcon, this);
    alert->addTextEditor ("name", presets.getCurrentPresetName());
    alert->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    alert->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    alert->setLookAndFeel (&getLookAndFeel());

    alert->enterModalState (true, ModalCallbackFunction::create ([alert, safe = Component::SafePointer<PresetBar> (this)] (int result)
    {
        if (safe != nullptr && result == 1)
        {
            safe->presets.saveUserPreset (alert->getTextEditorContents ("name"));
            safe->refresh();
            if (safe->onPresetChanged)
                safe->onPresetChanged();
        }
    }), true);
}

void PresetBar::ArrowButton::paintButton (Graphics& g, bool highlighted, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (down ? Theme::pill.brighter (0.1f) : Theme::pill);
    g.fillEllipse (r);
    g.setColour (highlighted ? Theme::cyan : Theme::panelHighlight);
    g.drawEllipse (r, 1.0f);

    const float s = r.getHeight() * 0.18f;
    const auto c = r.getCentre();
    Path arrow;
    if (right) arrow.addTriangle (c.x - s * 0.7f, c.y - s, c.x - s * 0.7f, c.y + s, c.x + s, c.y);
    else       arrow.addTriangle (c.x + s * 0.7f, c.y - s, c.x + s * 0.7f, c.y + s, c.x - s, c.y);
    g.setColour (Theme::cyan);
    g.fillPath (arrow);
}
