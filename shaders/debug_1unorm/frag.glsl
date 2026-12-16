/* Simple copy - fragment shader */
#version 330 core
#extension GL_ARB_separate_shader_objects : enable
#extension GL_ARB_explicit_uniform_location : enable

layout(location = 0) uniform sampler2D U_SourceFrame;

layout(location = 0) in vec2 IN_ScreenCoord;

layout(location = 0) out vec4 OUT_Color;

void main()
{
  vec2 TexCoord = IN_ScreenCoord;

  vec4 texel = texture(U_SourceFrame, TexCoord);

  OUT_Color = vec4(texel.r, texel.r, texel.r, texel.r);
}
