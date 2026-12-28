// Auto-generated model body (target=esp32p4, simd=True). Do not edit.
#include "model.h"
#include "esp_attr.h"  // the scratch space is used only by layers ear_int8.c does not take: none of the front's
#include "fast_conv.h"
#include "ear_int8.h"
#include "ear_folds.h"
#include "ear_depthwise.h"
#include "fast_matmul.h"
#include "two_cores.h"
#include <string.h>
// Made by tools/make_fast.py from main/front/model.c: float Conv1D,
// ConvTranspose1D and MatMul call fast_conv.c / fast_matmul.c, int8 Conv1D calls go
// through ear_int8.c, element-by-element steps run half on each core. The same
// outputs as model.c. Do not edit.
typedef struct { void* a[4]; } Ptrs;

EXT_RAM_BSS_ATTR uint8_t p4_scr_a[P4_SCRATCH_BYTES] __attribute__((aligned(16)));
EXT_RAM_BSS_ATTR uint8_t p4_scr_b[P4_SCRATCH_BYTES] __attribute__((aligned(16)));
EXT_RAM_BSS_ATTR uint8_t p4_scr_acc[P4_SCRATCH_BYTES] __attribute__((aligned(16)));
// Move /pre_encode/Unsqueeze_output_0_move  [Transpose+Unsqueeze] collapsed to one pass  out=[1, 1, 64, 80] strides=[0, 0, 1, 64] off=0  n=5120
static void op__pre_encode_Unsqueeze_output_0_move_half(void* arg, int part) {
  const Ptrs* p=(const Ptrs*)arg;
  const float* x=(const float*)p->a[0];
  float* y=(float*)p->a[1];
  for(int i0=part?64/2:0;i0<(part?64:64/2);++i0)
  for(int i1=0;i1<80;++i1)
    y[i0*80+i1*1]=x[0+i0*1+i1*64];
}
void op__pre_encode_Unsqueeze_output_0_move(const float* x, float* y) {
  Ptrs p={{(void*)x, (void*)y}};
  two_cores_run(op__pre_encode_Unsqueeze_output_0_move_half, &p);
}

// Pad /pre_encode/conv/conv.0/Conv_output_0/chip_Pad3  pads=[0, 0, 0, 1, 0, 0, 0, 1]  mode=constant  val=0.0  in=[1, 1, 64, 80] out=[1, 1, 64, 82] (generic per-axis)
void op__pre_encode_conv_conv_0_Conv_output_0_chip_Pad3(const float* x, float* y) {
  for(int r=0;r<64;++r){
    float* yr=y+(long)r*82; const float* xr=x+(long)r*80;
    memset(yr,0,1*sizeof(float));
    memcpy(yr+1,xr,80*sizeof(float));
    memset(yr+81,0,1*sizeof(float));
  }
}
// Slice /pre_encode/conv/conv.0/Conv_output_0/chip_Slice8 axis=3 [0:79:2] of dim 82
void op__pre_encode_conv_conv_0_Conv_output_0_chip_Slice8(const float* x, float* y) {
  int outer=64, inner=1;
  for(int o=0;o<outer;++o){ int yi=0;
    for(int a=0;a<79;a+=(2)){ for(int k=0;k<inner;++k)
      y[(o*40+yi)*inner+k]=(float)x[(o*82+a)*inner+k];
    ++yi; } }
}

// Slice /pre_encode/conv/conv.0/Conv_output_0/chip_Slice13 axis=3 [1:80:2] of dim 82
void op__pre_encode_conv_conv_0_Conv_output_0_chip_Slice13(const float* x, float* y) {
  int outer=64, inner=1;
  for(int o=0;o<outer;++o){ int yi=0;
    for(int a=1;a<80;a+=(2)){ for(int k=0;k<inner;++k)
      y[(o*40+yi)*inner+k]=(float)x[(o*82+a)*inner+k];
    ++yi; } }
}

// Slice /pre_encode/conv/conv.0/Conv_output_0/chip_Slice18 axis=3 [2:81:2] of dim 82
void op__pre_encode_conv_conv_0_Conv_output_0_chip_Slice18(const float* x, float* y) {
  int outer=64, inner=1;
  for(int o=0;o<outer;++o){ int yi=0;
    for(int a=2;a<81;a+=(2)){ for(int k=0;k<inner;++k)
      y[(o*40+yi)*inner+k]=(float)x[(o*82+a)*inner+k];
    ++yi; } }
}

// Concat /pre_encode/conv/conv.0/Conv_output_0/chip_Concat19 axis=1 of 3 (dequant int8 inputs)
void op__pre_encode_conv_conv_0_Conv_output_0_chip_Concat19(const float* in0, const float* in1, const float* in2, float* y) {
  int outer=1, inner=2560, off=0;
  { int ad=1;
    for(int o=0;o<outer;++o) for(int a=0;a<ad;++a) for(int k=0;k<inner;++k)
      y[(o*3+(off+a))*inner+k]=in0[(o*ad+a)*inner+k];
    off+=ad; }
  { int ad=1;
    for(int o=0;o<outer;++o) for(int a=0;a<ad;++a) for(int k=0;k<inner;++k)
      y[(o*3+(off+a))*inner+k]=in1[(o*ad+a)*inner+k];
    off+=ad; }
  { int ad=1;
    for(int o=0;o<outer;++o) for(int a=0;a<ad;++a) for(int k=0;k<inner;++k)
      y[(o*3+(off+a))*inner+k]=in2[(o*ad+a)*inner+k];
    off+=ad; }
}

// Move /pre_encode/conv/conv.0/Conv_output_0/chip_t22_move  [Squeeze+Transpose] collapsed to one pass  out=[40, 3, 64] strides=[1, 2560, 40] off=0  n=7680
static void op__pre_encode_conv_conv_0_Conv_output_0_chip_t22_move_half(void* arg, int part) {
  const Ptrs* p=(const Ptrs*)arg;
  const float* x=(const float*)p->a[0];
  float* y=(float*)p->a[1];
  for(int i0=part?40/2:0;i0<(part?40:40/2);++i0)
  for(int i1=0;i1<192;++i1)
    y[i0*192+i1*1]=x[0+i0*1+i1*40];
}
void op__pre_encode_conv_conv_0_Conv_output_0_chip_t22_move(const float* x, float* y) {
  Ptrs p={{(void*)x, (void*)y}};
  two_cores_run(op__pre_encode_conv_conv_0_Conv_output_0_chip_t22_move_half, &p);
}

// QuantizeLinear /pre_encode/conv/conv.0/Conv_output_0/chip_t22_QuantizeLinear
static void op__pre_encode_conv_conv_0_Conv_output_0_chip_t22_QuantizeLinear_half(void* arg, int part) {
  const Ptrs* p=(const Ptrs*)arg;
  const float* x=(const float*)p->a[0];
  int8_t* y=(int8_t*)p->a[1];
  const int i0=part?3840:0, i1=part?7680:3840;
  const float s=0.03914328292012215f; const int z=0;
  for(int i=i0;i<i1;++i){ int r=(int)lroundf(x[i]/s)+z;
    if(r<-128)r=-128; if(r>127)r=127; y[i]=(signed char)r; }
}
void op__pre_encode_conv_conv_0_Conv_output_0_chip_t22_QuantizeLinear(const float* x, int8_t* y) {
  Ptrs p={{(void*)x, (void*)y}};
  two_cores_run(op__pre_encode_conv_conv_0_Conv_output_0_chip_t22_QuantizeLinear_half, &p);
}

// Conv1D /pre_encode/conv/conv.0/Conv_output_0/chip_Conv24_quant  K=176 Cin=3 Kw=3 s2 pad=1,1 NCL [esp32p4 conv1d_ncl_s8_*_simd, esp32_p4_conv1d_ncl_simd.h]
void op__pre_encode_conv_conv_0_Conv_output_0_chip_Conv24_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y) {
  const int BATCH=40,Cin=3,L=64,K_out=176,Kw_=3,Lo=32; (void)Lo;
  const int stride=2,dil=1,PL=1,PR=1,X_ZP=0,W_ZP=0,Y_ZP=-128;
  // float per-channel scale -- matches onnxruntime's rounding exactly
  static const float scale[176]={0.009473734364146254f,0.007691573420125481f,0.010017286776373176f,0.006272084415334345f,0.00593749282831207f,0.013742490069728391f,0.008502251178265759f,0.016676406114392986f,0.009732408495894254f,0.025011286074808917f,0.006669381473960151f,0.011620187856414846f,0.018548629251161006f,0.006841490594278699f,0.018963460901034495f,0.024107287202372773f,0.0039963842188689164f,0.011408210426485646f,0.00979960512726437f,0.009336839005006536f,0.019469026001828444f,0.013594332326205615f,0.025496120362745813f,0.006064850420221442f,0.013843752684565782f,0.016783100756908975f,0.009925133356240158f,0.01209609441064804f,0.011022644895317799f,0.005178832046248043f,0.019267297430205384f,0.01771008321413732f,0.010065905046918582f,0.004594079135112865f,0.015861274447626503f,0.010095757594467855f,0.008883861449736071f,0.005677517488412923f,0.006510352298616738f,0.014542803896732832f,0.007843061636892263f,0.009011230106340605f,0.009656666231626723f,0.005470831564533752f,0.008142223701180035f,0.023807724596120107f,0.01956800928946229f,0.010921644144932595f,0.012484457834399389f,0.011182510561615521f,0.01960974236903105f,0.006112925414234355f,0.005205085617284025f,0.006799321565720524f,0.00752277190601427f,0.022985893625255712f,0.009133513429048312f,0.023142684781590858f,0.011390106372260247f,0.022736421631651453f,0.007798143400409301f,0.017800514230056658f,0.014820949679028354f,0.010743334369444807f,0.017267762435601332f,0.008807274580404445f,0.008113458444342093f,0.006416784810441913f,0.009623559926053238f,0.011832015544136177f,0.00983337236396225f,0.014588300447949638f,0.0036138242277304632f,0.0067356575226927215f,0.004642822436713613f,0.019035617466422933f,0.017970720222807202f,0.014469940666146666f,0.018319832009291638f,0.01364640425693451f,0.010050437340727312f,0.01245533555673086f,0.009253388336442243f,0.021757142999205583f,0.01044768350175537f,0.005231772186724046f,0.014277367760947665f,0.009228013302202189f,0.014500287436746546f,0.005725723414651929f,0.00816784732223808f,0.00393949066281124f,0.009752844250213628f,0.02194575179295092f,0.009316988204238102f,0.014426059560423633f,0.013247281523606838f,0.009544782247079374f,0.010973763285027516f,0.005130672591728721f,0.012201987231587896f,0.009142674258996777f,0.01017284089978912f,0.009278043427850371f,0.004615539111381145f,0.010812005555856954f,0.016719129115355648f,0.01625981148975689f,0.008678556768636391f,0.006081663593344511f,0.008282644272198625f,0.02107519780576024f,0.022697684871532783f,0.006795627432828832f,0.00933530027473256f,0.014448935448849579f,0.03336193838935626f,0.008385747314664764f,0.015195684348924493f,0.0039940263323297205f,0.01735182903886302f,0.030141259377803348f,0.02187064021630767f,0.011186112488714189f,0.024742412507059833f,0.006201870072770156f,0.010570173365439446f,0.00653331891754302f,0.009100187304864258f,0.005585153839071813f,0.019719886245852462f,0.026161400649983266f,0.017693837291052932f,0.009386742255483518f,0.013063582503928415f,0.006584560996134702f,0.013937367382106634f,0.0068362791228570126f,0.021893850996173875f,0.005283733839324483f,0.0065420674031850855f,0.005823695389147899f,0.018430450930358704f,0.010301436999910384f,0.009866240409766561f,0.004830260585710724f,0.011145004195598955f,0.011391160468886092f,0.012463755052103419f,0.007775898199607635f,0.014341398414208529f,0.02730258675380757f,0.006359375270766477f,0.016721793493950855f,0.015979336220306423f,0.011661720296177987f,0.017916317329630674f,0.015551572154726636f,0.01669614553056345f,0.010997416652700239f,0.0036444406080691433f,0.011951734070505142f,0.011675072432654128f,0.005362886611464366f,0.019749486518352025f,0.01131087872901643f,0.015154808414407679f,0.01245004368185766f,0.004812961672470008f,0.010275111877179015f,0.013414576763883218f,0.011843475617739477f,0.008519671434330094f,0.020734412571208994f,0.010422448620320709f,0.017782204372501234f};
  if (ear_conv_s8_fscale(x, w, bias, y, BATCH, Cin, L, K_out, Kw_, stride, PL, PR, dil, /*filter_oiw=*/true, -X_ZP, -W_ZP,
        scale, Y_ZP, p4_scr_a, sizeof p4_scr_a, p4_scr_b, sizeof p4_scr_b, p4_scr_acc, sizeof p4_scr_acc, -128, 127) != 0)
    CONV1D_S8_FAIL("/pre_encode/conv/conv.0/Conv_output_0/chip_Conv24_quant");
}
// Move /pre_encode/conv/conv.1/Relu_output_0_move  [Transpose+Unsqueeze] collapsed to one pass  out=[1, 176, 32, 40] strides=[0, 32, 1, 5632] off=0  n=225280
static void op__pre_encode_conv_conv_1_Relu_output_0_move_half(void* arg, int part) {
  const Ptrs* p=(const Ptrs*)arg;
  const int8_t* x=(const int8_t*)p->a[0];
  int8_t* y=(int8_t*)p->a[1];
  for(int i0=part?5632/2:0;i0<(part?5632:5632/2);++i0)
  for(int i1=0;i1<40;++i1)
    y[i0*40+i1*1]=x[0+i0*1+i1*5632];
}
void op__pre_encode_conv_conv_1_Relu_output_0_move(const int8_t* x, int8_t* y) {
  Ptrs p={{(void*)x, (void*)y}};
  two_cores_run(op__pre_encode_conv_conv_1_Relu_output_0_move_half, &p);
}

// DequantizeLinear /pre_encode/conv/conv.0/Conv_output_0/chip_t24/chip_relu_DequantizeLinear__sunk
static void op__pre_encode_conv_conv_0_Conv_output_0_chip_t24_chip_relu_DequantizeLinear__sunk_half(void* arg, int part) {
  const Ptrs* p=(const Ptrs*)arg;
  const int8_t* x=(const int8_t*)p->a[0];
  float* y=(float*)p->a[1];
  const int i0=part?112640:0, i1=part?225280:112640;
  const float s=0.024710366502404213f; const int z=-128;
  for(int i=i0;i<i1;++i) y[i]=s*(float)((int)x[i]-z);
}
void op__pre_encode_conv_conv_0_Conv_output_0_chip_t24_chip_relu_DequantizeLinear__sunk(const int8_t* x, float* y) {
  Ptrs p={{(void*)x, (void*)y}};
  two_cores_run(op__pre_encode_conv_conv_0_Conv_output_0_chip_t24_chip_relu_DequantizeLinear__sunk_half, &p);
}

// Pad /pre_encode/conv/conv.2/Conv_output_0/chip_Pad30  pads=[0, 0, 0, 1, 0, 0, 0, 1]  mode=constant  val=0.0  in=[1, 176, 32, 40] out=[1, 176, 32, 42] (generic per-axis)
void op__pre_encode_conv_conv_2_Conv_output_0_chip_Pad30(const float* x, float* y) {
  for(int r=0;r<5632;++r){
    float* yr=y+(long)r*42; const float* xr=x+(long)r*40;
    memset(yr,0,1*sizeof(float));
    memcpy(yr+1,xr,40*sizeof(float));
    memset(yr+41,0,1*sizeof(float));
  }
}
// Slice /pre_encode/conv/conv.2/Conv_output_0/chip_Slice35 axis=3 [0:39:2] of dim 42
void op__pre_encode_conv_conv_2_Conv_output_0_chip_Slice35(const float* x, float* y) {
  int outer=5632, inner=1;
  for(int o=0;o<outer;++o){ int yi=0;
    for(int a=0;a<39;a+=(2)){ for(int k=0;k<inner;++k)
      y[(o*20+yi)*inner+k]=(float)x[(o*42+a)*inner+k];
    ++yi; } }
}

// Slice /pre_encode/conv/conv.2/Conv_output_0/chip_Slice40 axis=3 [1:40:2] of dim 42
void op__pre_encode_conv_conv_2_Conv_output_0_chip_Slice40(const float* x, float* y) {
  int outer=5632, inner=1;
  for(int o=0;o<outer;++o){ int yi=0;
    for(int a=1;a<40;a+=(2)){ for(int k=0;k<inner;++k)
      y[(o*20+yi)*inner+k]=(float)x[(o*42+a)*inner+k];
    ++yi; } }
}

// Slice /pre_encode/conv/conv.2/Conv_output_0/chip_Slice45 axis=3 [2:41:2] of dim 42
void op__pre_encode_conv_conv_2_Conv_output_0_chip_Slice45(const float* x, float* y) {
  int outer=5632, inner=1;
  for(int o=0;o<outer;++o){ int yi=0;
    for(int a=2;a<41;a+=(2)){ for(int k=0;k<inner;++k)
      y[(o*20+yi)*inner+k]=(float)x[(o*42+a)*inner+k];
    ++yi; } }
}

// Concat /pre_encode/conv/conv.2/Conv_output_0/chip_Concat46 axis=1 of 3 (dequant int8 inputs)
void op__pre_encode_conv_conv_2_Conv_output_0_chip_Concat46(const float* in0, const float* in1, const float* in2, float* y) {
  int outer=1, inner=640, off=0;
  { int ad=176;
    for(int o=0;o<outer;++o) for(int a=0;a<ad;++a) for(int k=0;k<inner;++k)
      y[(o*528+(off+a))*inner+k]=in0[(o*ad+a)*inner+k];
    off+=ad; }
  { int ad=176;
    for(int o=0;o<outer;++o) for(int a=0;a<ad;++a) for(int k=0;k<inner;++k)
      y[(o*528+(off+a))*inner+k]=in1[(o*ad+a)*inner+k];
    off+=ad; }
  { int ad=176;
    for(int o=0;o<outer;++o) for(int a=0;a<ad;++a) for(int k=0;k<inner;++k)
      y[(o*528+(off+a))*inner+k]=in2[(o*ad+a)*inner+k];
    off+=ad; }
}

// Move /pre_encode/conv/conv.2/Conv_output_0/chip_t49_move  [Squeeze+Transpose] collapsed to one pass  out=[20, 528, 32] strides=[1, 640, 20] off=0  n=337920
static void op__pre_encode_conv_conv_2_Conv_output_0_chip_t49_move_half(void* arg, int part) {
  const Ptrs* p=(const Ptrs*)arg;
  const float* x=(const float*)p->a[0];
  float* y=(float*)p->a[1];
  for(int i0=part?20/2:0;i0<(part?20:20/2);++i0)
  for(int i1=0;i1<16896;++i1)
    y[i0*16896+i1*1]=x[0+i0*1+i1*20];
}
void op__pre_encode_conv_conv_2_Conv_output_0_chip_t49_move(const float* x, float* y) {
  Ptrs p={{(void*)x, (void*)y}};
  two_cores_run(op__pre_encode_conv_conv_2_Conv_output_0_chip_t49_move_half, &p);
}

// QuantizeLinear /pre_encode/conv/conv.2/Conv_output_0/chip_t49_QuantizeLinear
static void op__pre_encode_conv_conv_2_Conv_output_0_chip_t49_QuantizeLinear_half(void* arg, int part) {
  const Ptrs* p=(const Ptrs*)arg;
  const float* x=(const float*)p->a[0];
  int8_t* y=(int8_t*)p->a[1];
  const int i0=part?168960:0, i1=part?337920:168960;
  const float s=0.024710366502404213f; const int z=-128;
  for(int i=i0;i<i1;++i){ int r=(int)lroundf(x[i]/s)+z;
    if(r<-128)r=-128; if(r>127)r=127; y[i]=(signed char)r; }
}
void op__pre_encode_conv_conv_2_Conv_output_0_chip_t49_QuantizeLinear(const float* x, int8_t* y) {
  Ptrs p={{(void*)x, (void*)y}};
  two_cores_run(op__pre_encode_conv_conv_2_Conv_output_0_chip_t49_QuantizeLinear_half, &p);
}

// Conv1D /pre_encode/conv/conv.2/Conv_output_0/chip_Conv51_quant  K=176 Cin=528 Kw=3 s2 pad=1,1 NCL [esp32p4 conv1d_ncl_s8_*_simd, esp32_p4_conv1d_ncl_simd.h]
void op__pre_encode_conv_conv_2_Conv_output_0_chip_Conv51_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y) {
  const int BATCH=20,Cin=528,L=32,K_out=176,Kw_=3,Lo=16; (void)Lo;
  const int stride=2,dil=1,PL=1,PR=1,X_ZP=-128,W_ZP=0,Y_ZP=-128;
  // float per-channel scale -- matches onnxruntime's rounding exactly
  static const float scale[176]={0.001495562641403905f,0.0018995064891012354f,0.001855619908048535f,0.0019264018821150014f,0.0017771145889974673f,0.00425233854511583f,0.003165722277417097f,0.0031387882548588692f,0.0017779005122073642f,0.0022111482879229537f,0.001056566498896136f,0.0019867820821627023f,0.004109634170785325f,0.0015595659850532126f,0.001906115559748012f,0.0013934533887325865f,0.006280638841215893f,0.006603929156964812f,0.0025652465200163353f,0.0018033426822697284f,0.0017661347392292736f,0.001107209831685946f,0.001788095635255976f,0.0032840377350169866f,0.0014298146439478512f,0.014271307110582372f,0.0026255149336831592f,0.0015982726176770466f,0.0023430032299296207f,0.001431426743720392f,0.001598939917418551f,0.020048492910348135f,0.0017285095629231905f,0.0017436896064792918f,0.0014562242618936466f,0.0009754877855678599f,0.0012359473181763653f,0.002397841115910138f,0.001631572652420878f,0.00130447707015166f,0.00909384054448379f,0.01205654473819877f,0.003007906230405646f,0.012066141274235406f,0.0014214848493006324f,0.0014178565778833893f,0.0021751154692992106f,0.0029601717364992693f,0.0016723690408437986f,0.0012740757041235832f,0.01236397984799944f,0.013938651352354836f,0.0035177297281482646f,0.0018462397658317606f,0.009591682388210019f,0.001452273109018488f,0.0019690400109873872f,0.0020782826534543205f,0.0015219449109996387f,0.004323557750928907f,0.0024904716868408665f,0.0021943054646831033f,0.0008948272456047455f,0.0016831630927587608f,0.0016723128057989842f,0.0011575976283298673f,0.0025832974566201597f,0.0008669955989193375f,0.0017287168976020954f,0.0014302403381092797f,0.0014321689950337845f,0.0013610590971573598f,0.0016601325343902715f,0.0016220333769921822f,0.001758337553699506f,0.001675518203353399f,0.003844155874086129f,0.001992456181091746f,0.017967328595433252f,0.016698600348382664f,0.0021791037133741405f,0.0029601953244511973f,0.0014511121715583704f,0.0012757766860338245f,0.0031436959162774343f,0.010361904910336632f,0.0020262958329677313f,0.0013430432006270522f,0.002652003007208194f,0.001973758797863339f,0.013489873132347981f,0.0015335872745480762f,0.014805856593470114f,0.0010171042826382548f,0.0036202569832575566f,0.00285081884599615f,0.0012120694737375282f,0.01405996042872335f,0.0012467578645649585f,0.017479004661237234f,0.002164996579776396f,0.0021322243681887545f,0.001162620836527443f,0.001336623089986483f,0.0010022431892147475f,0.0017205869168375148f,0.0026321243461843117f,0.0019395400294846237f,0.0009975977301023985f,0.0016067480422883435f,0.0036993655043546718f,0.0019421856404987139f,0.009168890570431755f,0.002017731184364358f,0.006494701897944788f,0.0019153876759820426f,0.0017691143419684917f,0.0013102594514542286f,0.0011589438508616528f,0.0019925103650103053f,0.0016944126656294376f,0.0018761183510556901f,0.01343397173740444f,0.0008931348955174922f,0.008037635642053625f,0.004751931025100381f,0.0016267289177705818f,0.0011881626571403445f,0.0023941892565409665f,0.0013873866700529704f,0.001255496602509193f,0.001682730134191847f,0.002030516708945373f,0.0024453922049439136f,0.0027456384590765007f,0.0018806352729227494f,0.0007035325022063258f,0.001170477419255001f,0.0018505840512390557f,0.00084367309691394f,0.0011979532809988256f,0.008115686465712106f,0.0018820743089175563f,0.0014663445188339646f,0.001393342115133273f,0.0015125488725543912f,0.017814650961544012f,0.0014790722700254743f,0.0011447154444241033f,0.001558801769596177f,0.014711861681725686f,0.009248112587181626f,0.0019066415027051353f,0.001817846537870555f,0.001427616691238833f,0.0015690333001358084f,0.014048081672874068f,0.007338973496407109f,0.001969175385320192f,0.0023788425589766774f,0.0032460977108308186f,0.0016196800514693761f,0.002276275135978232f,0.0013362361108331105f,0.013531341435546478f,0.0012881290811207378f,0.002411482985702459f,0.012976952092106503f,0.0021568469423852085f,0.002024952687125328f,0.0015501644769379526f,0.018906518796163337f,0.0010970405186427048f,0.01579851965565826f,0.0014262895270884968f,0.002837663264053363f};
  if (ear_conv_s8_fscale(x, w, bias, y, BATCH, Cin, L, K_out, Kw_, stride, PL, PR, dil, /*filter_oiw=*/true, -X_ZP, -W_ZP,
        scale, Y_ZP, p4_scr_a, sizeof p4_scr_a, p4_scr_b, sizeof p4_scr_b, p4_scr_acc, sizeof p4_scr_acc, -128, 127) != 0)
    CONV1D_S8_FAIL("/pre_encode/conv/conv.2/Conv_output_0/chip_Conv51_quant");
}
// Move /pre_encode/Transpose_output_0_move  [Transpose+Unsqueeze+Transpose] collapsed to one pass  out=[1, 16, 176, 20] strides=[0, 1, 16, 2816] off=0  n=56320
static void op__pre_encode_Transpose_output_0_move_half(void* arg, int part) {
  const Ptrs* p=(const Ptrs*)arg;
  const int8_t* x=(const int8_t*)p->a[0];
  int8_t* y=(int8_t*)p->a[1];
  for(int i0=part?16/2:0;i0<(part?16:16/2);++i0)
  for(int i1=0;i1<176;++i1)
  for(int i2=0;i2<20;++i2)
    y[i0*3520+i1*20+i2*1]=x[0+i0*1+i1*16+i2*2816];
}
void op__pre_encode_Transpose_output_0_move(const int8_t* x, int8_t* y) {
  Ptrs p={{(void*)x, (void*)y}};
  two_cores_run(op__pre_encode_Transpose_output_0_move_half, &p);
}

// Move _v_7897/chip_t57_move  [Reshape+Transpose] collapsed to one pass  out=[1, 3520, 16] strides=[56320, 1, 3520] off=0  n=56320
static void op__v_7897_chip_t57_move_half(void* arg, int part) {
  const Ptrs* p=(const Ptrs*)arg;
  const int8_t* x=(const int8_t*)p->a[0];
  int8_t* y=(int8_t*)p->a[1];
  for(int i0=part?3520/2:0;i0<(part?3520:3520/2);++i0)
  for(int i1=0;i1<16;++i1)
    y[i0*16+i1*1]=x[0+i0*1+i1*3520];
}
void op__v_7897_chip_t57_move(const int8_t* x, int8_t* y) {
  Ptrs p={{(void*)x, (void*)y}};
  two_cores_run(op__v_7897_chip_t57_move_half, &p);
}

// EWFused _v_7897/chip_t57_quantized_ew  n=56320  [DequantizeLinear+QuantizeLinear]  2 ops -> 1 loop, intermediates in registers
static void op__v_7897_chip_t57_quantized_ew_half(void* arg, int part) {
  const Ptrs* p=(const Ptrs*)arg;
  const int8_t* in0=(const int8_t*)p->a[0];
  int8_t* out0=(int8_t*)p->a[1];
  const int N=56320;
  const int K0=part?N/2:0, K1=part?N:N/2;
  for(int k=K0;k<K1;++k){
    const float t0=0.5385526418685913f*(float)((int)in0[k]-(-128));
    int t1=(int)lroundf(t0/0.5385526418685913f)+(-128);
    if(t1<-128)t1=-128; if(t1>127)t1=127;
    out0[k]=(signed char)t1;
  }
}
void op__v_7897_chip_t57_quantized_ew(const int8_t* in0, int8_t* out0) {
  Ptrs p={{(void*)in0, (void*)out0}};
  two_cores_run(op__v_7897_chip_t57_quantized_ew_half, &p);
}

// Conv1D _v_7897/chip_Conv59_quant  K=176 Cin=3520 Kw=1 s1 pad=0,0 NCL [esp32p4 conv1d_ncl_s8_*_simd, esp32_p4_conv1d_ncl_simd.h]
void op__v_7897_chip_Conv59_quant(const int8_t* x, const int8_t* w, const int32_t* bias, int8_t* y) {
  const int BATCH=1,Cin=3520,L=16,K_out=176,Kw_=1,Lo=16; (void)Lo;
  const int stride=1,dil=1,PL=0,PR=0,X_ZP=-128,W_ZP=0,Y_ZP=-20;
  // float per-channel scale -- matches onnxruntime's rounding exactly
  static const float scale[176]={0.0012678262949308364f,0.0017439275302003085f,0.0010723430232056769f,0.0012469794960844097f,0.0015439693768629424f,0.0014458663330767342f,0.001364406953936709f,0.0011405938032321358f,0.0011806001391454811f,0.001319537053867442f,0.0012625471577606914f,0.0016256129941409057f,0.0013886172896642015f,0.0015127123549238514f,0.0016056298403772826f,0.0013231583551158064f,0.001089541937652894f,0.002856297172417085f,0.001362014163040985f,0.0015757443860939348f,0.0014443441787861456f,0.0017131573026073293f,0.0018425055365256051f,0.0011383801796999112f,0.0014279824799307186f,0.0011339129042493626f,0.0011713718674765203f,0.0012767796691612891f,0.0009794883846233188f,0.001420332832540413f,0.0011187900877852005f,0.001664320520328711f,0.001008684520902671f,0.0011589837350331135f,0.001301862178092232f,0.0014707984090326631f,0.0012098397611571409f,0.001251982429707479f,0.0014081365443966024f,0.0010579536251171433f,0.001293998789876345f,0.0013024045972973377f,0.0011968163221405018f,0.0011589409407700476f,0.0011641541578724902f,0.0012035420897940656f,0.0010999752097202796f,0.00113910422482582f,0.0014444160915872758f,0.0012835784252348034f,0.001142545513581612f,0.0025881475517482095f,0.0013847939257374477f,0.0011869129460019567f,0.001512173930874364f,0.0013849185438607736f,0.0014096507083759542f,0.0012138234691180384f,0.0011534891667792408f,0.0014539104252544353f,0.0012795835001062081f,0.0014842073805664724f,0.0015360898543647509f,0.0020990157322799347f,0.0014666612717300382f,0.001091645463915867f,0.0014203449716670995f,0.0013218308878316964f,0.0011875541684787008f,0.001140162556915102f,0.0015242571253822094f,0.001149491398943763f,0.001464262949080381f,0.001202337319885388f,0.0013883738924911455f,0.0021063861797564506f,0.005028095727792994f,0.0013180148995768535f,0.0011878112413767578f,0.0010423075969268098f,0.0013577768395282382f,0.001212978493704759f,0.001184803811155135f,0.0013221328294005443f,0.0013532417232620937f,0.0015519335659282766f,0.0016150720833615722f,0.0013398680934895238f,0.0015298537237641813f,0.0012623552366311794f,0.0012631785460082208f,0.0015061292604238118f,0.0015106683718455747f,0.0012784166073459891f,0.0013222970917603906f,0.0019405952119064753f,0.0015977758254111158f,0.0010976062360984339f,0.001851774451219991f,0.0011087502617163059f,0.0014655552282630832f,0.0012437363516813046f,0.0012778805650238896f,0.0014132709340054983f,0.0012448829613437688f,0.0016274845708882677f,0.0016570344320996748f,0.0012076219888094662f,0.0013371453949356234f,0.0011796215565087345f,0.0012232884537573862f,0.0011712266589357766f,0.0013565656927365546f,0.0011699715654322912f,0.0010590732674791838f,0.0013561944505837116f,0.0013091061635274442f,0.0010879395729302757f,0.001420980816049742f,0.0012878638442748015f,0.0014901386500613962f,0.0012044518328263116f,0.0014507473376235284f,0.0013215541464752104f,0.0018300464900699728f,0.0013966801283413423f,0.0014143987971685227f,0.0011648847335412368f,0.0014160603209262587f,0.001355032167618437f,0.0009442051677799273f,0.0015172639127919638f,0.001618071984251453f,0.0011736630892236397f,0.0017461393098145556f,0.0013819074258031951f,0.001723805006969538f,0.001401685597351631f,0.00124028592016554f,0.001324750731949379f,0.0016498983158661578f,0.0011732764042577336f,0.0018975524808932738f,0.0010973037567201759f,0.0012922578239857366f,0.0013375581252429644f,0.001272537198044188f,0.0013642563673018637f,0.001264810490248398f,0.0011878540356398235f,0.0012013378395115608f,0.0013315530990289327f,0.0014100473044009903f,0.001320134329632384f,0.0015581632428159245f,0.001638100774985024f,0.0013744894974387536f,0.0011313860451506769f,0.0012314483286181034f,0.001064988325861887f,0.001261461935200901f,0.0015019269713526415f,0.001004771726953999f,0.0010291520872850182f,0.0013043072133306576f,0.0012018108044728401f,0.001879572744012418f,0.001283965263860541f,0.0013269514480557596f,0.0010708263238391057f,0.0014859285243388205f,0.0028830794664038016f,0.0011219046189093612f,0.0012750635961633796f,0.001115810854142653f,0.0013312525403985681f};
  if (ear_conv_s8_fscale(x, w, bias, y, BATCH, Cin, L, K_out, Kw_, stride, PL, PR, dil, /*filter_oiw=*/true, -X_ZP, -W_ZP,
        scale, Y_ZP, p4_scr_a, sizeof p4_scr_a, p4_scr_b, sizeof p4_scr_b, p4_scr_acc, sizeof p4_scr_acc, -128, 127) != 0)
    CONV1D_S8_FAIL("_v_7897/chip_Conv59_quant");
}
// Transpose _v_7897/chip_Transpose60 perm=[0, 2, 1]
static void op__v_7897_chip_Transpose60_half(void* arg, int part) {
  const Ptrs* p=(const Ptrs*)arg;
  const int8_t* x=(const int8_t*)p->a[0];
  int8_t* y=(int8_t*)p->a[1];
  for(int i0=0;i0<1;++i0) for(int i1t=part?16:0;i1t<(part?16:16);i1t+=16) for(int i2t=0;i2t<176;i2t+=16) for(int i1=i1t;i1<(i1t+16<16?i1t+16:16);++i1) for(int i2=i2t;i2<(i2t+16<176?i2t+16:176);++i2) y[i0*2816+i1*176+i2*1]=x[i0*2816+i1*1+i2*16];
}
void op__v_7897_chip_Transpose60(const int8_t* x, int8_t* y) {
  Ptrs p={{(void*)x, (void*)y}};
  two_cores_run(op__v_7897_chip_Transpose60_half, &p);
}

// EWFused /pos_enc/Mul_output_0_ew  n=2816  [DequantizeLinear+Mul]  2 ops -> 1 loop, intermediates in registers
static void op__pos_enc_Mul_output_0_ew_half(void* arg, int part) {
  const Ptrs* p=(const Ptrs*)arg;
  const int8_t* in0=(const int8_t*)p->a[0];
  float* out0=(float*)p->a[1];
  const int N=2816;
  const int K0=part?N/2:0, K1=part?N:N/2;
  for(int k=K0;k<K1;++k){
    const float t0=13.056534767150879f*(float)((int)in0[k]-(-20));
    const float t1=t0*13.266499519348145f;
    out0[k]=t1;
  }
}
void op__pos_enc_Mul_output_0_ew(const int8_t* in0, float* out0) {
  Ptrs p={{(void*)in0, (void*)out0}};
  two_cores_run(op__pos_enc_Mul_output_0_ew_half, &p);
}

// Fold: 9 steps as one (op__pre_encode_conv_conv_1_Relu_output_0_move .. op__pre_encode_conv_conv_2_Conv_output_0_chip_t49_QuantizeLinear)
void op_fold_freq_windows_0(const int8_t* x, int8_t* y) {
  static int8_t table[256]; static int8_t pad; static int ready;
  if(!ready){
    const float s=0.024710366502404213f; const int z=-128;
    for(int i=-128;i<=128;++i){
      const float t0=i<128?0.024710366502404213f*(float)(i-(-128)):0.0f;
      int r=(int)lroundf((t0>0?t0:0.0f)/s)+z; if(r<-128)r=-128; if(r>127)r=127;
      if(i<128) table[i+128]=(int8_t)r; else pad=(int8_t)r;
    }
    ready=1;
  }
  fold_freq_windows(x, y, table, pad, 40, 20, 3, 5632);
}

// Fold: 3 steps as one (op__pre_encode_Transpose_output_0_move .. op__v_7897_chip_t57_quantized_ew)
void op_fold_flatten_1(const int8_t* x, int8_t* y) {
  static int8_t table[256]; static int8_t pad; static int ready;
  if(!ready){
    const float s=0.5385526418685913f; const int z=-128;
    for(int i=-128;i<=128;++i){
      const float t0=i<128?0.5385526418685913f*(float)(i-(-128)):0.0f;
      int r=(int)lroundf((t0>0?t0:0.0f)/s)+z; if(r<-128)r=-128; if(r>127)r=127;
      if(i<128) table[i+128]=(int8_t)r; else pad=(int8_t)r;
    }
    ready=1;
  }
  (void)pad; fold_flatten(x, y, table, 20, 176, 16);
}

void run_model(void){
  op__pre_encode_Unsqueeze_output_0_move((float*)tensor_audio_signal, (float*)tensor__pre_encode_Unsqueeze_output_0);
  op__pre_encode_conv_conv_0_Conv_output_0_chip_Pad3((float*)tensor__pre_encode_Unsqueeze_output_0, (float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t3);
  op__pre_encode_conv_conv_0_Conv_output_0_chip_Slice8((float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t3, (float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t8);
  op__pre_encode_conv_conv_0_Conv_output_0_chip_Slice13((float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t3, (float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t13);
  op__pre_encode_conv_conv_0_Conv_output_0_chip_Slice18((float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t3, (float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t18);
  op__pre_encode_conv_conv_0_Conv_output_0_chip_Concat19((float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t8, (float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t13, (float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t18, (float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t19);
  op__pre_encode_conv_conv_0_Conv_output_0_chip_t22_move((float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t19, (float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t22);
  op__pre_encode_conv_conv_0_Conv_output_0_chip_t22_QuantizeLinear((float*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t22, (int8_t*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t22_quantized);
  op__pre_encode_conv_conv_0_Conv_output_0_chip_Conv24_quant((int8_t*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t22_quantized, (const int8_t*)w__pre_encode_conv_conv_0_Conv_output_0_chip_c23_quantized, (const int32_t*)w_encoder_pre_encode_conv_0_bias_quantized, (int8_t*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t24_quantized);
  op_fold_freq_windows_0((int8_t*)tensor__pre_encode_conv_conv_0_Conv_output_0_chip_t24_quantized, (int8_t*)tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t49_quantized);
  op__pre_encode_conv_conv_2_Conv_output_0_chip_Conv51_quant((int8_t*)tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t49_quantized, (const int8_t*)w__pre_encode_conv_conv_2_Conv_output_0_chip_c50_quantized, (const int32_t*)w_encoder_pre_encode_conv_2_bias_quantized, (int8_t*)tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t51_quantized);
  op_fold_flatten_1((int8_t*)tensor__pre_encode_conv_conv_2_Conv_output_0_chip_t51_quantized, (int8_t*)tensor__v_7897_chip_t57_quantized);
  op__v_7897_chip_Conv59_quant((int8_t*)tensor__v_7897_chip_t57_quantized, (const int8_t*)w__v_7897_chip_c58_quantized, (const int32_t*)w_encoder_pre_encode_out_bias_quantized, (int8_t*)tensor__v_7897_chip_t59_quantized);
  op__v_7897_chip_Transpose60((int8_t*)tensor__v_7897_chip_t59_quantized, (int8_t*)tensor__v_7897_chip_t60__s8);
  op__pos_enc_Mul_output_0_ew((int8_t*)tensor__v_7897_chip_t60__s8, (float*)tensor__pos_enc_Mul_output_0);
}
