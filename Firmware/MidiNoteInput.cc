// Notes from a midi keyboard play the selected track as a mono synth: the last
// key wins, overlapping keys glide without restriking, and the envelopes hold
// after their attack until the key is let go. Nothing is recorded.
#include "GrooveBox.h"

#define MAX_HELD_NOTES 10
#define NOTE_NAME_MS 1000

extern const char *rootStrings[12]; // SongData.cc

static uint8_t held[MAX_HELD_NOTES]; // oldest first, the last one is sounding
static uint8_t heldCount = 0;
static uint8_t lastVelocity = 0;
static uint8_t lastNote = 0;
static uint32_t lastNoteMs = 0;
// what the held notes are playing on, which can stop being the selected track
static Instrument *instrument = NULL;
static uint8_t track = 0;

// called from the uart irq and the usb task, velocity 0 is a note off
void GrooveBox::OnMidiNote(uint8_t note, uint8_t velocity)
{
    // midi tracks send 12 below the internal note, so receive 12 above
    MidiNote event = {(uint8_t)(note + 12), velocity};
    if(event.note < 128)
        queue_try_add(&midiNotes, &event);
}

// called once per audio block, when no instrument is rendering
void GrooveBox::ProcessMidiNotes()
{
    MidiNote event;
    // a few at a time, so a burst of notes can't hold up the audio
    for(int i=0;i<8 && queue_try_remove(&midiNotes, &event);i++)
    {
        uint8_t note = event.note;
        lastNoteMs = to_ms_since_boot(get_absolute_time());
        bool wasSounding = heldCount > 0 && held[heldCount-1] == note;
        int kept = 0;
        for(int j=0;j<heldCount;j++)
        {
            if(held[j] != note)
                held[kept++] = held[j];
        }
        heldCount = kept;

        if(event.velocity == 0)
        {
            // with the gate closed, a step or pad has taken over the instrument
            if(!wasSounding || !instrument->IsGateOpen())
                continue;
            if(heldCount > 0)
                PlayHeldNote();
            else
                instrument->Release();
            continue;
        }

        lastNote = note;
        lastVelocity = event.velocity;
        if(patterns[currentVoice].GetInstrumentType() == INSTRUMENT_MIDI)
        {
            midiVoices[currentVoice].NoteOn(0, note, 0, GetCurrentPattern(), true, patterns[currentVoice]);
            continue;
        }
        if(instrument == NULL || track != currentVoice)
        {
            if(instrument != NULL)
            {
                instrument->Release();
                instrument->pitchBend = 0;
            }
            heldCount = 0;
            track = currentVoice;
            instrument = &instruments[track%4+(track/8)*4]; // as in TriggerInstrument
        }
        if(heldCount == MAX_HELD_NOTES)
            memmove(held, held+1, --heldCount);
        held[heldCount++] = note;
        PlayHeldNote();
    }
    if(instrument != NULL)
        instrument->pitchBend = midiPitchBend;
}

void GrooveBox::PlayHeldNote()
{
    VoiceData &voice = patterns[track];
    uint8_t note = lastNote = held[heldCount-1];
    if(voice.GetInstrumentType() == INSTRUMENT_MACRO && instrument->IsGateOpen())
    {
        instrument->GlideTo(note, voice);
        return;
    }
    // on sliced samples C1 plays the first slice
    bool sliced = voice.GetInstrumentType() == INSTRUMENT_SAMPLE && voice.GetSampler() != SAMPLE_PLAYER_PITCH;
    instrument->NoteOn(sliced ? note%16 : 0, note, 0, GetCurrentPattern(), true, voice, true, lastVelocity);
    voiceChannel[instrument - instruments] = track;
}

bool GrooveBox::IsMidiNoteHeld(uint8_t note)
{
    return memchr(held, note, heldCount) != NULL;
}

// the note to show on screen, false if there hasn't been any midi input lately
bool GrooveBox::GetMidiNoteName(char *str)
{
    bool holding = heldCount > 0 && instrument->IsGateOpen();
    if(lastNote == 0 || (!holding && to_ms_since_boot(get_absolute_time()) - lastNoteMs > NOTE_NAME_MS))
        return false;
    sprintf(str, "%s%i", rootStrings[lastNote%12], lastNote/12 - 2);
    return true;
}
