// Shared plumbing for midi note input: the event queue, note/pad lookups and
// live recording. The playing policy is in MidiNoteInput.cc.
#include "GrooveBox.h"
#include "hardware/sync.h"

void GrooveBox::QueueMidiNote(uint8_t channel, uint8_t note, uint8_t velocity, bool on)
{
    // called from the din uart irq and from the usb task on the main loop, so
    // keep the irq out while the slot is claimed
    uint32_t irq = save_and_disable_interrupts();
    uint8_t next = (midiInHead + 1) % MIDI_IN_QUEUE_SIZE;
    if(next != midiInTail)
    {
        midiInQueue[midiInHead] = {channel, note, velocity, on};
        midiInHead = next;
    }
    else if(!on)
    {
        // full: never drop a note off, overwrite the newest event instead so a
        // held note can't hang
        uint8_t last = (midiInHead + MIDI_IN_QUEUE_SIZE - 1) % MIDI_IN_QUEUE_SIZE;
        midiInQueue[last] = {channel, note, velocity, on};
    }
    restore_interrupts(irq);
}

void GrooveBox::ProcessMidiInQueue()
{
    // bounded per audio block so a big burst can't blow the render deadline
    for(int i=0;i<8 && midiInTail != midiInHead;i++)
    {
        MidiInEvent e = midiInQueue[midiInTail];
        midiInTail = (midiInTail + 1) % MIDI_IN_QUEUE_SIZE;
        if(e.on)
            HandleMidiNoteOn(e.channel, e.note, e.velocity);
        else
            HandleMidiNoteOff(e.channel, e.note);
    }
}

int8_t GrooveBox::PadForNote(uint8_t voice, int16_t internalNote)
{
    int8_t octave = patterns[voice].GetOctave();
    for(int k=0;k<16;k++)
    {
        if(songData.GetNote(k, octave) == internalNote)
            return k;
    }
    return -1;
}

uint8_t GrooveBox::MidiNoteToKey(uint8_t voice, int16_t internalNote)
{
    VoiceData &v = patterns[voice];
    if(v.GetInstrumentType() == INSTRUMENT_SAMPLE && v.GetSampler() != SAMPLE_PLAYER_PITCH)
    {
        // slice modes: C1 (midi 36) is slice 1, then up chromatically, wrapping
        // every 16 like a drum rack. internal notes are midi + 12
        int slice = (internalNote - 48) % 16;
        if(slice < 0) slice += 16;
        return (uint8_t)slice;
    }
    int8_t pad = PadForNote(voice, internalNote);
    return pad < 0 ? 0 : (uint8_t)pad;
}

void GrooveBox::LiveRecordNote(uint8_t voice, uint8_t key, int16_t internalNote, bool auditioned)
{
    if(!IsPlaying())
        return;
    if(internalNote < 0) internalNote = 0;
    if(internalNote > 127) internalNote = 127;
    uint8_t pattern = GetCurrentPattern();
    uint16_t len = patterns[voice].GetLength(pattern);
    if(len == 0)
        return;
    int ticks = getTickCountForRateIndex((patterns[voice].GetRateForPattern(pattern)*7)>>8);
    // beatCounter counts pulses since this track's last step fired; 0 means the
    // next pulse fires the next step
    int elapsed = beatCounter[voice] == 0 ? ticks : beatCounter[voice];
    uint16_t next = patternStep[voice] % len;
    uint16_t prev = next == 0 ? len - 1 : next - 1;
    uint16_t step = prev;
    if(elapsed*2 >= ticks)
    {
        step = next;
        if(auditioned)
            liveSkipStep[voice] = next;
    }
    patterns[voice].SetNoteForPattern(pattern, step, (0x7f&internalNote)|0x80);
    patterns[voice].GetKeysForPattern(pattern)[step] = key;
}

void GrooveBox::FormatNoteName(int16_t internalNote, char *str)
{
    static const char *names[12] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    // internal pitch is 12 above midi, so internal 72 is midi 60, C4
    int n = internalNote - 12;
    if(n < 0) n = 0;
    sprintf(str, "%s%i", names[n%12], n/12 - 1);
}
