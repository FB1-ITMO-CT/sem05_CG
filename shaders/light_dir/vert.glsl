/* Directional light - vertex shader */
#version 330 core
#extension GL_ARB_separate_shader_objects : enable
#extension GL_ARB_explicit_uniform_location : enable

layout(location = 0) in vec2 IN_Coord;

layout(location = 0) out vec2 OUT_ScreenCoord;

void main()
{
  vec2 Coord = IN_Coord;

  OUT_ScreenCoord = (Coord + 1) * 0.5;
  gl_Position = vec4(Coord, 0.0, 1.0);
}
