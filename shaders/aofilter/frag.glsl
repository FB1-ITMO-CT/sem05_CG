/* Gaussian box average AO filter - fragment shader  */
#version 330 core
#extension GL_ARB_separate_shader_objects : enable
#extension GL_ARB_explicit_uniform_location : enable

layout(location = 0) uniform sampler2D U_SourceBrightness;
layout(location = 1) uniform int U_FilterWidth;

layout(location = 0) in vec2 IN_ScreenCoord;

layout(location = 0) out float OUT_Brightness;

void main()
{
  vec2 TexCoord = IN_ScreenCoord;
  vec2 TexelSize = 1.0 / vec2(textureSize(U_SourceBrightness, 0));

  int Half = max(U_FilterWidth, 1) - 1;
  float Sigma = max(float(Half), 1.0);
  float InvTwoSigmaSq = 1.0 / (2.0 * Sigma * Sigma);

  float Sum = 0.0;
  float WeightSum = 0.0;

  for (int y = -Half; y <= Half; ++y)
    for (int x = -Half; x <= Half; ++x)
    {
      float Weight = exp(-float(x * x + y * y) * InvTwoSigmaSq);
      vec2 Offset = vec2(x, y) * TexelSize;

      Sum += texture(U_SourceBrightness, TexCoord + Offset).r * Weight;
      WeightSum += Weight;
    }

  OUT_Brightness = Sum / max(WeightSum, 1e-5);
}
