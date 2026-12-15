/* Deferred G-buffer pass - fragment shader */
#version 330 core
#extension GL_ARB_separate_shader_objects : enable
#extension GL_ARB_explicit_uniform_location : enable

/* rgb - albedo multiplier, a - 1.0 when the albedo map has to be sampled */
layout(location = 2) uniform vec4 U_Albedo;
/* x - roughness multiplier, y - metallic multiplier,
 * z - 1.0 when the metallic/roughness map has to be sampled */
layout(location = 3) uniform vec3 U_Material;

layout(location = 4) uniform sampler2D U_AlbedoMap;
layout(location = 5) uniform sampler2D U_MaterialMap;

layout(location = 0) in vec3 IN_Normal;
layout(location = 1) in vec2 IN_TexCoord;

layout(location = 0) out vec3 OUT_Albedo;
layout(location = 1) out vec2 OUT_RoughMet;
layout(location = 2) out vec2 OUT_NormalPack;

/* Octahedral normal encoding - "A Survey of Efficient Representations for
 * Independent Unit Vectors", Journal of Computer Graphics Techniques
 * Vol. 3, No. 2, 2014 */
vec2 SignNotZero(vec2 v)
{
  return vec2((v.x >= 0.0) ? +1.0 : -1.0, (v.y >= 0.0) ? +1.0 : -1.0);
}

/* Assume normalized input. Output is on [-1, 1] for each component. */
vec2 EncodeNormal(vec3 v)
{
  /* Project the sphere onto the octahedron, and then onto the xy plane */
  vec2 p = v.xy * (1.0 / (abs(v.x) + abs(v.y) + abs(v.z)));

  /* Reflect the folds of the lower hemisphere over the diagonals */
  return (v.z <= 0.0) ? ((1.0 - abs(p.yx)) * SignNotZero(p)) : p;
}

void main()
{
  vec4 Albedo = vec4(U_Albedo.rgb, 1.0);
  if (U_Albedo.a > 0.5)
    Albedo *= texture(U_AlbedoMap, IN_TexCoord);

  vec2 RoughMet = U_Material.xy; /* roughness, metallic */
  if (U_Material.z > 0.5)
  {
    /* G - roughness, B - metallic */
    vec4 MaterialMap = texture(U_MaterialMap, IN_TexCoord);
    RoughMet *= MaterialMap.gb;
  }

  vec3 Normal = normalize(IN_Normal); /* view space */
  OUT_Albedo = Albedo.rgb;
  OUT_RoughMet = RoughMet;
  OUT_NormalPack = EncodeNormal(Normal);
}
