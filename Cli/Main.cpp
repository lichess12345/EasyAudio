// easyaudio-cli: EasyAudio's processor over a sound file, without a window,
// a plugin host or a sound card, as fast as the machine can.
//
// The result is as long as what went in and in time with it: the delay of
// the processing is taken away again.

#include "PluginProcessor.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <cstdio>
#include <memory>

namespace
{

void usage()
{
    std::fputs ("Usage: easyaudio-cli [options] INPUT OUTPUT.wav\n"
                "       easyaudio-cli --list-presets | --list-params\n"
                "\n"
                "INPUT is WAV, AIFF, FLAC or Ogg Vorbis; OUTPUT a WAV of the same length and\n"
                "sample rate.\n"
                "\n"
                "  --preset NAME|N   start from a preset, by its name or number (default: 0)\n"
                "  --set ID=VALUE    a setting, by its id and in its own unit; may be repeated\n"
                "  --bits 16|24|32   sample format, 32 is floating point (default: 24)\n"
                "  --quiet           no progress\n",
                stderr);
}

int fail (const juce::String& why)
{
    std::fprintf (stderr, "easyaudio-cli: %s\n", why.toRawUTF8());

    return 1;
}

int listPresets()
{
    ClarityAudioProcessor proc;

    for (int i = 0; i < proc.getNumPrograms(); ++i)
        std::printf ("%d\t%s\n", i, proc.getProgramName (i).toRawUTF8());

    return 0;
}

// Id, name, what it can be and its default, a tab between each
int listParams()
{
    ClarityAudioProcessor proc;

    for (auto* one : proc.getParameters())
    {
        auto* p = dynamic_cast<juce::RangedAudioParameter*> (one);

        if (p == nullptr)
            continue;

        const auto& range = p->getNormalisableRange();
        juce::String can = juce::String (range.start) + " - " + juce::String (range.end);

        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (p))
        {
            can.clear();

            for (int i = 0; i < choice->choices.size(); ++i)
                can << (i > 0 ? ", " : "") << i << " " << choice->choices[i];
        }

        std::printf ("%s\t%s\t%s\t%s\n", p->getParameterID().toRawUTF8(), p->getName (64).toRawUTF8(),
                     can.toRawUTF8(), juce::String (p->convertFrom0to1 (p->getDefaultValue())).toRawUTF8());
    }

    return 0;
}

int presetNumber (juce::AudioProcessor& proc, const juce::String& wanted)
{
    if (wanted.isNotEmpty() && wanted.containsOnly ("0123456789"))
        return wanted.getIntValue() < proc.getNumPrograms() ? wanted.getIntValue() : -1;

    for (int i = 0; i < proc.getNumPrograms(); ++i)
        if (proc.getProgramName (i).equalsIgnoreCase (wanted))
            return i;

    return -1;
}

}

int main (int argc, char** argv)
{
    // (the processor wants a message thread, not a display)
    juce::ScopedJuceInitialiser_GUI init;
    juce::StringArray files;
    juce::StringArray settings;
    juce::String preset;
    int bits = 24;
    bool quiet = false;

    for (int i = 1; i < argc; ++i)
    {
        const auto arg = juce::String::fromUTF8 (argv[i]);
        const bool more = i + 1 < argc;

        if (arg == "--help" || arg == "-h")
        {
            usage();

            return 0;
        }

        if (arg == "--list-presets")
            return listPresets();

        if (arg == "--list-params")
            return listParams();

        if (arg == "--quiet")
            quiet = true;
        else if (arg == "--preset" && more)
            preset = juce::String::fromUTF8 (argv[++i]);
        else if (arg == "--set" && more)
            settings.add (juce::String::fromUTF8 (argv[++i]));
        else if (arg == "--bits" && more)
            bits = juce::String (argv[++i]).getIntValue();
        else if (arg.startsWith ("--"))
            return fail ("unknown or unfinished option " + arg);
        else
            files.add (arg);
    }

    if (files.size() != 2 || (bits != 16 && bits != 24 && bits != 32))
    {
        usage();

        return 2;
    }

    const auto here = juce::File::getCurrentWorkingDirectory();
    const auto from = here.getChildFile (files[0]);
    const auto to = here.getChildFile (files[1]);

    if (from == to)
        return fail ("the output cannot be the input");

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (from));

    if (reader == nullptr)
        return fail ("cannot read " + files[0]);

    if (reader->numChannels > 2)
        return fail ("only mono and stereo are supported");

    const int block = 512;
    const double rate = reader->sampleRate;
    ClarityAudioProcessor proc;
    proc.setNonRealtime (true);
    proc.setPlayConfigDetails (2, 2, rate, block);

    if (preset.isNotEmpty())
    {
        const int n = presetNumber (proc, preset);

        if (n < 0)
            return fail ("no preset " + preset + " (see --list-presets)");

        proc.setCurrentProgram (n);
    }

    for (const auto& one : settings)
    {
        const auto id = one.upToFirstOccurrenceOf ("=", false, false);
        const auto value = one.fromFirstOccurrenceOf ("=", false, false).trim();
        auto* p = proc.apvts.getParameter (id);

        if (p == nullptr)
            return fail ("no setting " + id + " (see --list-params)");

        if (value.isEmpty() || ! value.containsOnly ("0123456789.-+eE"))
            return fail ("not a number: " + one);

        p->setValueNotifyingHost (p->convertTo0to1 (value.getFloatValue()));
    }

    // (after the settings: the delay depends on them)
    proc.prepareToPlay (rate, block);
    const juce::int64 delay = proc.getLatencySamples();
    const juce::int64 length = reader->lengthInSamples;

    // Written beside the output and moved there when it is whole
    juce::TemporaryFile part (to);
    std::unique_ptr<juce::AudioFormatWriter> writer;

    {
        auto stream = part.getFile().createOutputStream();

        if (stream == nullptr)
            return fail ("cannot write " + files[1]);

        juce::WavAudioFormat wav;
        writer.reset (wav.createWriterFor (stream.get(), rate, 2, bits, {}, 0));

        if (writer == nullptr)
            return fail ("cannot write WAV at this sample rate");

        // (the writer has it now)
        stream.release();
    }

    juce::AudioBuffer<float> sound (2, block);
    juce::MidiBuffer midi;
    int said = -1;

    for (juce::int64 at = 0; at < length + delay; at += block)
    {
        // Past its end the input is silent, for what is still on its way
        sound.clear();
        const int there = (int) juce::jlimit ((juce::int64) 0, (juce::int64) block, length - at);

        if (there > 0)
            reader->read (&sound, 0, there, at, true, true);

        midi.clear();
        proc.processBlock (sound, midi);
        const int skip = (int) juce::jlimit ((juce::int64) 0, (juce::int64) block, delay - at);
        const int keep = (int) juce::jmin ((juce::int64) (block - skip), length + delay - at - skip);

        if (keep > 0 && ! writer->writeFromAudioSampleBuffer (sound, skip, keep))
            return fail ("cannot write " + files[1]);

        const int done = (int) (100 * juce::jmin (at + block, length + delay) / juce::jmax ((juce::int64) 1, length + delay));

        if (! quiet && done != said)
        {
            std::fprintf (stderr, "\r%d%%", done);
            said = done;
        }
    }

    if (! quiet)
        std::fputs ("\n", stderr);

    writer.reset();
    proc.releaseResources();

    return part.overwriteTargetFileWithTemporary() ? 0 : fail ("cannot write " + files[1]);
}
