#include "PresetManager.h"
#include "Parameters.h"

/*
    Factory preset banks.

    Each preset starts from the plug-in defaults for every "sound" parameter and then
    applies the values listed here, so presets never inherit leftovers from the previous
    one. Key, scale, input type, keyboard edits and MIDI settings are never touched.

    The artist banks are interpretations of each artist's audible vocal style (how hard
    the tuning is, pitch/formant shifts, vibrato behaviour, robot layers), built from
    interviews, reviews and listening. They are starting points, not exact recreations
    of anyone's session settings.

    Choice values: vibShape 0 None, 1 Sine, 2 Triangle, 3 Square, 4 Sawtooth.
                   vocoderCarrier 0 Saw, 1 Square, 2 Pulse, 3 Talk Box, 4 Super Saw.
*/

namespace
{
    using V = std::vector<std::pair<juce::String, float>>;
    namespace P = ParamIDs;

    PresetManager::FactoryPreset make (const char* bank, const char* name, V values)
    {
        return { bank, name, std::move (values) };
    }
}

const std::vector<PresetManager::FactoryPreset>& PresetManager::getFactoryPresets()
{
    static const std::vector<FactoryPreset> presets =
    {
        // ---- Raygun Essentials ---------------------------------------------------------------
        make ("Raygun Essentials", "Natural",      { { P::retuneSpeed, 60 }, { P::humanize, 40 }, { P::flexTune, 25 }, { P::formant, 1 } }),
        make ("Raygun Essentials", "Pop Polish",   { { P::retuneSpeed, 20 }, { P::humanize, 20 }, { P::flexTune, 10 }, { P::formant, 1 } }),
        make ("Raygun Essentials", "Hard Tune",    { { P::retuneSpeed, 0 }, { P::formant, 1 }, { P::tracking, 55 } }),
        make ("Raygun Essentials", "Robot",        { { P::retuneSpeed, 0 }, { P::naturalVibrato, -12 }, { P::classic, 1 }, { P::tracking, 30 } }),
        make ("Raygun Essentials", "Wide Vibrato", { { P::retuneSpeed, 35 }, { P::humanize, 30 }, { P::flexTune, 15 }, { P::naturalVibrato, 8 }, { P::formant, 1 } }),

        // ---- Hyperpop ------------------------------------------------------------------------
        make ("Hyperpop", "Bubblegum +5",          { { P::retuneSpeed, 0 }, { P::transpose, 5 }, { P::formant, 1 }, { P::throat, -45 }, { P::tracking, 45 } }),
        make ("Hyperpop", "Nightcore Chipmunk +12",{ { P::retuneSpeed, 0 }, { P::transpose, 12 }, { P::formant, 0 } }),
        make ("Hyperpop", "Glitch Angel",          { { P::retuneSpeed, 0 }, { P::classic, 1 }, { P::tracking, 15 }, { P::naturalVibrato, -12 } }),
        make ("Hyperpop", "Crystal Trill",         { { P::retuneSpeed, 0 }, { P::formant, 1 }, { P::throat, -25 }, { P::vibShape, 3 }, { P::vibRate, 7.5f },
                                                     { P::vibPitch, 35 }, { P::vibOnsetDelay, 150 }, { P::vibOnsetRate, 100 } }),
        make ("Hyperpop", "Digital Ache",          { { P::retuneSpeed, 5 }, { P::humanize, 10 }, { P::transpose, 3 }, { P::formant, 1 }, { P::throat, -30 },
                                                     { P::vibShape, 1 }, { P::vibRate, 6.5f }, { P::vibPitch, 18 }, { P::vibOnsetDelay, 250 } }),
        make ("Hyperpop", "Robo Duet (Octave Layer)", { { P::retuneSpeed, 0 }, { P::classic, 1 }, { P::transpose, 12 }, { P::formant, 1 }, { P::throat, -35 }, { P::mix, 50 } }),

        // ---- EDM -----------------------------------------------------------------------------
        make ("EDM", "Festival Topline",           { { P::retuneSpeed, 15 }, { P::humanize, 30 }, { P::flexTune, 10 }, { P::formant, 1 } }),
        make ("EDM", "Future Bass Chop +12",       { { P::retuneSpeed, 0 }, { P::transpose, 12 }, { P::formant, 1 }, { P::throat, -30 } }),
        make ("EDM", "Deep House Natural",         { { P::retuneSpeed, 45 }, { P::humanize, 50 }, { P::flexTune, 30 }, { P::formant, 1 } }),
        make ("EDM", "Vocal Chop -12",             { { P::retuneSpeed, 0 }, { P::transpose, -12 }, { P::formant, 1 }, { P::throat, 40 } }),
        make ("EDM", "Big Room Vocoder Layer",     { { P::retuneSpeed, 0 }, { P::vocoderOn, 1 }, { P::vocoderMix, 40 }, { P::vocoderCarrier, 4 },
                                                     { P::vocoderBands, 24 }, { P::vocoderResponse, 10 }, { P::vocoderSibilance, 50 } }),
        make ("EDM", "Trance Gate Shimmer",        { { P::retuneSpeed, 10 }, { P::formant, 1 }, { P::vibShape, 3 }, { P::vibRate, 8 }, { P::vibPitch, 0 },
                                                     { P::vibAmplitude, 70 }, { P::vibOnsetDelay, 0 }, { P::vibOnsetRate, 20 } }),

        // ---- Trap ----------------------------------------------------------------------------
        make ("Trap", "Trap Hard Tune",            { { P::retuneSpeed, 0 }, { P::tracking, 40 }, { P::formant, 1 } }),
        make ("Trap", "Melodic Rap Light",         { { P::retuneSpeed, 15 }, { P::humanize, 25 }, { P::flexTune, 10 }, { P::formant, 1 } }),
        make ("Trap", "Melodic Rap Heavy",         { { P::retuneSpeed, 0 }, { P::humanize, 10 }, { P::tracking, 45 }, { P::formant, 1 } }),
        make ("Trap", "Rage Lead",                 { { P::retuneSpeed, 0 }, { P::classic, 1 }, { P::naturalVibrato, -12 }, { P::throat, -20 }, { P::formant, 1 } }),
        make ("Trap", "Ad-Lib Demon -12",          { { P::retuneSpeed, 0 }, { P::transpose, -12 }, { P::formant, 0 } }),
        make ("Trap", "Ad-Lib Chipmunk +12",       { { P::retuneSpeed, 0 }, { P::transpose, 12 }, { P::formant, 0 } }),

        // ---- Underground ---------------------------------------------------------------------
        make ("Underground", "Plugg Float",        { { P::retuneSpeed, 10 }, { P::humanize, 30 }, { P::formant, 1 }, { P::vibShape, 1 }, { P::vibRate, 5 },
                                                     { P::vibPitch, 15 }, { P::vibOnsetDelay, 200 }, { P::vibOnsetRate, 300 } }),
        make ("Underground", "Jerk Bounce",        { { P::retuneSpeed, 0 }, { P::classic, 1 }, { P::tracking, 35 } }),
        make ("Underground", "Digicore Glitch",    { { P::retuneSpeed, 0 }, { P::tracking, 10 }, { P::transpose, 3 }, { P::formant, 0 } }),
        make ("Underground", "Sigil Haze",         { { P::retuneSpeed, 5 }, { P::formant, 1 }, { P::throat, -30 }, { P::vibShape, 1 }, { P::vibRate, 6 },
                                                     { P::vibPitch, 25 }, { P::vibAmplitude, 20 }, { P::vibVariation, 40 } }),
        make ("Underground", "Lo-Fi Demon -7",     { { P::retuneSpeed, 0 }, { P::transpose, -7 }, { P::formant, 0 } }),

        // ---- Frost Children: pitched-up, hard-tuned sibling vocals over maximalist EDM ------
        make ("Frost Children", "Pitched Sibling +4", { { P::retuneSpeed, 0 }, { P::transpose, 4 }, { P::formant, 1 }, { P::throat, -35 } }),
        make ("Frost Children", "Speed Run Hard",     { { P::retuneSpeed, 0 }, { P::classic, 1 }, { P::tracking, 50 } }),
        make ("Frost Children", "Hearth Room Soft",   { { P::retuneSpeed, 25 }, { P::humanize, 40 }, { P::flexTune, 15 }, { P::formant, 1 } }),
        make ("Frost Children", "Bloghouse Shout",    { { P::retuneSpeed, 5 }, { P::tracking, 35 }, { P::mix, 85 }, { P::formant, 1 } }),
        make ("Frost Children", "Chipmunk Cover +7",  { { P::retuneSpeed, 0 }, { P::transpose, 7 }, { P::formant, 0 } }),

        // ---- 2hollis: hard-tuned belted melodies, rave/rage energy, high register ------------
        make ("2hollis", "Jello Belt",             { { P::retuneSpeed, 0 }, { P::naturalVibrato, -12 }, { P::tracking, 55 }, { P::formant, 1 } }),
        make ("2hollis", "Rave Scream",            { { P::retuneSpeed, 0 }, { P::classic, 1 }, { P::throat, -25 }, { P::formant, 1 } }),
        make ("2hollis", "Boy Ballad Soft",        { { P::retuneSpeed, 12 }, { P::humanize, 25 }, { P::flexTune, 5 }, { P::formant, 1 } }),
        make ("2hollis", "Octave Stack +12",       { { P::retuneSpeed, 0 }, { P::transpose, 12 }, { P::formant, 1 }, { P::mix, 50 } }),
        make ("2hollis", "Glide Melody",           { { P::retuneSpeed, 30 }, { P::formant, 1 }, { P::vibShape, 1 }, { P::vibRate, 6 }, { P::vibPitch, 18 },
                                                     { P::vibOnsetDelay, 300 } }),

        // ---- Underscores: glossy alt-pop, pitched "character" voices --------------------------
        make ("Underscores", "Wallsocket Gloss",   { { P::retuneSpeed, 10 }, { P::humanize, 30 }, { P::flexTune, 10 }, { P::formant, 1 } }),
        make ("Underscores", "Character Voice +5", { { P::retuneSpeed, 0 }, { P::transpose, 5 }, { P::formant, 1 }, { P::throat, -60 } }),
        make ("Underscores", "Fishmonger Glitch",  { { P::retuneSpeed, 0 }, { P::classic, 1 }, { P::tracking, 20 } }),
        make ("Underscores", "Narrator -5",        { { P::retuneSpeed, 5 }, { P::transpose, -5 }, { P::formant, 1 }, { P::throat, 50 } }),
        make ("Underscores", "Pop-Punk Hard",      { { P::retuneSpeed, 0 }, { P::humanize, 15 }, { P::formant, 1 } }),

        // ---- Charli XCX: deliberately audible Auto-Tune, PC Music-era pitched pop -------------
        make ("Charli XCX", "Brat Club",           { { P::retuneSpeed, 0 }, { P::humanize, 5 }, { P::tracking, 55 }, { P::formant, 1 } }),
        make ("Charli XCX", "365 Party Hard",      { { P::retuneSpeed, 0 }, { P::classic, 1 }, { P::naturalVibrato, -6 } }),
        make ("Charli XCX", "Vroom Vroom +5",      { { P::retuneSpeed, 0 }, { P::transpose, 5 }, { P::formant, 1 }, { P::throat, -50 } }),
        make ("Charli XCX", "Pop 2 Gloss",         { { P::retuneSpeed, 0 }, { P::formant, 1 }, { P::throat, -15 }, { P::vibShape, 1 }, { P::vibRate, 6 },
                                                     { P::vibPitch, 10 }, { P::vibOnsetDelay, 250 } }),
        make ("Charli XCX", "Sincere Ballad",      { { P::retuneSpeed, 20 }, { P::humanize, 35 }, { P::flexTune, 10 }, { P::formant, 1 } }),

        // ---- CHE: rage rap, Auto-Tune-aided baby-voice coos to mania, metallic and dark --------
        make ("CHE", "Rest in Bass Rage",          { { P::retuneSpeed, 0 }, { P::classic, 1 }, { P::tracking, 30 } }),
        make ("CHE", "Baby Voice +5",              { { P::retuneSpeed, 0 }, { P::transpose, 5 }, { P::formant, 1 }, { P::throat, -60 } }),
        make ("CHE", "Firework Falsetto",          { { P::retuneSpeed, 0 }, { P::naturalVibrato, -12 }, { P::throat, -35 }, { P::formant, 1 } }),
        make ("CHE", "Goth Mania -3",              { { P::retuneSpeed, 0 }, { P::transpose, -3 }, { P::formant, 1 }, { P::throat, 40 }, { P::vibShape, 4 },
                                                     { P::vibRate, 9 }, { P::vibPitch, 12 }, { P::vibVariation, 50 } }),

        // ---- tdf: the underground producer's jerk / plugg orbit (xaviersobased, d0llywood1, iayze)
        make ("tdf", "Hard Pitch",                 { { P::retuneSpeed, 0 }, { P::classic, 1 }, { P::tracking, 40 } }),
        make ("tdf", "Jerk Chant",                 { { P::retuneSpeed, 0 }, { P::throat, -20 }, { P::formant, 1 } }),
        make ("tdf", "Pluggnb Float",              { { P::retuneSpeed, 15 }, { P::humanize, 35 }, { P::formant, 1 }, { P::vibShape, 1 }, { P::vibRate, 5 },
                                                     { P::vibPitch, 12 } }),
        make ("tdf", "Sped-Up Hook +4",            { { P::retuneSpeed, 0 }, { P::transpose, 4 }, { P::formant, 0 } }),

        // ---- FakeMink: nonchalant, fuzzy, sugar-high electroclash rap ---------------------------
        make ("FakeMink", "Nonchalant Drift",      { { P::retuneSpeed, 30 }, { P::humanize, 40 }, { P::flexTune, 25 }, { P::formant, 1 } }),
        make ("FakeMink", "Sugar High +3",         { { P::retuneSpeed, 10 }, { P::transpose, 3 }, { P::formant, 1 }, { P::throat, -30 } }),
        make ("FakeMink", "Electroclash Snap",     { { P::retuneSpeed, 0 }, { P::classic, 1 } }),
        make ("FakeMink", "London Haze",           { { P::retuneSpeed, 20 }, { P::flexTune, 15 }, { P::formant, 1 }, { P::vibShape, 1 }, { P::vibRate, 4.5f },
                                                     { P::vibPitch, 10 }, { P::vibAmplitude, 15 } }),

        // ---- Daft Punk (switches the UI to the retro theme) ------------------------------------
        // One More Time: Romanthony's vocal through hard Auto-Tune (vintage, formants follow pitch).
        make ("Daft Punk", "One More Time",        { { P::retuneSpeed, 0 }, { P::classic, 1 }, { P::naturalVibrato, -12 }, { P::formant, 0 }, { P::tracking, 50 } }),
        // Harder, Better, Faster, Stronger: DigiTech Talker-style vocoder, saw carrier, snappy.
        make ("Daft Punk", "Harder Better Faster", { { P::retuneSpeed, 0 }, { P::classic, 1 }, { P::vocoderOn, 1 }, { P::vocoderMix, 100 }, { P::vocoderCarrier, 0 },
                                                     { P::vocoderBands, 16 }, { P::vocoderResponse, 6 }, { P::vocoderSibilance, 25 } }),
        // Around the World: talk-box robot voice on a synth carrier.
        make ("Daft Punk", "Around the World",     { { P::retuneSpeed, 0 }, { P::vocoderOn, 1 }, { P::vocoderMix, 100 }, { P::vocoderCarrier, 3 },
                                                     { P::vocoderBands, 24 }, { P::vocoderResponse, 12 }, { P::vocoderSibilance, 20 } }),
        // Digital Love: warm talk-box lead with a little of the real voice underneath.
        make ("Daft Punk", "Digital Love",         { { P::retuneSpeed, 0 }, { P::formant, 1 }, { P::vocoderOn, 1 }, { P::vocoderMix, 85 }, { P::vocoderCarrier, 3 },
                                                     { P::vocoderBands, 28 }, { P::vocoderResponse, 15 }, { P::vocoderSibilance, 35 } }),
        // Something About Us: soft, lush vocoder over a gently tuned voice.
        make ("Daft Punk", "Something About Us",   { { P::retuneSpeed, 15 }, { P::humanize, 20 }, { P::formant, 1 }, { P::vocoderOn, 1 }, { P::vocoderMix, 70 },
                                                     { P::vocoderCarrier, 4 }, { P::vocoderBands, 24 }, { P::vocoderResponse, 25 }, { P::vocoderSibilance, 40 } }),
        // Instant Crush: Julian Casablancas half-robot (vocoder + hard tune blended).
        make ("Daft Punk", "Instant Crush",        { { P::retuneSpeed, 0 }, { P::classic, 1 }, { P::vocoderOn, 1 }, { P::vocoderMix, 55 }, { P::vocoderCarrier, 0 },
                                                     { P::vocoderBands, 20 }, { P::vocoderResponse, 10 }, { P::vocoderSibilance, 35 } }),
        // Technologic: deep, clipped robot speech.
        make ("Daft Punk", "Technologic",          { { P::retuneSpeed, 0 }, { P::transpose, -7 }, { P::vocoderOn, 1 }, { P::vocoderMix, 100 }, { P::vocoderCarrier, 1 },
                                                     { P::vocoderBands, 16 }, { P::vocoderResponse, 5 }, { P::vocoderSibilance, 50 }, { P::vocoderFormant, -4 } }),
        // Television Rules the Nation: very low, dark robot voice.
        make ("Daft Punk", "Television Rules the Nation", { { P::retuneSpeed, 0 }, { P::transpose, -12 }, { P::vocoderOn, 1 }, { P::vocoderMix, 100 },
                                                     { P::vocoderCarrier, 0 }, { P::vocoderBands, 20 }, { P::vocoderResponse, 8 }, { P::vocoderFormant, -7 } }),
        // Robot Rock: buzzy, few-band Talker sound.
        make ("Daft Punk", "Robot Rock",           { { P::retuneSpeed, 0 }, { P::classic, 1 }, { P::vocoderOn, 1 }, { P::vocoderMix, 100 }, { P::vocoderCarrier, 2 },
                                                     { P::vocoderBands, 12 }, { P::vocoderResponse, 5 }, { P::vocoderSibilance, 30 } }),
        // Lose Yourself to Dance: robot choir layered under the voice.
        make ("Daft Punk", "Lose Yourself (Robot Choir)", { { P::retuneSpeed, 10 }, { P::formant, 1 }, { P::vocoderOn, 1 }, { P::vocoderMix, 60 },
                                                     { P::vocoderCarrier, 4 }, { P::vocoderBands, 24 }, { P::vocoderResponse, 18 } }),
        // Get Lucky: natural lead with a parallel talk-box backing robot.
        make ("Daft Punk", "Get Lucky (Robot Backing)", { { P::retuneSpeed, 20 }, { P::humanize, 25 }, { P::formant, 1 }, { P::vocoderOn, 1 }, { P::vocoderMix, 45 },
                                                     { P::vocoderCarrier, 3 }, { P::vocoderBands, 20 }, { P::vocoderResponse, 12 } }),
    };
    return presets;
}

juce::StringArray PresetManager::getBankNames()
{
    juce::StringArray banks;
    for (const auto& p : getFactoryPresets())
        banks.addIfNotAlreadyThere (p.bank);
    return banks;
}
