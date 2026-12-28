// Auto-generated arena allocation. Do not edit.
#include "activations.h"

union tensor_union_0 *tu0 = 0;
union tensor_union_1 *tu1 = 0;
union tensor_union_2 *tu2 = 0;
union tensor_union_3 *tu3 = 0;
union tensor_union_4 *tu4 = 0;
union tensor_union_5 *tu5 = 0;
union tensor_union_6 *tu6 = 0;
union tensor_union_7 *tu7 = 0;
float (*tensor_z_p_p)[128][96] = 0;
float (*tensor_audio_p)[1][24576] = 0;

int activations_init(void){
  tu0=(union tensor_union_0*)ARENA_ALLOC_PSRAM(sizeof(union tensor_union_0));
  if(!tu0) return 1;
  tu1=(union tensor_union_1*)ARENA_ALLOC_PSRAM(sizeof(union tensor_union_1));
  if(!tu1) return 2;
  tu2=(union tensor_union_2*)ARENA_ALLOC_PSRAM(sizeof(union tensor_union_2));
  if(!tu2) return 3;
  tu3=(union tensor_union_3*)ARENA_ALLOC_PSRAM(sizeof(union tensor_union_3));
  if(!tu3) return 4;
  tu4=(union tensor_union_4*)ARENA_ALLOC_SRAM(sizeof(union tensor_union_4));
  if(!tu4) tu4=(union tensor_union_4*)ARENA_ALLOC_PSRAM(sizeof(union tensor_union_4));
  if(!tu4) return 5;
  tu5=(union tensor_union_5*)ARENA_ALLOC_PSRAM(sizeof(union tensor_union_5));
  if(!tu5) return 6;
  tu6=(union tensor_union_6*)ARENA_ALLOC_PSRAM(sizeof(union tensor_union_6));
  if(!tu6) return 7;
  tu7=(union tensor_union_7*)ARENA_ALLOC_SRAM(sizeof(union tensor_union_7));
  if(!tu7) tu7=(union tensor_union_7*)ARENA_ALLOC_PSRAM(sizeof(union tensor_union_7));
  if(!tu7) return 8;
  tensor_z_p_p=(float(*)[128][96])ARENA_ALLOC_PSRAM(49152); if(!tensor_z_p_p) return 9;
  tensor_audio_p=(float(*)[1][24576])ARENA_ALLOC_PSRAM(98304); if(!tensor_audio_p) return 10;
  return 0;
}
void activations_free(void){
  if(tu0){ ARENA_FREE(tu0); tu0=0; }
  if(tu1){ ARENA_FREE(tu1); tu1=0; }
  if(tu2){ ARENA_FREE(tu2); tu2=0; }
  if(tu3){ ARENA_FREE(tu3); tu3=0; }
  if(tu4){ ARENA_FREE(tu4); tu4=0; }
  if(tu5){ ARENA_FREE(tu5); tu5=0; }
  if(tu6){ ARENA_FREE(tu6); tu6=0; }
  if(tu7){ ARENA_FREE(tu7); tu7=0; }
  if(tensor_z_p_p){ ARENA_FREE(tensor_z_p_p); tensor_z_p_p=0; }
  if(tensor_audio_p){ ARENA_FREE(tensor_audio_p); tensor_audio_p=0; }
}
