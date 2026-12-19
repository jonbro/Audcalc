// Midi note input policy. Base version: notes play the selected track like a
// pad press. The prototype branches replace this file.
#include "GrooveBox.h"

void GrooveBox::HandleMidiNoteOn(uint8_t channel, uint8_t note, uint8_t velocity)
{
    int16_t internalNote = note + 12;
    TriggerInstrument(MidiNoteToKey(currentVoice, internalNote), internalNote, 0, GetCurrentPattern(), true, patterns[currentVoice], currentVoice);
}

void GrooveBox::HandleMidiNoteOff(uint8_t channel, uint8_t note)
{
}

bool GrooveBox::DrawMidiOverlay(ssd1306_t *p)
{
    return false;
}

void GrooveBox::MidiLedForStep(int step, int led)
{
}
