#include "hearing.h"
#include <string.h>
extern "C" {
#include "ear_memory.h"
}
#include "hearing_models.h"
#include "tensorflow/lite/experimental/microfrontend/lib/frontend.h"
#include "tensorflow/lite/experimental/microfrontend/lib/frontend_util.h"
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/micro/micro_mutable_op_resolver.h"
#include "tensorflow/lite/micro/micro_resource_variable.h"
#include "tensorflow/lite/micro/schema/schema_generated.h"

namespace {

constexpr int kFeatures = 40;
constexpr int kMaxWindow = 16;
constexpr size_t kVariableArena = 2048;
constexpr int kVariables = 20;
constexpr int kRestMs = 1000;  // after the wake word, and at the start, before it can be heard (again)

using Ops = tflite::MicroMutableOpResolver<13>;

// Working memory: the chip's fast memory, or PSRAM when that is full.
uint8_t *Room(size_t bytes)
{
    void *room = heap_caps_aligned_alloc(16, bytes, EAR_FAST_MEMORY);
    if (!room) room = heap_caps_aligned_alloc(16, bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return static_cast<uint8_t *>(room);
}

// One streaming model: a few slices of features in, how sure it is (0 to 255) out.
struct Net {
    const HearingModel *model;
    tflite::MicroInterpreter *run;
    int stride, filled, at;
    uint8_t recent[kMaxWindow];

    bool Start(const HearingModel *m, const Ops &ops)
    {
        model = m;
        auto *arena = Room(m->arena);
        auto *variables = Room(kVariableArena);
        if (!arena || !variables || m->window < 1 || m->window > kMaxWindow) return false;
        auto *allocator = tflite::MicroAllocator::Create(variables, kVariableArena);
        auto *state = tflite::MicroResourceVariables::Create(allocator, kVariables);
        run = new tflite::MicroInterpreter(tflite::GetModel(m->data), ops, arena, m->arena, state);
        if (run->AllocateTensors() != kTfLiteOk) return false;
        const TfLiteTensor *in = run->input(0);
        if (in->type != kTfLiteInt8 || in->dims->size != 3 || in->dims->data[2] != kFeatures
            || run->output(0)->type != kTfLiteUInt8) return false;
        stride = in->dims->data[1];
        return true;
    }

    // True when the model ran (every stride slices).
    // think: false only keeps it in step.
    bool Slice(const uint16_t *values, bool think = true)
    {
        int8_t *in = run->input(0)->data.int8 + kFeatures * filled;
        for (int i = 0; i < kFeatures; ++i) {
            const int32_t v = (static_cast<int32_t>(values[i]) * 256 + 333) / 666 - 128;  // as the models were trained
            in[i] = static_cast<int8_t>(v > 127 ? 127 : v);
        }
        if (++filled < stride) return false;
        filled = 0;
        recent[at] = think && run->Invoke() == kTfLiteOk ? run->output(0)->data.uint8[0] : 0;
        at = (at + 1) % model->window;
        return true;
    }

    int Total() const
    {
        int total = 0;
        for (int i = 0; i < model->window; ++i) total += recent[i];
        return total;
    }
    bool Sure() const { return Total() > model->cutoff * 255.0f * model->window; }
    int Percent() const { return Total() * 100 / (255 * model->window); }
    void Forget() { memset(recent, 0, sizeof recent); }
};

FrontendState frontend;
Net wake, speech;
int rest_ms = kRestMs;

bool AddOps(Ops &ops)
{
    return ops.AddCallOnce() == kTfLiteOk && ops.AddVarHandle() == kTfLiteOk && ops.AddReadVariable() == kTfLiteOk
           && ops.AddAssignVariable() == kTfLiteOk && ops.AddReshape() == kTfLiteOk && ops.AddStridedSlice() == kTfLiteOk
           && ops.AddConcatenation() == kTfLiteOk && ops.AddConv2D() == kTfLiteOk && ops.AddDepthwiseConv2D() == kTfLiteOk
           && ops.AddFullyConnected() == kTfLiteOk && ops.AddLogistic() == kTfLiteOk && ops.AddQuantize() == kTfLiteOk
           && ops.AddSplitV() == kTfLiteOk;
}

}  // namespace

int hearing_init(void)
{
    FrontendConfig config;
    config.window.size_ms = 30;
    config.window.step_size_ms = HEARING_SLICE_MS;
    config.filterbank.num_channels = kFeatures;
    config.filterbank.lower_band_limit = 125.0f;
    config.filterbank.upper_band_limit = 7500.0f;
    config.noise_reduction.smoothing_bits = 10;
    config.noise_reduction.even_smoothing = 0.025f;
    config.noise_reduction.odd_smoothing = 0.06f;
    config.noise_reduction.min_signal_remaining = 0.05f;
    config.pcan_gain_control.enable_pcan = 1;
    config.pcan_gain_control.strength = 0.95f;
    config.pcan_gain_control.offset = 80.0f;
    config.pcan_gain_control.gain_bits = 21;
    config.log_scale.enable_log = 1;
    config.log_scale.scale_shift = 6;
    static Ops ops;
    if (!FrontendPopulateState(&config, &frontend, HEARING_RATE)) return -1;
    if (!AddOps(ops)) return -2;
    if (!wake.Start(&hearing_wake, ops)) return -3;
    if (!speech.Start(&hearing_speech, ops)) return -4;
    if (wake.stride != speech.stride) return -5;  // the answers are given together
    return 0;
}

const char *hearing_wake_word(void) { return hearing_wake.name; }
int hearing_wake_ms(void) { return hearing_wake.said_ms; }
int hearing_step_ms(void) { return wake.stride * HEARING_SLICE_MS; }

bool hearing_is_fresh(void) { return rest_ms <= 0; }

bool hearing_feed(const int16_t *sound, int samples, int wants, Heard *heard)
{
    bool answered = false;
    size_t left = samples;
    while (left > 0) {
        size_t used = 0;
        const FrontendOutput out = FrontendProcessSamples(&frontend, sound, left, &used);
        sound += used;
        left -= used;
        if (out.size != static_cast<size_t>(kFeatures)) {
            if (!used) break;
            continue;
        }
        static bool wake_on = true;
        if (speech.filled == 0) wake_on = wants & HEAR_WAKE;  // never half a stride: the two stay in step
        if (wake_on) {
            wake.Slice(out.values);
        } else {
            wake.Forget();
            rest_ms = kRestMs;  // it needs fresh sound before it can be trusted again
        }
        if (!speech.Slice(out.values, wants & HEAR_SPEECH)) continue;
        if (rest_ms > 0) rest_ms -= hearing_step_ms();
        heard->wake_percent = wake.Percent();
        heard->speech_percent = speech.Percent();
        heard->speech = speech.Sure();
        heard->wake = rest_ms <= 0 && wake.Sure();
        if (heard->wake) {
            wake.Forget();
            rest_ms = kRestMs;
        }
        answered = true;
    }
    return answered;
}
