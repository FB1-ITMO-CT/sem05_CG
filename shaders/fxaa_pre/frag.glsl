/* FXAA preprocessing: clamp HDR color and store luminance in alpha - fragment shader */
#version 330 core
#extension GL_ARB_separate_shader_objects : enable
#extension GL_ARB_explicit_uniform_location : enable

layout(location = 0) uniform sampler2D U_SourceFrame;

layout(location = 0) in vec2 IN_ScreenCoord;

layout(location = 0) out vec4 OUT_Color;

void main()
{
  vec4 TmpColor = texture(U_SourceFrame, IN_ScreenCoord);
  float Luma = TmpColor.x * 0.2126729 + TmpColor.y * 0.7151522 + TmpColor.z * 0.072175;

  OUT_Color = clamp(vec4(TmpColor.rgb, Luma), 0.0, 1.0);
}
