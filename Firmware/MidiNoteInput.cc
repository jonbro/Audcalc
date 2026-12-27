// mono midi keyboard input on selected track (not recorded): last key wins,
// overlapping keys glide without retriggering, envelopes hold after attack until release
#include "GrooveBox.h"

#define MAX_HELD_NOTES 10
#define NOTE_NAME_MS 1000

extern const char *rootStrings[12]; // SongData.cc

static uint8_t held[MAX_HELD_NOTES]; // oldest first; last is sounding
static uint8_t heldCount = 0;
static uint8_t lastVelocity = 0;
static uint8_t lastNote = 0;
static uint32_t lastNoteMs = 0;
// target playing held notes (may no longer be the selected track)
static Instrument *instrument = NULL;
static uint8_t track = 0;

// called from uart irq and usb task; velocity 0 is note off
void GrooveBox::OnMidiNote(uint8_t note, uint8_t velocity)
{
    // midi tracks send 12 below internal notes, so add 12
    MidiNote event = {(uint8_t)(note + 12), velocity};
    if(event.note < 128)
        queue_try_add(&midiNotes, &event);
}

// once per audio block, while no instrument is rendering
void GrooveBox::ProcessMidiNotes()
{
    MidiNote event;
    // cap per block so note bursts don't stall audio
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
            // closed gate means a step or pad took over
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

// formats displayed note name; returns false if no recent midi input
bool GrooveBox::GetMidiNoteName(char *str)
{
    bool holding = heldCount > 0 && instrument->IsGateOpen();
    if(lastNote == 0 || (!holding && to_ms_since_boot(get_absolute_time()) - lastNoteMs > NOTE_NAME_MS))
        return false;
    sprintf(str, "%s%i", rootStrings[lastNote%12], lastNote/12 - 2);
    return true;
}
