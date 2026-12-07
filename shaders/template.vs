/* Matrix transformation vertex shader */
#version 330 core
#extension GL_ARB_separate_shader_objects : enable
#extension GL_ARB_explicit_uniform_location : enable

layout(location=0) in vec3 norm;
layout(location=1) in vec3 pos;

layout(location = 0) uniform mat4 model;
layout(location = 1) uniform mat4 view_proj;

layout(location = 0) out vec3 frag_norm;
layout(location = 1) out vec3 frag_pos;

void main() {
  frag_pos = vec3(model * vec4(pos.xyz, 1.0));
  frag_norm = mat3(transpose(inverse(model))) * norm;

  gl_Position = view_proj * vec4(frag_pos, 1.0);
}
