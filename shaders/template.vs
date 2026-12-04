#version 330 core

layout(location=0) in vec3 norm;
layout(location=1) in vec3 pos;

uniform mat4 model;
uniform mat4 view_proj;

out vec3 frag_norm;
out vec3 frag_pos;

void main() {
  frag_pos = vec3(model * vec4(pos.xyz, 1.0));
  frag_norm = mat3(transpose(inverse(model))) * norm;

  gl_Position = view_proj * vec4(frag_pos, 1.0);
}
