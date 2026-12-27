#pragma once

#include "audio/macro_oscillator.h"
#include "q15.h"
#include "audio/svf.h"
#include "Midi.h"
#include "audio/settings.h"
#include "ADSREnvelope.h"
#include "filesystem.h"
#include "voice_data.h"
#include "SongData.h"
#include "SequencedVoice.h"
using namespace braids;

enum InstrumentParameter {
  INSTRUMENT_PARAM_MACRO_TIMBRE,
  INSTRUMENT_PARAM_MACRO_MODULATION
};
enum EnvelopeSegment {
  ENV_SEGMENT_ATTACK = 0,
  ENV_SEGMENT_HOLD = 1,
  ENV_SEGMENT_DECAY = 2,
  ENV_SEGMENT_COMPLETE = 3,
  ENV_NUM_SEGMENTS,
};

enum LoopMode {
  INSTRUMENT_LOOPMODE_NONE,
  INSTRUMENT_LOOPMODE_FWD,
};

enum SamplePlaybackSegment {
  SMP_PLAYING = 0,
  SMP_COMPLETE = 1,
  SMP_NUM_SEGMENTS,
};

class Instrument : public SequencedVoice
{
    public:
        void Init(Midi *_midi, int16_t *temp_buffer);
        void SetOscillator(uint8_t oscillator);
        void Render(const uint8_t* sync,int16_t* buffer,size_t size);
        void RenderGlobal(const uint8_t* sync,int16_t* buffer,size_t size);
        void SetParameter(uint8_t param, uint8_t value);
        // gate: hold both envelopes at the top of their attack until Release()
        // (used for notes played from a midi keyboard). velocity scales the note's
        // level, 127 is unity
        void NoteOn(uint8_t key, int16_t midinote, uint8_t step, uint8_t pattern, bool livePlay, VoiceData &voiceData, bool gate = false, uint8_t velocity = 127);
        // close the gate opened by a gated NoteOn, both envelopes go to decay
        void Release();
        // move a sounding note to a new pitch without restriking it (mono legato).
        // Glides if the track has portamento set
        void Legato(int16_t midinote, VoiceData &voiceData);
        // true while a gated note is still being held
        bool IsGateOpen() { return gateOpen; }
        // true if the last note struck was a gated (midi) one, released or not
        bool IsMidiNote() { return midiNote; }
        // 0..65535, the amplitude envelope's current level (for meters)
        uint16_t GetEnvLevel() { return lastenvval; }
        void SetAHD(uint32_t attackTime, uint32_t holdTime, uint32_t decayTime);
        bool IsPlaying();
        void UpdateVoiceData(VoiceData &voiceData);
        void SetType(InstrumentType type)
        {
          instrumentType = type;
          if(type == INSTRUMENT_DRUMS)
            osc.set_shape(MACRO_OSC_SHAPE_KICK);
        }
        q15_t GetPan()
        {
          return panWithMods;
        }
        void GetParamString(uint8_t param, char *str);
        void TempoPulse();
        void ClearRetriggers();
        MacroOscillator osc;
        uint8_t delaySend = 0;
        uint8_t reverbSend = 0;
        SongData *songData;
        q15_t pWithMods;

    private:
        void Retrigger();
        q15_t GetLfoState();
        q15_t GetRawLfoValue();
        // input value should be left shifted 7 eg: ComputePhaseIncrement(60 << 7);
        uint32_t ComputePhaseIncrement(int16_t midi_pitch);
        // Portamento glide time as a phase increment for portamentoEnv, from a
        // glide length in twenty-fourths of a sequencer step at the current tempo.
        uint32_t ComputePortamentoIncrement(uint16_t twentyFourths, VoiceData &voiceData);
        uint32_t phase_;
        uint32_t envPhase;
        int16_t lastSample;
        uint8_t microFade;
        EnvelopeSegment currentSegment;
        uint8_t attackTime, holdTime, decayTime;
        int8_t envTimbre = 0, envColor = 0;
        int8_t octave = 0;
        Svf svf;
        InstrumentType instrumentType = INSTRUMENT_MACRO;
        Midi *midi;
        int16_t lastNoteOnPitch = 0;
        bool enable_env = true;
        bool enable_filter = true;
        int8_t playingSlice = -1;
        int16_t *sample;
        q15_t volume = 0x7fff;
        q15_t param1Base;
        q15_t param2Base;
        q15_t timbre;
        q15_t mainCutoff;
        q15_t panning;
        q15_t panWithMods;
        q15_t volumeWithMods = 0x7fff;
        q15_t prevVolumeWithMods = 0x7fff;
        
        uint8_t resonance;
        uint32_t sampleOffset;
        uint32_t lastTriggerSampleOffset; 
        uint32_t lfo_phase = 0;
        uint32_t lfo_phase_increment = 0;
        uint32_t lfo_prev_phase = 0;
        q15_t lfo_depth = 0;
        q15_t lfo_rate = 0;
        uint8_t lfo_shape = 0;
        int16_t lfo_random_value = 0;
        int16_t lfo_random_prev = 0;
        
        uint32_t sampleEnd; 
        ffs_file *file = 0;
        // stored in the displayed param values (since the user doesn't have access to more than this anyways)
        // (maybe I add a fine tune?)
        uint32_t sampleStart[16];
        uint32_t sampleLength[16];

        EnvTargets env1Target, env2Target;
        LfoTargets lfo1Target;
        int16_t pitch = 60<<7, pitchTarget = 60<<7, pitchStart = 60<<7;
        q15_t env1Depth, env2Depth;
        q15_t distortionAmount;
        uint32_t fullSampleLength;
        ADSREnvelope env, env2, portamentoEnv;
        uint16_t lastenvval = 0, lastenv2val = 0, portamentoAmt = 0;
        uint8_t portamentoParamAmt = 0;
        int fineTuneParamAmt;
        MacroOscillatorShape shape = MACRO_OSC_SHAPE_CSAW;
        LoopMode loopMode = INSTRUMENT_LOOPMODE_NONE;
        SamplePlaybackSegment sampleSegment = SMP_COMPLETE;
        uint32_t phase_increment = 0;
        bool gateOpen = false;
        bool midiNote = false;
        q15_t velocityGain = 0x7fff;
        uint8_t lastVelocity = 127;
};