/* Deferred G-buffer pass - vertex shader */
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

layout(location = 0) out vec3 OUT_Normal;
layout(location = 1) out vec2 OUT_TexCoord;

void main()
{
  vec4 WorldPos = U_Model * vec4(IN_Position, 1.0);

  /* View space normal: the model matrix may contain scale, so keep the inverse-transpose */
  OUT_Normal = mat3(transpose(inverse(U_View * U_Model))) * IN_Normal;
  OUT_TexCoord = IN_TexCoord;

  gl_Position = U_ViewProj * WorldPos;
}
