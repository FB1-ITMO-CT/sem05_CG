/* Simple copy - fragment shader */
#version 330 core
#extension GL_ARB_separate_shader_objects : enable
#extension GL_ARB_explicit_uniform_location : enable

layout(location = 0) uniform sampler2D U_Normals;
layout(location = 1) uniform sampler2D U_Depth;

layout(location = 0) in vec2 IN_ScreenCoord;

layout(location = 0) out float OUT_Brightness;

void main()
{
  // vec2 TexCoord = IN_ScreenCoord;

  OUT_Brightness = 1.0;
}
