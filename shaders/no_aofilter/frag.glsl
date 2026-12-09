/* Simple copy - fragment shader */
#version 330 core
#extension GL_ARB_separate_shader_objects : enable
#extension GL_ARB_explicit_uniform_location : enable

layout(location = 0) uniform sampler2D U_SourceBrightness;

layout(location = 0) in vec2 IN_ScreenCoord;

layout(location = 0) out float OUT_Brightness;

void main()
{
  vec2 TexCoord = IN_ScreenCoord;

  float Brightness = texture(U_SourceBrightness, TexCoord).r;

  OUT_Brightness = Brightness;
}
