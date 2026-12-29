/* A minimal LADSPA wrapper around librnnoise: mono, 48 kHz, 10 ms latency.
 * PipeWire's filter graph can host LADSPA but has no built-in speech denoiser. */
#include <math.h>
#include <rnnoise.h>
#include <stdlib.h>
#include <string.h>
#include "ladspa.h"

#define FRAME 480
enum { P_IN, P_OUT, P_MIX, P_LATENCY, P_COUNT };

typedef struct {
    DenoiseState *st;
    LADSPA_Data *port[P_COUNT];
    float in[FRAME], out[FRAME], dry[FRAME];
    int fill, active;
} Plugin;

static LADSPA_Handle instantiate(const LADSPA_Descriptor *d, unsigned long rate)
{
    (void)d;
    Plugin *p = calloc(1, sizeof(*p));
    if (!p) return NULL;
    p->st = rnnoise_create(NULL);
    p->active = rate == 48000; /* the model only knows 48 kHz: otherwise pass through */
    return p;
}
static void connect(LADSPA_Handle h, unsigned long port, LADSPA_Data *data) { if (port < P_COUNT) ((Plugin *)h)->port[port] = data; }
static void activate(LADSPA_Handle h)
{
    Plugin *p = h;
    p->fill = 0;
    memset(p->in, 0, sizeof(p->in)); memset(p->out, 0, sizeof(p->out)); memset(p->dry, 0, sizeof(p->dry));
}
static void run(LADSPA_Handle h, unsigned long n)
{
    Plugin *p = h;
    const float *in = p->port[P_IN];
    float *out = p->port[P_OUT];
    if (p->port[P_LATENCY]) *p->port[P_LATENCY] = p->active ? FRAME : 0;
    if (!in || !out) return;
    if (!p->active || !p->st) { if (in != out) memmove(out, in, n * sizeof(float)); return; }
    float mix = p->port[P_MIX] ? *p->port[P_MIX] : 1.0f;
    mix = mix < 0 ? 0 : mix > 1 ? 1 : mix;
    for (unsigned long i = 0; i < n; i++) {
        const float x = in[i];
        out[i] = p->out[p->fill] * mix + p->dry[p->fill] * (1.0f - mix);
        p->in[p->fill] = isfinite(x) ? x * 32768.0f : 0.0f;
        if (++p->fill == FRAME) {
            p->fill = 0;
            for (int k = 0; k < FRAME; k++) p->dry[k] = p->in[k] / 32768.0f;
            rnnoise_process_frame(p->st, p->out, p->in);
            for (int k = 0; k < FRAME; k++) p->out[k] /= 32768.0f;
        }
    }
}
static void cleanup(LADSPA_Handle h) { Plugin *p = h; if (p->st) rnnoise_destroy(p->st); free(p); }

static const LADSPA_PortDescriptor ports[P_COUNT] = {
    LADSPA_PORT_INPUT | LADSPA_PORT_AUDIO, LADSPA_PORT_OUTPUT | LADSPA_PORT_AUDIO,
    LADSPA_PORT_INPUT | LADSPA_PORT_CONTROL, LADSPA_PORT_OUTPUT | LADSPA_PORT_CONTROL};
static const char *const names[P_COUNT] = {"Input", "Output", "Mix", "latency"};
static const LADSPA_PortRangeHint hints[P_COUNT] = {
    {0, 0, 0}, {0, 0, 0}, {LADSPA_HINT_BOUNDED_BELOW | LADSPA_HINT_BOUNDED_ABOVE | LADSPA_HINT_DEFAULT_MAXIMUM, 0, 1}, {0, 0, 0}};
static const LADSPA_Descriptor descriptor = {
    .UniqueID = 0x504157, .Label = "rnnoise_mono", .Properties = LADSPA_PROPERTY_HARD_RT_CAPABLE,
    .Name = "Pawdio RNNoise", .Maker = "Pawdio", .Copyright = "GPL-3.0-or-later", .PortCount = P_COUNT,
    .PortDescriptors = ports, .PortNames = names, .PortRangeHints = hints,
    .instantiate = instantiate, .connect_port = connect, .activate = activate, .run = run, .cleanup = cleanup};
const LADSPA_Descriptor *ladspa_descriptor(unsigned long i) { return i == 0 ? &descriptor : NULL; }
