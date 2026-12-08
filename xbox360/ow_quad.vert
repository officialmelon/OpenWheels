#version 450
// The 2D vertex path, with a caller-supplied column-major model-view-projection matrix.
layout(location = 0) in vec2 a_position;
layout(location = 1) in vec4 a_color;
layout(location = 0) out vec4 v_color;
layout(push_constant) uniform Push { mat4 mvp; } pc;

void main()
{
    gl_Position = pc.mvp * vec4(a_position, 0.0, 1.0);
    v_color = a_color;
}
