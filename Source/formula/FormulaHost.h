#pragma once
/* Formula in the plugin: the page's Formula engine around the converted voices (FormulaGen.cpp).
   The patch's formulaLab (written by the page's Formula on every change, saved with the project) says how it plays;
   the plugin's own notes (host MIDI and the page's keys, SEQ and arp) are given to its voices as the page's startNote /
   endNote do, so Formula plays with the plugin window closed too. Output: VOLUME (30 ms glide), x3, the page's fast limiter,
   then into Mosaic's FX bus (BUS on) or Mosaic's master (BUS off). */
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include "../dsp/WebAudioParts.h"

namespace mosaic
{
class FormulaHost
{
public:
    FormulaHost();
    ~FormulaHost();
    void prepare (double sampleRate);
    // message thread: the patch's formulaLab as JSON ("" when the patch has none), Mosaic's BPM, the page keyboard's lowest note
    // and the patch name (a new name is a new preset: Formula's notes clear, as the page's applyLab does)
    void setPatch (const std::string& formulaLabJson, double bpm, int keyBase, const std::string& name);

    // audio thread
    void noteOn (uint32_t id, int note, int layer);   // layer 0 = A, 1 = B
    void noteOff (uint32_t id);
    void panic();
    bool replaces() const { return solo.load(); }      // SOLO: Mosaic's own voices are silent
    int activeVoices() const { return voicesSounding.load(); }
    // 128 frames: adds Formula into bus (BUS on) or into dry (BUS off; Mosaic's FX adds it at its master)
    void process (float* busL, float* busR, float* dryL, float* dryR);

private:
    struct Impl; std::unique_ptr<Impl> d;
    std::atomic<bool> solo { false }; std::atomic<int> voicesSounding { 0 };
};
} // namespace mosaic
