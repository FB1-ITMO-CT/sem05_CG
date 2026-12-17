/* Old FXAA adaptation - vertex shader */
#version 330 core
#extension GL_ARB_separate_shader_objects : enable
#extension GL_ARB_explicit_uniform_location : enable

/***
 * Shader In/Output description
 ***/
 
/* Output data description */
layout(location = 0) out vec4 OutColor;

/* Input data description */ 
layout(location = 0) in vec2 TexCoord;

/* Input texture(s) and buffer(s) description */
layout(location = 0) uniform sampler2D Tex0;
layout(location = 1) uniform vec2 SrcTexel;

/***
 * FXAA parameters defines
 ***/

// Trims the algorithm from processing darks.
//   0.0833 - upper limit (default, the start of visible unfiltered edges)
//   0.0625 - high quality (faster)
//   0.0312 - visible limit (slower)
#define GLOBAL_CONTRAST 0.0312

// The minimum amount of local contrast required to apply algorithm.
//   0.333 - too little (faster)
//   0.250 - low quality
//   0.166 - default
//   0.125 - high quality 
//   0.063 - overkill (slower)
#define LOCAL_CONTRAST 0.063

// Choose the amount of sub-pixel aliasing removal.
// This can effect sharpness.
//   1.00 - upper limit (softer)
//   0.75 - default amount of filtering
//   0.50 - lower limit (sharper, less sub-pixel aliasing removal)
//   0.25 - almost off
//   0.00 - completely off
#define BLEND_MULTIPLIER 0.75

// Choose distance for searching along the long edges.
// Can take any integer value >= 1.
#define LONG_EDGE_SEARCH 30

// Choose search along edges offset multiplyer value.
// Any float value >= 1
#define LONG_EDGE_OFFSET_MULTIPLYER 1.

// Luminance was calculated into the fourth component as `clamp(TmpColor.x * 0.2126729 + TmpColor.y * 0.7151522 + TmpColor.z * 0.072175, 0, 1)`

/* Luminance getting from source texture fucntion. */
float GetLuma( ivec2 Coord )
{
  return pow(texelFetch(Tex0, Coord, 0).w, .47);
} /* End of 'GetLuma' function */

/* Luminance sampling from source texture fucntion. */
float SampleLuma( vec2 Coord )
{
  return pow(textureLod(Tex0, Coord, 0).w, .47);
} /* End of 'GetLuma' function */

/* Data of current pixel`s neighborhoods */ 
struct surrounding
{
  float m, n, w, s, e;   // Luminance of Main point and it's neighborhoods: North, South, West, East.
  float nw, ne, se, sw;  // Luminance of diagonal neighborhoods.
  float Max, Min, Contr; // Min/Max luminance and contrast.
}; /* end of 'surrounding' structure */

/* surrounding data loading function. */
surrounding GetSurrounding( ivec2 Coord )
{
  surrounding Res;

  Res.m = GetLuma(Coord + ivec2(0, 0));
  Res.n = GetLuma(Coord + ivec2(0, 1));
  Res.w = GetLuma(Coord + ivec2(-1, 0));
  Res.s = GetLuma(Coord + ivec2(0, -1));
  Res.e = GetLuma(Coord + ivec2(1, 0));

  Res.nw = GetLuma(Coord + ivec2(-1, 1));
  Res.ne = GetLuma(Coord + ivec2(1, 1));
  Res.se = GetLuma(Coord + ivec2(1, -1));
  Res.sw = GetLuma(Coord + ivec2(-1, -1));

  Res.Max = max(max(max(max(Res.m, Res.n), Res.w), Res.s), Res.e);
  Res.Min = min(min(min(min(Res.m, Res.n), Res.w), Res.s), Res.e);
  Res.Contr = Res.Max - Res.Min;

  return Res;
} /* End of 'Getsurrounding' function */

/* Pixel contrast comparing for algorithm skipping deside. */
bool SkipPixel( surrounding S )
{
  return S.Contr < max(GLOBAL_CONTRAST, LOCAL_CONTRAST * S.Max);
} /* End of 'SkipPixel' function */ 

/* Smooth interpolation function. */ 
float SmoothMix( float a, float b, float t )
{
  float k = clamp((t - a) / (b - a), 0., 1.);
  return k * k * (3. - (2. * k));
} /* End of 'SmoothMix' function */

/* Blending factor evaluation function. */ 
float BlendFactor( surrounding S )
{
  float mid = (2. * (S.n + S.e + S.s + S.w) +
               1. * (S.nw + S.ne + S.se + S.sw)) / 12.;

  float factor = clamp(abs(mid - S.m) / S.Contr, 0., 1.);
  factor = SmoothMix(0., 1., factor);

  return factor * factor * BLEND_MULTIPLIER;
} /* End of 'BlendFactor' function */

/* Found object edge data */
struct edge_data
{
  float IsHorizontal, IsInv;
  float Step;
  float OpposLuma, Grad;
}; /* end of 'edge_data' fucntion */ 

/* Edge data setting function */
edge_data EdgeDetection( surrounding S )
{
  edge_data Res;

  float h = abs(S.n  + S.s  - 2. * S.m) * 2. +
            abs(S.ne + S.se - 2. * S.e) +
            abs(S.nw + S.sw - 2. * S.w);

  float v = abs(S.e  + S.w  - 2. * S.m) * 2. +
            abs(S.ne + S.nw - 2. * S.n) +
            abs(S.se + S.sw - 2. * S.s);

  Res.IsHorizontal = float(v < h);

  float PosLuma = mix(S.e, S.n, Res.IsHorizontal);
  float NegLuma = mix(S.w, S.s, Res.IsHorizontal);
  float PosGrad = abs(PosLuma - S.m);
  float NegGrad = abs(NegLuma - S.m);

  Res.IsInv = float(PosGrad < NegGrad);

  Res.Step = (1. - 2. * Res.IsInv) * mix(SrcTexel.x, SrcTexel.y, Res.IsHorizontal);
  Res.OpposLuma = mix(PosLuma, NegLuma, Res.IsInv);
  Res.Grad = mix(PosGrad, NegGrad, Res.IsInv);

  return Res;
} /* End of 'EdgeDetection' function */

/* Edge blend factor evaluation function */
float EdgeBlendFactor( surrounding S, edge_data E, vec2 UV )
{
  vec2 EdgeStep = vec2(E.IsHorizontal, 1 - E.IsHorizontal) * SrcTexel;
  vec2 EdgeUV = UV + vec2(1. - E.IsHorizontal, E.IsHorizontal) * E.Step * .5;

  float EdgeLuma = (S.m + E.OpposLuma) * .5;
  float GradTh = E.Grad * .25;

  vec2 PosUV = EdgeUV + EdgeStep, NegUV = EdgeUV - EdgeStep;
  float
    PosLumaDelta = SampleLuma(PosUV) - EdgeLuma,
    NegLumaDelta = SampleLuma(NegUV) - EdgeLuma,
    Offset = 1.;
  bool
    PosEnd = abs(PosLumaDelta) >= GradTh,
    NegEnd = abs(NegLumaDelta) >= GradTh;
  bool Sign;
  float i, SumI, MinI;

  for (i = 0.; i < LONG_EDGE_SEARCH && !PosEnd; i++)
  {
    PosUV += EdgeStep * Offset;
    Offset *= LONG_EDGE_OFFSET_MULTIPLYER;
    PosLumaDelta = SampleLuma(PosUV) - EdgeLuma;
    PosEnd = abs(PosLumaDelta) >= GradTh;
  }

  for (Offset = 1., i = 0.; i < LONG_EDGE_SEARCH && !NegEnd; i++)
  {
    NegUV -= EdgeStep * Offset;
    Offset *= LONG_EDGE_OFFSET_MULTIPLYER;
    NegLumaDelta = SampleLuma(NegUV) - EdgeLuma;
    NegEnd = abs(NegLumaDelta) >= GradTh;
  }

  float PosDist, NegDist;

  if (E.IsHorizontal == 1)
  {
    PosDist = PosUV.x - UV.x;
    NegDist = UV.x - NegUV.x;
  }
  else
  {
    PosDist = PosUV.y - UV.y;
    NegDist = UV.y - NegUV.y;
  }

  float NearestDist;

  if (PosDist <= NegDist)
  {
    NearestDist = PosDist;
    Sign = PosLumaDelta >= 0;
  }
  else
  {
    NearestDist = NegDist;
    Sign = NegLumaDelta >= 0;
  }

  MinI = NearestDist, SumI = PosDist + NegDist;
  

  return mix(.5 - float(MinI) / float(SumI), 0., float(Sign >= (S.m >= EdgeLuma)));
} /* End of 'EdgeBlendFactor' function */ 

/* Shader programm entry point */
void main( void )
{
  surrounding S = GetSurrounding(ivec2(gl_FragCoord.xy));

  if (SkipPixel(S))
  {
    OutColor = vec4(texelFetch(Tex0, ivec2(gl_FragCoord.xy), 0).rgb, 1);
    return;
  }

  float Blend = BlendFactor(S);
  edge_data Edge = EdgeDetection(S);
  float EdgeBlend = EdgeBlendFactor(S, Edge, TexCoord);

  vec2 ResCoord = TexCoord + vec2(1 - Edge.IsHorizontal, Edge.IsHorizontal) * Edge.Step * max(Blend, EdgeBlend);

  OutColor = vec4(textureLod(Tex0, ResCoord, 0).xyz, S.m);
} /* End of 'main' function */ 
