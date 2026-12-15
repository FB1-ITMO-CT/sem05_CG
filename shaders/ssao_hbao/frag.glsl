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

const float TAU = 6.28318530718;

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
  // vec3 N = DecodeNormal(texture(U_Normals, uv).rg);
  vec3 N = normalize(cross(dFdx(P), dFdy(P)));

  float BaseAngle = TAU * PixelRandom;
  int DirectionCount = clamp(U_DirectionCount, 2, 32);
  float InvDirectionsCount = 1.0 / float(DirectionCount);
  float AngleStep = TAU * InvDirectionsCount;
  float AngleBias = U_AngleBias;
  vec2 TexelSize = U_TexelSize;

  int Steps = clamp(U_StepCount, 1, 32);
  float RadiusScale = clamp(U_RadiusScale, 0.25, 16.0);
  float Radius = float(Steps) * RadiusScale;
  float InvRadius2 = 1.0 / (Radius * Radius);

  float DirOcclusionBase = sin(U_AngleBias);
  float DirOcclusionNorm = 1.0 / (1.0 - DirOcclusionBase);

  float Occlusion = 0.0;

  for (int i = 0; i < DirectionCount; ++i)
  {
    float Angle = BaseAngle + float(i) * AngleStep;

    vec2 Dir = vec2(cos(Angle), sin(Angle)) * TexelSize * min(1.0, RadiusScale);
    vec2 Puv = uv + Dir, Nuv = uv - Dir;
    Dir *= max(1.0, RadiusScale);

    float POcc = 0.0, NOcc = 0.0;

    for (int j = 0; j < Steps; j++)
    {
      vec3 PHorizon = ReconstructViewPos(Puv, texture(U_Depth, Puv).r) - P;
      vec3 NHorizon = ReconstructViewPos(Nuv, texture(U_Depth, Nuv).r) - P;

      float PWeight = max(0.0, 1.0 - dot(PHorizon, PHorizon) * 0.5 * InvRadius2);
      float NWeight = max(0.0, 1.0 - dot(NHorizon, NHorizon) * 0.5 * InvRadius2);

      float CurPOcc = max(0.0, dot(normalize(PHorizon), N) - DirOcclusionBase) * PWeight;
      float CurNOcc = max(0.0, dot(normalize(NHorizon), N) - DirOcclusionBase) * NWeight;

      POcc = max(POcc, CurPOcc);
      NOcc = max(NOcc, CurNOcc);

      Puv += Dir; Nuv -= Dir;
    }

    Occlusion += (POcc + NOcc) * DirOcclusionNorm * 0.5;
  }

  OUT_Occlusion = clamp(1.0 - Occlusion * InvDirectionsCount, 0.0, 1.0);
}
