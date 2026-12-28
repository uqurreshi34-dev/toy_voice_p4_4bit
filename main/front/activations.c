// Auto-generated arena allocation. Do not edit.
#include "activations.h"

union tensor_union_0 *tu0 = 0;
union tensor_union_1 *tu1 = 0;
union tensor_union_2 *tu2 = 0;
union tensor_union_3 *tu3 = 0;
float (*tensor_audio_signal_p)[80][64] = 0;
float (*tensor__pos_enc_Mul_output_0_p)[16][176] = 0;

int activations_init(void){
  tu0=(union tensor_union_0*)ARENA_ALLOC_PSRAM(sizeof(union tensor_union_0));
  if(!tu0) return 1;
  tu1=(union tensor_union_1*)ARENA_ALLOC_PSRAM(sizeof(union tensor_union_1));
  if(!tu1) return 2;
  tu2=(union tensor_union_2*)ARENA_ALLOC_PSRAM(sizeof(union tensor_union_2));
  if(!tu2) return 3;
  tu3=(union tensor_union_3*)ARENA_ALLOC_PSRAM(sizeof(union tensor_union_3));
  if(!tu3) return 4;
  tensor_audio_signal_p=(float(*)[80][64])ARENA_ALLOC_PSRAM(20480); if(!tensor_audio_signal_p) return 5;
  tensor__pos_enc_Mul_output_0_p=(float(*)[16][176])ARENA_ALLOC_PSRAM(11264); if(!tensor__pos_enc_Mul_output_0_p) return 6;
  return 0;
}
void activations_free(void){
  if(tu0){ ARENA_FREE(tu0); tu0=0; }
  if(tu1){ ARENA_FREE(tu1); tu1=0; }
  if(tu2){ ARENA_FREE(tu2); tu2=0; }
  if(tu3){ ARENA_FREE(tu3); tu3=0; }
  if(tensor_audio_signal_p){ ARENA_FREE(tensor_audio_signal_p); tensor_audio_signal_p=0; }
  if(tensor__pos_enc_Mul_output_0_p){ ARENA_FREE(tensor__pos_enc_Mul_output_0_p); tensor__pos_enc_Mul_output_0_p=0; }
}
