/* Deferred G-buffer pass + morphing - vertex shader */
#version 330 core
#extension GL_ARB_separate_shader_objects : enable
#extension GL_ARB_explicit_uniform_location : enable

/* Attribute locations are assigned in alphabetical order by the loader:
 * 0 - NORMAL, 1 - POSITION, 2 - TEXCOORD_0 */
layout(location = 0) in vec3 IN_Normal;
layout(location = 1) in vec3 IN_Position;
layout(location = 2) in vec2 IN_TexCoord;

layout(location = 0) uniform mat4 U_Model;
layout(location = 1) uniform mat4 U_ViewProj;
layout(location = 6) uniform mat4 U_View;
layout(location = 7) uniform vec2 U_MorphingStrength;

layout(location = 0) out vec3 OUT_Normal;
layout(location = 1) out vec2 OUT_TexCoord;

void main()
{
  vec4 WorldPos = U_Model * vec4(IN_Position, 1.0);

  {
    vec4 WorldPosCube = vec4(WorldPos.xyz / clamp(max(max(abs(WorldPos.x), abs(WorldPos.y)), abs(WorldPos.z)), 1e-4, 1.0), 1.0);

    WorldPos = mix(WorldPos, WorldPosCube, clamp(U_MorphingStrength.y, 0.0, 1.0 - 1e-4));
  }

  {
    float x = WorldPos.x, y = WorldPos.y, z = WorldPos.z;

    vec4 WorldPosSphere = vec4(
      x * sqrt(1 - y*y*0.5 - z*z*0.5 + y*y*z*z*(1.0/3.0)),
      y * sqrt(1 - z*z*0.5 - x*x*0.5 + z*z*x*x*(1.0/3.0)),
      z * sqrt(1 - x*x*0.5 - y*y*0.5 + x*x*y*y*(1.0/3.0)),
      1.0
    );

    WorldPos = mix(WorldPos, WorldPosSphere, clamp(U_MorphingStrength.x, 0.0, 1.0));
  }

  /* View space normal: the model matrix may contain scale, so keep the inverse-transpose */
  OUT_Normal = mat3(transpose(inverse(U_View * U_Model))) * IN_Normal;
  OUT_TexCoord = IN_TexCoord;

  gl_Position = U_ViewProj * WorldPos;
}
