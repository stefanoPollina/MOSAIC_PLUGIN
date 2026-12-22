#pragma once
/* RESONANT ELEMENTS in the plugin: the page's Elements controller (elements-controller.js) around the engine (ElementsCore).
   The page decides what is in effect (presets switch it on and off, SPACE writes Mosaic's FX) and sends it as elementsLab with
   every state; the plugin's notes (host MIDI, the page's keys, SEQ and arp) play it as the page's hooks do, sample-accurately,
   so Elements plays with the plugin window closed too. Output: BUS on into Mosaic's FX bus, off into Mosaic's master. */
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include "ElementsCore.h"

namespace mosaic
{
class ElementsHost
{
public:
    ElementsHost();
    ~ElementsHost();
    void prepare (double sampleRate);
    void setPatch (const std::string& elementsLabJson);   // message thread: "" or null = off

    // audio thread; time in seconds on the render clock (frame / sample rate)
    void noteOn (uint32_t id, int note, double vel, int layer, double time);
    void noteOff (uint32_t id, double time);
    void sustain (bool on, double time);
    // expressive play: the mod wheel and aftertouch (pressure: the larger of the two) and pitch bend (POSITION)
    void modWheel (double v, double time);
    void aftertouch (double v, double time);
    void breath (double v, double time);
    // the rhythmic mouth (trial 58): the SEQ's tempo, the start of its run (its clock anchor) and each step's gate time
    void setTempo (double bpm);
    void seqClock (double anchor);
    void seqStep (double time);   // CC2, a breath controller: pressure too (the largest of wheel, aftertouch and breath)
    void bend (double v, double time);
    void panic();
    bool replaces() const { return solo.load(); }   // SOLO: Mosaic's own voices (and WAVE's and FORMULA's) do not start
    int activeVoices() const { return voicesSounding.load(); }
    // 128 frames from `frame`: adds Elements into bus (BUS on) or into dry (BUS off)
    void setLanes (const float* const* ch8);   // trial 87: the voice's lanes 4-10 and the gate for this quantum (nullptr: none), before process
    void process (float* busL, float* busR, float* dryL, float* dryR, long long frame);
    // the MOD matrix (trial 56): offsets on FORCE POSITION DAMP WATER CUTOFF RESO MATERIAL SIZE DECAY BEAT (+-1, clamped 0..1); the knobs stay put
    void setMod (const double* off10);
    double level() const { return lvl; }   // EL LEVEL: a peak follower on its output (fast up, ~150 ms down), 0..1

private:
    struct Impl; std::unique_ptr<Impl> d;
    double lvl = 0;
    std::atomic<bool> solo { false }; std::atomic<int> voicesSounding { 0 };
};
} // namespace mosaic
