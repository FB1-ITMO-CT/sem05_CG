/* Classic hemisphere SSAO - fragment shader */
#version 330 core
#extension GL_ARB_separate_shader_objects : enable
#extension GL_ARB_explicit_uniform_location : enable

layout(location = 0) uniform sampler2D U_Normals;
layout(location = 1) uniform sampler2D U_Depth;
layout(location = 2) uniform int U_SampleCount;
layout(location = 3) uniform float U_Bias;
layout(location = 4) uniform float U_Radius;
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

/* Orthonormal basis around n */
void MakeONB(vec3 n, out vec3 b1, out vec3 b2)
{
  float Sign = (n.z >= 0.0) ? 1.0 : -1.0;
  float a = -1.0 / (Sign + n.z);
  float b = n.x * n.y * a;
  b1 = vec3(1.0 + Sign * n.x * n.x * a, Sign * b, -Sign * n.x);
  b2 = vec3(b, Sign + n.y * n.y * a, -n.y);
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

/* Van der Corput radical inverse in base 2: bit-reverse, map to [0,1). */
float RadicalInverse2(uint bits)
{
  bits = (bits << 16u) | (bits >> 16u);
  bits = ((bits & 0x55555555u) << 1u) | ((bits & 0xAAAAAAAAu) >> 1u);
  bits = ((bits & 0x33333333u) << 2u) | ((bits & 0xCCCCCCCCu) >> 2u);
  bits = ((bits & 0x0F0F0F0Fu) << 4u) | ((bits & 0xF0F0F0F0u) >> 4u);
  bits = ((bits & 0x00FF00FFu) << 8u) | ((bits & 0xFF00FF00u) >> 8u);
  return float(bits) * 2.3283064365386963e-10; // 1 / 2^32
}

void main()
{
  vec2 uv = IN_ScreenCoord;
  float PixelRandom = Hash12(gl_FragCoord.xy);

  vec3 P = ReconstructViewPos(uv, texture(U_Depth, uv).r);
  // vec3 N = DecodeNormal(texture(U_Normals, uv).rg);
  vec3 N = normalize(cross(dFdx(P), dFdy(P)));

  /* Randomly rotated ONB */
  float angle = TAU * PixelRandom;
  float cosA = cos(angle), sinA = sin(angle);
  vec3 T, B;
  MakeONB(N, T, B);
  vec3 t1 =  T * cosA + B * sinA;
  vec3 t2 = -T * sinA + B * cosA;

  int count = U_SampleCount;
  float radius = U_Radius;
  float bias = U_Bias;
  float occlusion = 0.0;

  for (int i = 0; i < count; ++i)
  {
    /* Hammersley point in [0,1)^2 */
    float u1 = RadicalInverse2(uint(i));
    float u2 = (float(i) + 0.5) / float(count);

    /* Sample point */
    float phi = TAU * u1;
    float sinTheta = sqrt(u2);
    float cosTheta = sqrt(1.0 - u2);
    vec3 hemi = vec3(sinTheta * cos(phi), sinTheta * sin(phi), cosTheta);
    vec3 sampleP = P + (hemi.x * t1 + hemi.y * t2 + hemi.z * N) * radius;

    vec4 clip = U_Projection * vec4(sampleP, 1.0);
    vec2 sUV = clip.xy / clip.w * 0.5 + 0.5;

    /* Not skipping when outside the screen.
     * Sampler is set to clamp-to-edge, so it is somewhat reasonable to still test.
     */
    // if (any(lessThan(sUV, vec2(0.0))) || any(greaterThan(sUV, vec2(1.0))))
    //   continue;

    float sdepth = texture(U_Depth, sUV).r;
    vec4 sNdc = vec4(sUV * 2.0 - 1.0, sdepth * 2.0 - 1.0, 1.0);
    vec4 sViewH = U_InvProjection * sNdc;
    float actualZ = sViewH.z / sViewH.w;

    float rangeCheck = smoothstep(0.0, 1.0, radius / max(abs(P.z - actualZ), 1e-6));
    occlusion += ((actualZ >= sampleP.z + bias) ? 1.0 : 0.0) * rangeCheck;
  }

  OUT_Occlusion = clamp(1.0 - occlusion / float(count), 0.0, 1.0);
}
