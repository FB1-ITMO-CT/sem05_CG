/* Forward lighting fragment shader */
#version 330 core
#extension GL_ARB_separate_shader_objects : enable
#extension GL_ARB_explicit_uniform_location : enable

layout(location = 0) in vec3 frag_norm;
layout(location = 1) in vec3 frag_pos;

layout(location = 4) uniform vec3 light_pos;
layout(location = 5) uniform vec3 light_color;
layout(location = 6) uniform vec3 view_pos;

layout(location = 0) out vec3 OUT_Albedo;
layout(location = 1) out vec2 OUT_RoughMet;
layout(location = 2) out vec2 OUT_NormalPack;

void main() {
  float ambient_strength = 0.4f;
  float diffuse_strength = 0.3f;
  float specular_strength = 0.3f;
  vec3 frag_color = vec3(1.0, 1.0, 1.0);

  vec3 ambient = ambient_strength * frag_color.rgb;

  vec3 normal = normalize(frag_norm);
  vec3 light_dir = normalize(light_pos - frag_pos);
  vec3 view_dir = normalize(view_pos - frag_pos);

  float diffuse_cosine = max(dot(normal, light_dir), 0.0);
  vec3 diffuse = diffuse_strength * diffuse_cosine * mix(frag_color.rgb, light_color.rgb, 0.5);

  float specular_power = 32;
  vec3 reflect_dir = reflect(-light_dir, normal);
  float reflection_cosine = max(dot(view_dir, reflect_dir), 0.0);
  float specular_factor = pow(reflection_cosine, specular_power);
  vec3 specular = specular_strength * specular_factor * light_color.rgb;

  vec3 result = ambient + diffuse + specular;

  OUT_Albedo = result;
  OUT_RoughMet = vec2(0.3, 0.8);
  OUT_NormalPack = vec2(1.0, -1.0);
}
