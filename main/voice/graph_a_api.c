// graph_a's doorway (jenny_graphs.h). Built with graph_a/ on its include path and graph_a_names.h
// forced in, so run_model, tu0, w_..., op_... here are graph_a's ga_ copies.
#include <string.h>
#include "jenny_graphs.h"
#include "model.h"

#define MAX_TOKENS ((int)(sizeof(tensor_x_ids) / sizeof(tensor_x_ids[0])))
#define CHANNELS ((int)(sizeof(tensor_m_p) / sizeof(tensor_m_p[0])))

int ga_api_init(void) { return activations_init(); }
int ga_api_max_tokens(void) { return MAX_TOKENS; }
int ga_api_channels(void) { return CHANNELS; }

void ga_api_run(const int16_t *ids, int count, float *m_p, float *logs_p, float *logw)
{
    if (count > MAX_TOKENS) count = MAX_TOKENS;

    // femtoml.com's P4 build drops the batch dimension: x_ids[t], x_mask[1][t], m_p[c][t], logw[1][t].
    memset(tensor_x_ids, 0, sizeof tensor_x_ids);
    memset(tensor_x_mask, 0, sizeof tensor_x_mask);
    for (int t = 0; t < count; ++t) {
        tensor_x_ids[t] = ids[t];
        tensor_x_mask[0][t] = 1.0f;
    }

    run_model();

    for (int c = 0; c < CHANNELS; ++c) {
        memcpy(&m_p[c * count], tensor_m_p[c], sizeof(float) * count);
        memcpy(&logs_p[c * count], tensor_logs_p[c], sizeof(float) * count);
    }
    memcpy(logw, tensor_logw[0], sizeof(float) * count);
}
