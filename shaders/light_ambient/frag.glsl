/* Ambient light - fragment shader */
#version 330 core
#extension GL_ARB_separate_shader_objects : enable
#extension GL_ARB_explicit_uniform_location : enable

layout(location = 0) uniform sampler2D U_Albedo;
layout(location = 4) uniform sampler2D U_AO;
layout(location = 5) uniform float U_AmbientCoefficient;

layout(location = 0) in vec2 IN_ScreenCoord;

layout(location = 0) out vec3 OUT_Color;

void main()
{
  vec2 TexCoord = IN_ScreenCoord;

  vec3 Albedo = texture(U_Albedo, TexCoord).rgb;
  float AO = texture(U_AO, TexCoord).r;

  OUT_Color = Albedo * AO * U_AmbientCoefficient;
}
