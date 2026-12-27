// Midi note input policy - PROTOTYPE B: "mono synth"
//
// The selected track becomes a monophonic, gated synth:
// - any channel plays the selected track
// - AHD: the envelopes hold at the top of the attack for as long as the key is
//   down, then run their decay on release (the decay param is the release)
// - mono with a note stack: last note wins, overlapping notes slide legato
//   (no restrike, uses the track's portamento), letting go of the top note
//   drops back to the one still held
// - velocity sets the level
// - performance only: nothing is written into the pattern, live write or not
// - ui: held keys light up on the pads that play that note in the current
//   scale. While a key is held and for a moment after the last midi input, the
//   screen shows the sounding note, how many are held and a level meter.
//   Sequencer steps and pads never bring it up
// Midi tracks pass notes on to their midi voice as before (fixed gate length).
#include "GrooveBox.h"
#include "m6x118pt7b.h"

#define NOTE_STACK_SIZE 10

static int16_t heldNotes[NOTE_STACK_SIZE];
static uint8_t heldVelocity[NOTE_STACK_SIZE];
static uint8_t heldCount = 0;
// which instrument / track the held phrase is playing on. Kept so that a
// release still goes to the right place after the selected track changes
static int8_t monoInstrument = -1;
static uint8_t monoTrack = 0;
static int16_t soundingNote = -1;
// track the display is about, midi tracks included (monoTrack skips those)
static uint8_t shownTrack = 0;
static uint32_t lastMidiMs = 0;
#define MIDI_DISPLAY_MS 1000

static void RemoveHeld(int16_t note)
{
    for(int i=0;i<heldCount;i++)
    {
        if(heldNotes[i] != note)
            continue;
        for(int j=i;j<heldCount-1;j++)
        {
            heldNotes[j] = heldNotes[j+1];
            heldVelocity[j] = heldVelocity[j+1];
        }
        heldCount--;
        return;
    }
}

void GrooveBox::HandleMidiNoteOn(uint8_t channel, uint8_t note, uint8_t velocity)
{
    int16_t internalNote = note + 12;
    if(internalNote > 127)
        return;
    lastMidiMs = to_ms_since_boot(get_absolute_time());
    shownTrack = currentVoice;
    VoiceData &voice = patterns[currentVoice];
    if(voice.GetInstrumentType() == INSTRUMENT_MIDI)
    {
        midiVoices[currentVoice].NoteOn(0, internalNote, 0, GetCurrentPattern(), true, voice);
        soundingNote = internalNote;
        return;
    }
    // same pairing of tracks to instruments the sequencer uses
    int8_t inst = currentVoice%4+(currentVoice/8)*4;
    if(inst != monoInstrument && monoInstrument >= 0 && instruments[monoInstrument].IsGateOpen())
    {
        // the selected track changed mid phrase, let the old one go
        instruments[monoInstrument].Release();
        heldCount = 0;
    }
    RemoveHeld(internalNote);
    if(heldCount == NOTE_STACK_SIZE)
    {
        // drop the oldest
        RemoveHeld(heldNotes[0]);
    }
    heldNotes[heldCount] = internalNote;
    heldVelocity[heldCount] = velocity;
    heldCount++;

    Instrument &instrument = instruments[inst];
    // legato only while our own gate is still open: if a sequencer step took
    // the instrument over, strike a fresh note
    if(heldCount > 1 && inst == monoInstrument && instrument.IsGateOpen()
        && voice.GetInstrumentType() == INSTRUMENT_MACRO)
    {
        instrument.Legato(internalNote, voice);
    }
    else
    {
        instrument.NoteOn(MidiNoteToKey(currentVoice, internalNote), internalNote, 0, GetCurrentPattern(), true, voice, true, velocity);
        voiceChannel[inst] = currentVoice;
    }
    monoInstrument = inst;
    monoTrack = currentVoice;
    soundingNote = internalNote;
}

void GrooveBox::HandleMidiNoteOff(uint8_t channel, uint8_t note)
{
    int16_t internalNote = note + 12;
    lastMidiMs = to_ms_since_boot(get_absolute_time());
    bool wasTop = heldCount > 0 && heldNotes[heldCount-1] == internalNote;
    RemoveHeld(internalNote);
    if(monoInstrument < 0 || !wasTop)
        return;
    Instrument &instrument = instruments[monoInstrument];
    // the sequencer took the instrument over, nothing of ours left to release
    if(!instrument.IsGateOpen())
        return;
    if(heldCount > 0)
    {
        // fall back to the note still held, without restriking
        soundingNote = heldNotes[heldCount-1];
        VoiceData &voice = patterns[monoTrack];
        if(voice.GetInstrumentType() == INSTRUMENT_MACRO)
            instrument.Legato(soundingNote, voice);
        else // samples restrike (slice / pitch follows the key)
            instrument.NoteOn(MidiNoteToKey(monoTrack, soundingNote), soundingNote, 0, GetCurrentPattern(), true, voice, true, heldVelocity[heldCount-1]);
    }
    else
    {
        instrument.Release();
    }
}

bool GrooveBox::DrawMidiOverlay(ssd1306_t *p)
{
    // Only midi input shows this. The instrument is shared with the sequencer and
    // the pads, so whether it's sounding says nothing: go by our own gate, which
    // closes as soon as anything else takes the instrument over
    bool holding = heldCount > 0 && monoInstrument >= 0 && instruments[monoInstrument].IsGateOpen();
    bool recent = to_ms_since_boot(get_absolute_time()) - lastMidiMs < MIDI_DISPLAY_MS;
    if(soundingNote < 0 || (!holding && !recent))
        return false;
    char str[16];
    sprintf(str, "Snd %i", shownTrack+1);
    ssd1306_draw_string_gfxfont(p, 3, 12, str, true, 1, 1, &m6x118pt7b);
    char name[8];
    FormatNoteName(soundingNote, name);
    if(heldCount > 1)
        sprintf(str, "%s +%i", name, heldCount-1);
    else
        sprintf(str, "%s", name);
    ssd1306_draw_string_gfxfont(p, 3, 17+10, str, true, 1, 1, &m6x118pt7b);
    // level meter along the bottom: the amplitude envelope, so the held
    // plateau and the release are visible. Skipped once a step or pad has taken
    // the instrument, that level isn't ours
    if(monoInstrument >= 0 && instruments[monoInstrument].IsMidiNote())
    {
        int w = (instruments[monoInstrument].GetEnvLevel() * 44) >> 16;
        if(w > 0)
            ssd1306_draw_square(p, 1, 30, w, 2);
        if(instruments[monoInstrument].IsGateOpen())
            ssd1306_draw_square(p, 44, 28, 2, 4); // gate open marker
    }
    return true;
}

void GrooveBox::MidiLedForStep(int step, int led)
{
    if(heldCount == 0)
        return;
    int8_t octave = patterns[currentVoice].GetOctave();
    int16_t padNote = songData.GetNote(step, octave);
    for(int i=0;i<heldCount;i++)
    {
        if(heldNotes[i] == padNote)
        {
            // the top (sounding) note is brighter
            color[led] = i == heldCount-1 ? urgb_u32(255, 120, 0) : urgb_u32(120, 50, 0);
            return;
        }
    }
}
