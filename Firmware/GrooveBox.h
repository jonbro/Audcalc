#ifndef GROOVEBOX_H_
#define GROOVEBOX_H_

#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/time.h"
#include "pico/rand.h"

#include "Instrument.h"
extern "C" {
  #include "ssd1306.h"
}
#include "q15.h"
#include "Midi.h"
#include "Serializer.h"
#include "hardware.h"
#include "voice_data.h"
#include "SongData.h"
#include "audio/resources.h"
#include "Reverb2.h"
#include "Delay.h"
#include "MidiParamMapper.h"
#include "MidiVoice.h"
#include "GlobalData.pb.h"
#include "USBSerialDevice.h"

#define VOICE_COUNT 8

class GrooveBox {
 public:
  void init(uint32_t *_color);
  void OnKeyUpdate(uint key, bool pressed);
  bool GetTrigger(uint voice, uint step, uint8_t &note, uint8_t &key);
  void UpdateDisplay(ssd1306_t *p);
  void LowBatteryDisplay(ssd1306_t *p);
  void OnAdcUpdate(uint16_t a, uint16_t b);
  void SetGlobalParameter(uint8_t a, uint8_t b, bool setA, bool setB);
  bool IsPlaying();
  int GetNote();
  void OnMidiNote(int noteVal);
  void OnMidiSync();
  void OnMidiStart();
  void OnMidiStop();
  void OnMidiContinue();
  void OnMidiPosition(uint16_t);
  void Render(int16_t* output_buffer, int16_t* input_buffer, size_t size);
  uint8_t GetInstrumentParamA(int voice);
  uint8_t GetInstrumentParamB(int voice);
  void Serialize();
  void Deserialize(); 
  void FinishRecording();
  void DrainRecording(); // called on core1 to flush record blocks to flash
  int GetLostLockCount();
  void PrintLostLockData();
  Instrument instruments[VOICE_COUNT];
  MidiVoice midiVoices[16];
  int CurrentStep = 0;
  uint8_t currentVoice = 0;
  bool recording = false;
  uint32_t recordingLength;
  bool erasing = false;
  bool playThroughEnabled = false;
  uint8_t GetCurrentPattern()
  {
    return playingPattern;//patternChain[chainStep];
  }

  void ResetADCLatch()
  {
    paramSetA = paramSetB = false;
  }
  void ResetPatternOffset();
  void OnCCChanged(uint8_t cc, uint8_t newValue);
  // incoming midi notes (din irq or usb), queued and handled on the audio loop
  void QueueMidiNote(uint8_t channel, uint8_t note, uint8_t velocity, bool on);
  static int getTickCountForRateIndex(int rate)
  {
    switch(rate)
    {
      case 0: // 2x
        return 12;
      case 1: // 3/2x
        return 16;
        break;
      case 2: // 1x
        return 24;
        break;
      case 3: // 3/4x
        return 32;
        break;
      case 4: // 1/2x
        return 48;
        break;
      case 5: // 1/4x
        return 96;
        break;
      case 6: // 1/8x
        return 192;
        break;
      case 7: // 24ppq
        return 4;
      case 8: // 24ppq
        return 96;
    }
    return 24;
  }
 private:
  // ---- midi note input ----
  // the policy (envelopes, polyphony, ui, recording) lives in MidiNoteInput.cc,
  // which is the file that differs between the prototype branches
  struct MidiInEvent { uint8_t channel; uint8_t note; uint8_t velocity; bool on; };
  static constexpr int MIDI_IN_QUEUE_SIZE = 32;
  MidiInEvent midiInQueue[MIDI_IN_QUEUE_SIZE];
  volatile uint8_t midiInHead = 0, midiInTail = 0;
  void ProcessMidiInQueue();
  void HandleMidiNoteOn(uint8_t channel, uint8_t note, uint8_t velocity);
  void HandleMidiNoteOff(uint8_t channel, uint8_t note);
  // left panel overlay, return true when it drew (replaces the Snd/Pat text)
  bool DrawMidiOverlay(ssd1306_t *p);
  // per grid pad led hook, step is 0-15, led is the color index
  void MidiLedForStep(int step, int led);
  // the pad (0-15) whose scale note matches, or the sample slice for slice
  // mode sample tracks; 0 when nothing matches
  uint8_t MidiNoteToKey(uint8_t voice, int16_t internalNote);
  // the pad whose scale note matches exactly, -1 if none
  int8_t PadForNote(uint8_t voice, int16_t internalNote);
  // write a note into the playing pattern at the nearest step. When the note
  // was already heard live and lands on the upcoming step, that step's
  // playback is skipped once so it doesn't double
  void LiveRecordNote(uint8_t voice, uint8_t key, int16_t internalNote, bool auditioned);
  int16_t liveSkipStep[16];
  static void FormatNoteName(int16_t internalNote, char *str);
  void LowBatteryDisplayInternal(ssd1306_t *p);
  void SaveAndShutdown();
  USBSerialDevice *usbSerialDevice;
  MidiParamMapper midiMap;
  int8_t needsInitialADC = 30; 
  void SerializeToSerial();
  void DeserializeFromSerial();
  void TriggerInstrument(uint8_t key, int16_t midi_note, uint8_t step, uint8_t pattern, bool livePlay, VoiceData &voiceData, int channel);
  void TriggerInstrumentMidi(int16_t midi_note, uint8_t step, uint8_t pattern, VoiceData &voiceData, int channel);
  void CalculateTempoIncrement();
  void StartPlaying();
  void StartWaitingForSync();
  void ContinuePlaying();
  void StopPlaying();
  void OnTempoPulse(bool advanceOnly = false);
  // ticks the per instrument clock (midi note off countdowns, retriggers)
  void PulseInstruments();
  // number of samples we will wait for a sequencer pulse before assuming the
  // clock has stalled and taking over with the free running instrument clock
  uint32_t GetInstrumentClockTimeoutSamples();
  uint GetRemainingRecordingBytes();
  uint8_t voiceCounter = 0;
  uint8_t instrumentParamA[8];
  uint8_t instrumentParamB[8];
  int needsNoteTrigger = -1;
  int drawY = 0;
  uint16_t drawCount = 0;
  int lastNotePlayed = 60;
  uint8_t lastKeyPlayed = 0;
  bool paramSetA, paramSetB;
  uint32_t tempoPhaseIncrement = 0, tempoPhase = 0;
  // free running clock so midi note offs and retriggers keep advancing at the
  // current sequencer rate even when the transport is stopped or an external
  // sync has gone quiet
  uint32_t instrumentClockPhase = 0;
  uint32_t samplesSinceSequencerPulse = 0;
  uint8_t beatCounter[20] = {0};

  bool swingOdd = false;
  struct SwingEntry {
      int8_t  ticks = -1;
      uint8_t key;
      int16_t midi_note;
      uint8_t step;
      uint8_t pattern;
      int     channel;
  };
  static constexpr int SWING_QUEUE_SIZE = 16;
  SwingEntry swingQueue[SWING_QUEUE_SIZE];

  bool playing = false;
  bool waitingForSync = false;
  bool writing = false;
  bool holdingWrite = false;
  bool holdingEscape = false;
  bool holdingMute = false;
  bool holdingArm = false;
  uint8_t recordingTarget = 0;
  int clearTime = -1;
  int shutdownTime = -1;
  int powerHoldTime = -1;
  bool liveWrite = false;
  bool soundSelectMode = false;
  bool patternSelectMode = false;
  bool paramSelectMode = false;
  
  // used for midi learn mode
  int16_t lastEditedParam = -1;
  
  bool selectedGlobalParam = false;
  uint8_t param = 5;
  uint32_t *color;
  uint16_t hadTrigger = 0;
  // defaults to allow all playback
  uint16_t allowPlayback = 0xffff;
  // each sound can be on a different step through the pattern, we should track these
  uint8_t patternStep[17] = {0};

  // for tracking how many times we've looped through a pattern
  uint8_t patternLoopCount[16] = {0};

  uint32_t framesSinceLastTouch = 0;
  // the page we are currently editing for each sound
  // clamped to the length of this pattern / sound
  uint8_t editPage[16] = {0};
  uint8_t playingPattern = 0;
  int patternChain[16] = {0};
  int8_t voiceChannel[16] = {-1};
  
  int patternChainLength = 1;
  int chainStep = 0;
  bool nextPatternSelected = false;
  uint8_t storingParamLockForStep = 0;
  bool parameterLocked;
  VoiceData patterns[16];
  VoiceData *Editing;
  VoiceData *Playing;
  SongData songData;
  Midi midi;
  uint16_t nextTrigger = 0;
  uint8_t lastAdcValA = 0;
  uint8_t lastAdcValB = 0;
  uint16_t AdcInterpolatedA = 0;
  uint16_t AdcInterpolatedB = 0;
  Delay delay;
  Reverb2 verb;
  ffs_file files[16];
  int64_t renderTime = 0;
  int64_t sampleCount = 0;
  GlobalData globalData = GlobalData_init_zero;
};

extern GrooveBox *groovebox; // used for the midi callbacks

#endif // GROOVEBOX_H_