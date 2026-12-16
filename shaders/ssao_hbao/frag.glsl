/* Horizon-based SSAO - fragment shader */
#version 330 core
#extension GL_ARB_separate_shader_objects : enable
#extension GL_ARB_explicit_uniform_location : enable

layout(location = 0) uniform sampler2D U_Normals;
layout(location = 1) uniform sampler2D U_Depth;
layout(location = 2) uniform int U_DirectionCount;
layout(location = 3) uniform int U_StepCount;
layout(location = 4) uniform float U_AngleBias;
layout(location = 5) uniform float U_RadiusScale;
layout(location = 6) uniform mat4 U_InvProjection;
layout(location = 7) uniform mat4 U_Projection;
layout(location = 8) uniform vec2 U_TexelSize;

layout(location = 0) in vec2 IN_ScreenCoord;

layout(location = 0) out float OUT_Occlusion;

const float PI = 3.141592653589793;
const float TAU = PI * 2.0;

/* Per-pixel pseudo-random value in [0, 1). */
float Hash12(vec2 p)
{
  vec3 p3 = fract(vec3(p.xyx) * 0.1031);
  p3 += dot(p3, p3.yzx + 33.33);
  return fract((p3.x + p3.y) * p3.z);
}

vec2 SignNotZero(vec2 v)
{
  return vec2((v.x >= 0.0) ? +1.0 : -1.0, (v.y >= 0.0) ? +1.0 : -1.0);
}

vec3 DecodeNormal(vec2 e)
{
  vec3 v = vec3(e.xy, 1.0 - abs(e.x) - abs(e.y));
  if (v.z < 0.0)
    v.xy = (1.0 - abs(v.yx)) * SignNotZero(v.xy);
  return normalize(v);
}

vec3 ReconstructViewPos(vec2 uv, float depth)
{
  vec2 Ndc = uv * 2.0 - 1.0;
  float NdcZ = depth * 2.0 - 1.0;
  vec4 Pos = U_InvProjection * vec4(Ndc, NdcZ, 1.0);
  return Pos.xyz / Pos.w;
}

float pseudo_cross( vec2 A, vec2 B )
{
  return A.x * B.y - B.x * A.y;
}

void main()
{
  vec2 uv = IN_ScreenCoord;
  float PixelRandom = Hash12(gl_FragCoord.xy);

  vec3 P = ReconstructViewPos(uv, texture(U_Depth, uv).r);
  vec3 dPdx = dFdx(P), dPdy = dFdy(P);
  vec3 N = normalize(cross(dPdx, dPdy));

  float ViewSpaceRadius = 0.5 * abs(P.z) * U_TexelSize.y / U_Projection[1][1];;

  float BaseAngle = TAU * PixelRandom;
  int DirectionCount = clamp(U_DirectionCount, 2, 32);
  float InvDirectionsCount = 1.0 / float(DirectionCount);
  float AngleStep = TAU * InvDirectionsCount;
  float AngleBias = U_AngleBias;
  vec2 TexelSize = U_TexelSize;

  int Steps = clamp(U_StepCount, 1, 32);
  float RadiusScale = clamp(U_RadiusScale, 0.25, 16.0);

  float Radius = ViewSpaceRadius * (float(Steps) * 1.5 + 3.0) * RadiusScale;

  float DirOcclusionBase = sin(U_AngleBias);
  float DirOcclusionNorm = 1.0 / (1.0 - DirOcclusionBase);

  float Occlusion = 0.0;

  for (int i = 0; i < DirectionCount; ++i)
  {
    float Angle = BaseAngle + float(i) * AngleStep;

    vec2 BaseDir = vec2(cos(Angle), sin(Angle)) * TexelSize;
    vec2 StepUV = uv;

    float LastRawOcc = 0.0;

    for (int j = 0; j <= Steps; j++)
    {
      if (j == 0)
        StepUV += BaseDir;
      else if (j < (Steps + 1) / 2)
        StepUV += BaseDir * RadiusScale;
      else if (j < Steps)
        StepUV += BaseDir * RadiusScale * 2.0;
      else
        StepUV += BaseDir * RadiusScale * 4.0;

      vec2 SampleUV = (floor(StepUV / TexelSize) + 0.5) * TexelSize;
      vec3 Horizon = ReconstructViewPos(SampleUV, texture(U_Depth, SampleUV).r) - P;

      float RawOcc = max(0.0, dot(normalize(Horizon), N) - DirOcclusionBase) * DirOcclusionNorm;
      float DeltaOcc = RawOcc - LastRawOcc;

      if (DeltaOcc > 0.0)
      {
        float NormDistance = length(Horizon) / Radius;
        float Weight = 1.0 / (NormDistance * NormDistance + 1.0);
        Occlusion += DeltaOcc * Weight;

        LastRawOcc = RawOcc;
      }
    }
  }

  OUT_Occlusion = clamp(1.0 - Occlusion * InvDirectionsCount, 0.0, 1.0);
}

