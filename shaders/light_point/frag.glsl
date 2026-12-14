/* Point light - fragment shader */
#version 330 core
#extension GL_ARB_separate_shader_objects : enable
#extension GL_ARB_explicit_uniform_location : enable

const float PI = 3.14159265359;

layout(location = 0) uniform sampler2D U_Albedo;
layout(location = 1) uniform sampler2D U_RoughMet;
layout(location = 2) uniform sampler2D U_Normal;
layout(location = 3) uniform sampler2D U_Depth;

layout(location = 5) uniform mat4 U_InvProjection;
layout(location = 6) uniform vec3 U_LightPosView;
layout(location = 7) uniform vec3 U_LightColor;

layout(location = 0) in vec2 IN_ScreenCoord;

layout(location = 0) out vec3 OUT_Color;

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

vec3 BlinnPhongBRDF(vec3 N, vec3 V, vec3 L,
                    vec3 albedo, float metallic, float roughness)
{
  float NdotL = max(dot(N, L), 0.0);
  if (NdotL <= 0.0)
    return vec3(0.0);

  vec3 H = normalize(V + L);
  float NdotH = max(dot(N, H), 0.0);

  float r = clamp(roughness, 0.05, 1.0);
  float r2 = r * r;
  float shin = 2.0 / (r2 * r2) - 2.0;

  vec3 F0 = mix(vec3(0.04), albedo, metallic);

  float specNorm = (shin + 8.0) / (8.0 * PI);
  vec3 specular = F0 * specNorm * pow(NdotH, shin);

  vec3 diffuse = albedo * (1.0 - metallic) / PI;

  return (diffuse + specular) * NdotL;
}

void main()
{
  vec2 TexCoord = IN_ScreenCoord;

  float Depth = texture(U_Depth, TexCoord).r;
  if (Depth >= 1.0)
  {
    OUT_Color = vec3(0.0);
    return;
  }

  vec3 Albedo = texture(U_Albedo, TexCoord).rgb;
  vec2 RoughMet = texture(U_RoughMet, TexCoord).rg;
  float Roughness = RoughMet.x;
  float Metallic = RoughMet.y;

  vec3 N = DecodeNormal(texture(U_Normal, TexCoord).rg);
  vec3 ViewPos = ReconstructViewPos(TexCoord, Depth);

  vec3 toLight = U_LightPosView - ViewPos;
  float Distance = length(toLight);
  vec3 L = toLight / max(Distance, 1e-4);
  vec3 V = normalize(-ViewPos);

  N = faceforward(N, -V, N);

  float Atten = min(1.0, 1.0 / max(Distance * Distance, 1e-4));

  OUT_Color = BlinnPhongBRDF(N, V, L, Albedo, Metallic, Roughness)
            * U_LightColor * Atten;
}
