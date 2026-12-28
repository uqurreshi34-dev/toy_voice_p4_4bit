// graph_b's doorway (jenny_graphs.h). Built with model/ (graph_b) on its include path.
#include <string.h>
#include "jenny_graphs.h"
#include "model.h"

#define CHANNELS ((int)(sizeof(tensor_z_p) / sizeof(tensor_z_p[0])))
#define WINDOW ((int)(sizeof(tensor_z_p[0]) / sizeof(tensor_z_p[0][0])))
#define SAMPLES ((int)(sizeof(tensor_audio[0]) / sizeof(tensor_audio[0][0])))

int gb_api_init(void) { return activations_init(); }
int gb_api_channels(void) { return CHANNELS; }
int gb_api_window(void) { return WINDOW; }
int gb_api_samples(void) { return SAMPLES; }

const float *gb_api_run(const float *window)
{
    memcpy(tensor_z_p, window, sizeof tensor_z_p);
    run_model();
    return tensor_audio[0];
}
