// Jenny's two femtoml.com graphs behind small doorways, so the rest of the firmware never sees their
// generated names (both builds call their code run_model, tu0, op_node_add ...):
//   graph_a_api.c  text encoder: phoneme ids -> m_p, logs_p, logw   (its names get a ga_ prefix)
//   graph_b_api.c  decoder: one window of z_p frames -> audio
#pragma once

#include <stdint.h>

// ---- graph_a ----
int ga_api_init(void);           // 0 = ready (its working memory is allocated)
int ga_api_max_tokens(void);     // ids per run (128)
int ga_api_channels(void);       // rows of m_p / logs_p (128)

// ids[0..count) in, the rest padded and masked. m_p and logs_p come out as [channels][count],
// logw as [count].
void ga_api_run(const int16_t *ids, int count, float *m_p, float *logs_p, float *logw);

// ---- graph_b ----
int gb_api_init(void);
int gb_api_channels(void);       // rows of z_p (128)
int gb_api_window(void);         // frames per run (chunk + 2 x ctx = 96)
int gb_api_samples(void);        // audio samples per run (window x hop)

// window is [channels][window frames]; returns the run's audio (gb_api_samples() floats).
const float *gb_api_run(const float *window);
